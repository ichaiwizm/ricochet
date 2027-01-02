import { test } from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { construire } from "./machine.mjs";
import { interpreter, lecteur } from "./lire.mjs";
import { essayer } from "./essayer.mjs";
import { partieFormat2 } from "./trajet.mjs";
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

test("Les aides ne proposent que les commandes lues par les cinq exemples", () => {
  const attendues = {
    cible: ["action"],
    piste: ["action", "droite", "gauche"],
    "col-de-braise-3": ["action", "bas", "droite", "gauche", "haut"],
    "perles-jumelles-3": ["action", "action2", "clic"],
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
test("La partie du contrôle se joue chez soi et nomme ce qu’elle ne montre pas", () => {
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
  const { lignes, absents } = essayer([chemin("cible")]);
  assert.equal(absents.length, 0);
  assert.match(lignes.at(-1), /garde donc le dernier mot/);
  const dossier = mkdtempSync(join(tmpdir(), "ricochet-"));
  const rareSeule = join(dossier, "rare.ricochet"), fragile = join(dossier, "fragile.ricochet");
  writeFileSync(rareSeule, JSON.stringify({ ...jeu, programme: [...jeu.programme, ["si", rare, [disque(1)]]] }));
  // Un dessin absent informe, il n’empêche rien.
  const r = essayer([rareSeule]);
  assert.deepEqual([r.defauts.length, r.absents.length], [0, 1]);
  assert.match(r.lignes.join(), /peut paraître quand même/);
  writeFileSync(fragile, JSON.stringify({ ...jeu, programme: [...jeu.programme, ["si", "gauche", [["repeter", 64, Array(9).fill(disque(1))]]]] }));
  assert.throws(() => essayer([fragile]), /essaie « gauche »/);
  rmSync(dossier, { recursive: true });
  assert.throws(() => essayer([chemin("averse-3")]), /reste local/);
});
