import { test } from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { construire } from "./machine.mjs";
import { interpreter, lecteur } from "./lire.mjs";
import { essayer } from "./essayer.mjs";
import { AJOUTS, INSTRUCTIONS, mesurer } from "./diagnostic.mjs";
import { commandesDuTrajet, derouler, partieFormat2 } from "./trajet.mjs";
const chemin = (nom) => fileURLToPath(new URL("exemples/" + nom + ".ricochet", import.meta.url));
const fichier = (nom) =>
  readFileSync(new URL("exemples/" + nom + ".ricochet", import.meta.url));
const exemple = (nom) => interpreter(fichier(nom));
test("Le parcours 3D se gagne avec quatre changements de voie", () => {
  const pas = construire(exemple("piste"));
  let fin;
  for (let i = 0; i < 510 && !fin; i++) {
    const droite = i < 145 || (i >= 250 && i < 360);
    const r = pas({
      dt: 1 / 60,
      temps: i / 60,
      droite: +droite,
      gauche: +!droite,
    });
    assert.ok(r.dessin.some(([op]) => op === "camera"));
    fin = r.resultat?.[0];
  }
  assert.equal(fin, 1);
});
test("Rouler sans changer de voie donne un échec", () => {
  const pas = construire(exemple("piste"));
  let fin;
  for (let i = 0; i < 240 && !fin; i++)
    fin = pas({ dt: 1 / 60, droite: 1 }).resultat?.[0];
  assert.equal(fin, -1);
});
test("Trois pressions distinctes sont requises pour gagner en 2D", () => {
  const pas = construire(exemple("cible"));
  assert.equal(pas({ action: 1 }).score[0], 1);
  assert.equal(pas({ action: 1 }).score[0], 1);
  pas();
  assert.equal(pas({ action: 1 }).score[0], 2);
  pas();
  assert.equal(pas({ action: 1 }).resultat[0], 1);
});
test("Les deux parties ont chacune leur mémoire", () => {
  const jeu = exemple("cible"),
    a = construire(jeu),
    b = construire(jeu);
  assert.equal(a({ action: 1 }).score[0], 1);
  assert.equal(b().score[0], 0);
});
test("Seules les opérations du format sont admises dans toutes les branches", () => {
  const j = exemple("cible");
  for (const nom of [
    "lireFichier",
    "reseau",
    "compte",
    "script",
    "evaluation",
    "importer",
    "stockage",
  ]) {
    assert.throws(
      () => construire({ ...j, programme: [["si", 0, [[nom]]]] }),
      /Instruction/,
    );
  }
  assert.throws(() => construire({ ...j, script: "inconnu" }), /Champs/);
  assert.throws(
    () => construire({ ...j, programme: [["poser", "dt", 1]] }),
    /Instruction/,
  );
  assert.throws(
    () => construire({ ...j, programme: [["repeter", 129, []]] }),
    /Instruction/,
  );
});
test("Les budgets arrêtent les calculs, valeurs et dessins excessifs", () => {
  const j = exemple("cible");
  assert.throws(
    () =>
      construire({
        ...j,
        programme: [["repeter", 128, [["repeter", 128, [["poser", "x", 1]]]]]],
      })(),
    /Budget/,
  );
  assert.throws(
    () =>
      construire({
        ...j,
        programme: [["repeter", 128, [["repeter", 5, [["fond", 0]]]]]],
      })(),
    /formes/,
  );
  assert.throws(
    () => construire({ ...j, programme: [["fond", Infinity]] }),
    /Nombre/,
  );
  assert.throws(() => interpreter(Buffer.alloc(262145)), /256/);
  assert.throws(() => interpreter(Buffer.from('{"id":1,"id":2}')), /double/);
});
test("Le lecteur reste autonome et les textes restent des données", () => {
  const j = exemple("cible");
  const html = lecteur({ ...j, titre: "__MACHINE__ & bleu" });
  assert.match(html, /connect-src 'none'/);
  assert.match(html, /__MACHINE__ \\u0026 bleu/);
  assert.doesNotMatch(
    html,
    /eval\(|new Function|innerHTML|fetch\(|XMLHttpRequest|localStorage|document\.cookie/,
  );
});
test("Le lecteur autonome conserve sa notice MIT complète", () => {
  const licence = readFileSync(new URL("LICENSE", import.meta.url), "utf8");
  assert.ok(lecteur(exemple("cible")).includes(licence));
});
const moderne = (...programme) => ({...exemple("cible"), format:3, joueurs:1, programme});
test("Deux groupes de commandes distincts, sans modifier les anciennes parties",()=>{
  const j = moderne(["disque","gauche","gauche2",4,0],["score",["+",["*","action",10],"action2"]]);
  assert.throws(()=>construire(j));
  const pas = construire({...j,joueurs:2,action2:"servir"});
  const r = pas({gauche2:1,action:1});
  assert.deepEqual(r.dessin,[["disque",0,1,4,0]]);
  assert.deepEqual(r.score,[10]);
  assert.deepEqual(pas({action2:1}).score,[1]);
  assert.deepEqual(pas({action:1,action2:1}).score,[11]);
  assert.throws(()=>construire({...j,joueurs:3}));
  assert.throws(()=>construire({...j,joueurs:2}));
});
test("Un dialogue est une ligne fixe, même dans une branche inactive",()=>{
  const texte = s=>["texte",s,80,40,22,0];
  const j=moderne(texte("À l'aube & au port"));
  assert.match(lecteur(j),/À l'aube \\u0026 au port/);
  assert.deepEqual(construire(j)().dessin,j.programme);
  for(const s of ["", "a".repeat(101), "abc\u202e", "<b>", ["+",1,2], 123])
    assert.throws(()=>construire(moderne(["si",0,[texte(s)]])),/Texte/);
  assert.throws(()=>construire(moderne(["repeter",25,[texte("Oui")]]))(),/textes/);
  assert.throws(()=>construire({...exemple("cible"),programme:j.programme}),/Instruction/);
});
test("Dérapage, vecteurs et tracés restent numériques et bornés",()=>{
  const j=moderne(["triangle",0,1,2,3,4,5,0],["trait",0,0,["distance",3,4],["angle",1,0],["borne",95,1,24],0]);
  assert.deepEqual(construire(j)().dessin[1],["trait",0,0,5,Math.PI/2,24,0]);
  assert.throws(()=>construire(moderne(["trait",0,0,0,0,0,"inconnu"])));
  assert.throws(()=>construire(moderne(["si",0,[["reseau"]]])),/Instruction/);
});
for(const nom of ["col-de-braise-3","perles-jumelles-3","averse-3"]){
  test("Démarrage et autonomie de "+nom,()=>{
    const jeu=exemple(nom);
    assert.equal(jeu.format,3);
    const html=lecteur(jeu);
    assert.match(html,/connect-src 'none'/);
    assert.doesNotMatch(html,/eval\(|new Function|innerHTML|fetch\(|XMLHttpRequest|localStorage|document\.cookie/);
  });
}
test("Un jeu de format 2 conserve son titre avec emoji composé",()=>{
  const j={...exemple("cible"),titre:"Le vol 👩‍✈️"};
  assert.equal(interpreter(Buffer.from(JSON.stringify(j))).titre,j.titre);
});

test("Les aides ne proposent que les commandes lues par les six exemples", () => {
  const attendues = {
    cible: ["action"],
    piste: ["action", "droite", "gauche"],
    "col-de-braise-3": ["action", "bas", "droite", "gauche", "haut"],
    "perles-jumelles-3": ["action", "action2", "clic"],
    "lanternes-du-quai-3": ["appui", "droite", "gauche"],
    "averse-3": ["action", "bas", "clic", "droite", "gauche", "haut"],
  };
  for (const [nom, liste] of Object.entries(attendues)) {
    const touches = new Set();
    construire(exemple(nom), null, touches);
    assert.deepEqual([...touches].filter(x => !["temps", "dt", "px", "py"].includes(x)).sort(), liste, nom);
  }
  const touches = new Set();
  construire(moderne(["texte", "droite", 100, 100, 16, 0]), null, touches);
  assert.equal(touches.size, 0);
});

test("Au col, le volant déplace la voiture et sa caméra, les pédales changent la vitesse", () => {
  const jeu = exemple("col-de-braise-3");
  function mesurer(donnees) {
    const pas = construire(jeu);
    let r = pas({ action: 1 });
    for (let i=1; i<=12; i++) r = pas({dt: 1/60, temps: i/60, ...donnees});
    const camera = r.dessin.find(t => t[0] === "camera");
    const voiture = r.dessin.find(t => t[0] === "bloc" && t[3] === 0 && t[2] > 0);
    return { position:camera[1], vitesse:r.score[0], voiture };
  }
  const toutDroit = mesurer({});
  const gauche = mesurer({ gauche:1 });
  const droite = mesurer({ droite:1 });
  assert.ok(gauche.position < toutDroit.position && toutDroit.position < droite.position);
  assert.ok(gauche.voiture && droite.voiture && gauche.voiture[1] < droite.voiture[1]);
  assert.ok(mesurer({haut:1}).vitesse > toutDroit.vitesse);
  assert.ok(mesurer({bas:1}).vitesse < toutDroit.vitesse);
  assert.deepEqual(mesurer({gauche:1,droite:1}), toutDroit);
});

test("Le col reste gagnable au seul clic, une course sans dérapage se perd", () => {
  const jeu = exemple("col-de-braise-3");
  for (const aide of [true,false]) {
    const pas = construire(jeu);
    let or=50,metres=0,r=pas({action:1});
    for (let i=1;i<=660 && !r.resultat;i++) {
      const clic=+(aide && metres>=or);
      if (clic) or+=100;
      r=pas({ dt:0.05,temps:0.05*i,action:clic,clic });
      metres+=r.score[0]/3.6 * 0.05;
    }
    assert.equal(r.resultat?.[0],aide ? 1 : -1);
  }
});
test("La partie du contrôle se joue chez soi et nomme ce qu’elle ne montre pas", async () => {
  for (const nom of ["cible", "piste"]) {
    const { manquants, immobile, instants } = partieFormat2(exemple(nom));
    assert.deepEqual(manquants, [], nom);
    assert.equal(immobile, false);
    assert.equal(instants.length, 6);
  }
  const jeu = JSON.parse(fichier("cible"));
  // Une victoire peinte par un choix n’est pas vue, par une variable elle l’est.
  const rare = ["=", "temps", 99];
  const disque = (couleur) => ["disque", 80, 80, 20, couleur];
  const avec = (...ajout) => partieFormat2({ ...jeu, variables: { ...jeu.variables, teinte: 255 }, programme: [...jeu.programme, ...ajout] });
  const [[nom, place]] = avec(disque(["choix", rare, 1, 2])).manquants;
  assert.match(nom, /^côté vrai de \["choix",\["=","temps",99\]/);
  assert.equal(place, String(jeu.programme.length));
  assert.equal(avec(["si", rare, [disque(1)]]).manquants[0][0], "disque");
  assert.deepEqual(avec(["si", rare, [["poser", "teinte", 1]]], disque("teinte")).manquants, []);
  const { lignes, absents } = await essayer([chemin("cible")]);
  assert.equal(absents.length, 0);
  assert.match(lignes.at(-1), /garde donc le dernier mot/);
  const dossier = mkdtempSync(join(tmpdir(), "ricochet-"));
  const rareSeule = join(dossier, "rare.ricochet"), fragile = join(dossier, "fragile.ricochet");
  writeFileSync(rareSeule, JSON.stringify({ ...jeu, programme: [...jeu.programme, ["si", rare, [disque(1)]]] }));
  // Un dessin absent informe, il n’empêche rien.
  const r = await essayer([rareSeule]);
  assert.deepEqual([r.defauts.length, r.absents.length], [0, 1]);
  assert.match(r.lignes.join(), /peut paraître quand même/);
  writeFileSync(fragile, JSON.stringify({ ...jeu, programme: [...jeu.programme, ["si", "gauche", [["repeter", 64, Array(9).fill(disque(1))]]]] }));
  await assert.rejects(essayer([fragile]), /essaie « gauche »/);
  rmSync(dossier, { recursive: true });
  // Au format 3, la partie suit le trajet du fichier, ou quelques touches sans lui.
  const sans = await essayer([chemin("averse-3")]);
  assert.match(sans.lignes[0], /^Sans trajet/);
  assert.ok(sans.absents.length > 0);
});
const complet = () => ({
  format: 3, id: "lucioles", version: "1.0.0", titre: "Les lucioles", auteur: "Essai",
  but: "Attrape la luciole", action: "attraper", joueurs: 1, langue: "fr",
  langues: { en: { "Les lucioles": "Fireflies", "Attrape la luciole": "Catch the firefly", "attraper": "catch", "Prise !": "Caught!", "Nuit": "Night" } },
  fin: { gagne: "Prise !" },
  images: { luciole: { largeur: 2, hauteur: 2, palette: [0xffee88, 0x334455], vues: ["01.0", "10.1"] } },
  sons: { cloche: { onde: "ronde", notes: [[0, 0.2, 660, 880, 0.5]] } },
  tables: { nid: [480, 270, 0] },
  variables: { n: 0 },
  trajet: [[10, ""], [5, "droite"], [3, "clic", 480, 270]],
  couverture: 4,
  programme: [
    ["fond", 1], ["image", "luciole", "n", ["lire", "nid", 0], ["lire", "nid", 1], 40, 40, 0.2],
    ["texte", "Nuit", 480, 60, 24, 16777215, 0], ["nombre", ["lire", "nid", 2], 900, 60, 24, 16777215, 1],
    ["poser", "n", ["+", "n", 1]], ["ecrire", "nid", 2, "n"], ["ecrire", "nid", 0, ["+", 480, "n"]],
    ["si", "appui", [["jouer", "cloche", 1], ["resultat", 1]]],
  ],
});
test("Images, langues, sons, tables et trajet du format 3 restent des données bornées", () => {
  const vus = [];
  const jeu = interpreter(Buffer.from(JSON.stringify(complet())));
  const pas = commandesDuTrajet(jeu);
  assert.equal(pas.length, 18);
  const bilan = derouler(jeu, (i) => pas[i], { voir: (_, r) => vus.push(r) });
  assert.equal(bilan.issue, 1);
  assert.equal(bilan.pas, 16);
  assert.deepEqual(vus[0].dessin[1], ["image", "luciole", 0, 480, 270, 40, 40, 0.2]);
  assert.deepEqual(vus[1].dessin[1].slice(0, 4), ["image", "luciole", 1, 481]);
  assert.equal(vus[3].dessin[3][1], "3");
  assert.deepEqual(vus.at(-1).jouer, [["cloche", 1]]);
  const en = construire(jeu, null, null, "en")();
  assert.equal(en.dessin[2][1], "Night");
  // Une nouvelle partie repart des tables du fichier.
  assert.equal(construire(jeu)().dessin[3][1], "0");
  for (const [abime, raison] of [
    [(j) => (j.images.luciole.vues[0] = "012"), /pixels/],
    [(j) => (j.images.luciole.vues[0] = "0129"), /palette/],
    [(j) => (j.images.luciole.palette = Array(65).fill(0)), /./],
    [(j) => (j.images.luciole.vues = Array(97).fill("0101")), /./],
    [(j) => (j.sons.cloche.onde = "fichier"), /Onde/],
    [(j) => (j.sons.cloche.notes = Array(65).fill([0, 1, 200, 200, 1])), /./],
    [(j) => (j.tables.nid = Array(8193).fill(0)), /./],
    [(j) => (j.langues.es = {}), /Langue/],
    [(j) => (j.langues.en["Phrase inutile"] = "Unused"), /traduction/],
    [(j) => (j.langues.en.Nuit = "<b>"), /./],
    [(j) => (j.trajet = [[10801, ""]]), /hors limites/],
    [(j) => (j.trajet = Array(4).fill([3600, ""])), /trois minutes/],
    [(j) => (j.trajet = [[1, "Escape"]]), /inconnue/],
    [(j) => (j.couverture = 99), /./],
    [(j) => (j.programme[1][1] = "absente"), /./],
    [(j) => (j.adresse = "https"), /Champs/],
    [(j) => (j.format = 2), /Champs/],
  ]) {
    const j = complet();
    abime(j);
    assert.throws(() => construire(j), raison, String(abime));
  }
});
test("Un jeu pèse 256 Kio au plus, quelle que soit sa structure", () => {
  const plein = (j, n) => Buffer.from(JSON.stringify(j).padEnd(n - Buffer.byteLength(JSON.stringify(j)) + JSON.stringify(j).length));
  interpreter(plein(complet(), 262144));
  assert.throws(() => interpreter(plein(complet(), 262145)), /256/);
  interpreter(plein(JSON.parse(fichier("cible")), 262144));
  assert.throws(() => interpreter(plein(JSON.parse(fichier("cible")), 262145)), /256/);
});
test("La surface des images est bornée à chaque pas", () => {
  const nom = Object.keys(complet().images)[0];
  const avec = (n, l, h) => {
    const j = complet();
    j.programme.push(["repeter", n, [["image", nom, 0, 480, 270, l, h]]]);
    return construire(j);
  };
  avec(20, 960, 540)();
  // Une petite image, même très nombreuse, ou ce qui dépasse de l’écran ne coûte rien de plus.
  avec(128, 40, 40)();
  avec(20, 90000, -90000)();
  assert.throws(() => avec(30, 960, -540)(), /grandes images/);
});
test("Une consigne trop longue pour les petites fenêtres est signalée", async (t) => {
  const dossier = mkdtempSync(join(tmpdir(), "ricochet-consigne-"));
  t.after(() => rmSync(dossier, { recursive: true }));
  const voir = async (suite) => {
    const f = join(dossier, "jeu.ricochet");
    writeFileSync(f, JSON.stringify({ ...JSON.parse(fichier("cible")), ...suite }));
    return (await essayer([f])).lignes.filter((l) => l.startsWith("À raccourcir"));
  };
  assert.deepEqual(await voir({}), []);
  assert.equal((await voir({ action: "a".repeat(80), but: "b".repeat(99) })).length, 2);
});
test("Un trajet enregistré par un robot se rejoue à l’identique", async (t) => {
  const dossier = mkdtempSync(join(tmpdir(), "ricochet-trajet-"));
  t.after(() => rmSync(dossier, { recursive: true }));
  const { trajet, couverture, ...sans } = complet();
  const ici = (n) => join(dossier, n);
  writeFileSync(ici("jeu.ricochet"), JSON.stringify(sans));
  writeFileSync(ici("robot.mjs"), 'export default (i, v) => v.get("n") > 30 ? { touches: "clic", px: 99, py: 12.34 } : "gauche action"');
  const ecrit = await essayer([ici("jeu.ricochet"), ici("robot.mjs"), ici("avec.ricochet")]);
  const relu = await essayer([ici("avec.ricochet")]);
  assert.deepEqual(relu, ecrit);
  assert.match(relu.lignes[0], /victoire/);
  assert.deepEqual(JSON.parse(readFileSync(ici("avec.ricochet"))).trajet, [[31, "action gauche"], [1, "clic", 99, 12.3]]);
  await assert.rejects(essayer([ici("jeu.ricochet"), ici("robot.mjs"), ici("avec.ricochet")]), /EEXIST/);
});

test("Une erreur dit où corriger et de combien un plafond est dépassé", async (t) => {
  const dossier = mkdtempSync(join(tmpdir(), "ricochet-"));
  t.after(() => rmSync(dossier, { recursive: true }));
  const cible = new URL("exemples/cible.ricochet", import.meta.url);
  const lire = async (changer) => {
    const jeu = JSON.parse(readFileSync(cible));
    changer(jeu);
    const fichier = join(dossier, "jeu.ricochet");
    writeFileSync(fichier, JSON.stringify(jeu));
    return essayer([fichier]);
  };
  const rang = JSON.parse(readFileSync(cible)).programme.length;
  const ajouter = (i) => (j) => j.programme.push(i);
  for (const [changer, attendu] of [
    [ajouter(["si", 1, [["fond", 1], ["bloc", 0, 0, 0, 1, 1, 1, 255]]]), `programme[${rang}][2][1], « bloc » attend 8 paramètres et en reçoit 7`],
    [ajouter(["disque", "perdue", 1, 1, 1]), `programme[${rang}][1], la variable « perdue » n’est pas déclarée`],
    [ajouter(["disque", ["max", 1], 1, 1, 1]), "« max » attend 2 valeurs et en reçoit 1"],
    [ajouter(["texte", "Bonjour", 1, 1, 20, 1]), "demande la structure complète"],
    [ajouter(["poser", "gauche", 1]), "« poser » change une variable déclarée"],
    [(j) => (j.but = "a".repeat(130)), "Le champ « but » fait 130 signes, 100 au plus"],
    [ajouter(["repeter", 120, [["repeter", 5, [["disque", 1, 1, 1, 1]]]]]), "de trop"],
  ])
    await assert.rejects(lire(changer), (e) => e.message.includes(attendu) || assert.fail(e.message));
  assert.match((await lire(() => {})).lignes[1], /^Au plus \d+ dessins sur 512 et \d+ calculs/);
  // Trois répétitions de plus que le plafond se comptent exactement.
  const jeu = JSON.parse(readFileSync(cible)), base = (await mesurer(jeu)).dessins;
  jeu.programme.push(...Array.from({ length: 515 - base }, () => ["disque", 1, 1, 1, 1]));
  assert.equal((await mesurer(jeu)).dessins, 515);
});

test("Les paramètres annoncés dans les erreurs sont ceux du lecteur", () => {
  const jeu = JSON.parse(readFileSync(new URL("exemples/cible.ricochet", import.meta.url)));
  const images = { a: { largeur: 1, hauteur: 1, palette: [0], vues: ["0"] } };
  const sons = { a: { onde: "douce", notes: [[0, 0.1, 440, 440, 1]] } };
  const complet = { ...jeu, format: 3, joueurs: 1, images, sons, tables: { a: [0] } };
  const premiers = { poser: [Object.keys(jeu.variables)[0]], si: [1, [], []], repeter: [2, []], texte: ["Mot"], image: ["a"], ecrire: ["a"], jouer: ["a"] };
  for (const [modele, fiches] of [[jeu, INSTRUCTIONS], [complet, { ...INSTRUCTIONS, ...AJOUTS }]])
    for (const [nom, [nombres]] of Object.entries(fiches))
      for (let n = 1; n < 10; n++) {
        const debut = premiers[nom] ?? [];
        const args = [...debut, ...Array(10).fill(1)].slice(0, n);
        const essai = () => construire({ ...modele, programme: [...modele.programme, [nom, ...args]] });
        nombres.includes(n) ? essai() : assert.throws(essai, undefined, `${nom} ${n}`);
      }
});

test("Sans traduction, le lecteur garde la langue du jeu au lieu de mêler deux langues", () => {
  const seul = JSON.parse(readFileSync(new URL("exemples/averse-3.ricochet", import.meta.url), "utf8"));
  assert.ok(seul.langues.en);
  assert.doesNotMatch(lecteur(seul), /<html[^>]*data-langue/);
  delete seul.langues;
  assert.match(lecteur(seul), /<html lang="fr" data-langue="fr">/);
  assert.match(lecteur({ ...seul, langue: "en" }), /<html lang="en" data-langue="en">/);
});

test("L’exemple complet se gagne avec son robot, et son trajet enregistré est celui du robot", async () => {
  const dossier = mkdtempSync(join(tmpdir(), "ricochet-"));
  try {
    const complet = exemple("lanternes-du-quai-3");
    for (const champ of ["tables", "sons", "fin", "langues", "trajet", "couverture"]) assert.ok(champ in complet, champ);
    const { trajet, couverture, ...sans } = complet;
    const depart = join(dossier, "sans.ricochet"), sortie = join(dossier, "avec.ricochet");
    writeFileSync(depart, JSON.stringify({ ...sans, couverture }));
    const robot = fileURLToPath(new URL("exemples/lanternes-du-quai.robot.mjs", import.meta.url));
    await assert.rejects(essayer([depart, robot, sortie]), /La couverture se choisit dans le trajet/);
    writeFileSync(depart, JSON.stringify(sans));
    const { lignes } = await essayer([depart, robot, sortie]);
    assert.ok(lignes.some((l) => l.includes("victoire, score 12")));
    assert.deepEqual(JSON.parse(readFileSync(sortie)).trajet, trajet);
  } finally {
    rmSync(dossier, { recursive: true });
  }
});
