import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { construire } from "./machine.mjs";
import { interpreter, lecteur } from "./lire.mjs";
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
