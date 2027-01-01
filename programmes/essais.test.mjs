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
