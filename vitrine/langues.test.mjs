// Chaque jeu en plusieurs langues garde les mêmes textes dans chacune, et n'en demande aucun qui manque.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import vm from "node:vm";
const racine = new URL("../", import.meta.url);
const jeux = { Catastrophes: "catastrophes/", "Salon de soin": "jeux/soin/soin/", Cube: "jeux/cube/cube/", Relais: "jeux/relais/relais/", Ruelle: "jeux/ruelle/scene/" };
const lire = f => readFileSync(new URL(f, racine), "utf8");
const formes = ["zero", "one", "two", "few", "many", "other"];
function plat(o, avant = "", l = new Map()) {
  for (const [k, v] of Object.entries(o)) {
    if (typeof v === "object" && !("other" in v)) plat(v, avant + k + ".", l);
    else l.set(avant + k, v);
  }
  return l;
}
function charger(dossier) {
  const window = {};
  const codes = readdirSync(new URL(dossier + "langues/", racine)).filter(f => f !== "langue.js").map(f => f.replace(".js", ""));
  for (const code of codes) vm.runInNewContext(lire(dossier + "langues/" + code + ".js"), { window });
  assert.deepEqual(Object.keys(window.ricochetTextes).sort(), codes.sort());
  return window.ricochetTextes;
}
const valeurs = x => [...new Set((typeof x === "string" ? [x] : Object.values(x)).flatMap(s => s.match(/\{\w+\}/g) ?? []))].map(s => s.toLowerCase()).sort();
function regle(dossier, requete, langue) {
  const ou = { window: { ricochetTextes: charger(dossier) }, location: { search: requete }, navigator: { language: langue, languages: [langue] },
    document: { documentElement: {}, querySelectorAll: () => [] }, URLSearchParams, Intl, console: { error(m) { throw Error(m); } } };
  vm.runInNewContext(lire(dossier + "langues/langue.js"), ou);
  return ou.window.ricochetLangue;
}
for (const [nom, dossier] of Object.entries(jeux)) {
  test(nom + " a les mêmes textes dans chaque langue", () => {
    const textes = charger(dossier), modele = plat(textes.fr);
    for (const [code, t] of Object.entries(textes)) {
      const l = plat(t);
      assert.deepEqual([...l.keys()].sort(), [...modele.keys()].sort(), code);
      for (const [cle, x] of l) {
        for (const s of typeof x === "string" ? [x] : Object.values(x)) assert.ok(typeof s === "string" && s.trim(), code + " " + cle);
        if (typeof x !== "string") assert.ok(Object.keys(x).every(f => formes.includes(f)), code + " " + cle);
        assert.deepEqual(valeurs(x), valeurs(modele.get(cle)), code + " " + cle);
      }
    }
  });
  test(nom + " ne demande aucun texte absent et charge ses langues", () => {
    const modele = plat(charger(dossier).fr);
    const { fichiers } = JSON.parse(lire(dossier + "fichiers.json"));
    const pages = fichiers.filter(f => f.endsWith(".html") && lire(dossier + f).includes("data-texte")).map(f => lire(dossier + f));
    assert.ok(pages.length >= 2);
    for (const f of readdirSync(new URL(dossier + "langues/", racine))) {
      assert.ok(fichiers.includes("langues/" + f), f);
      for (const page of pages) assert.ok(page.includes('src="./langues/' + f + '"'), f);
    }
    const code = fichiers.filter(f => /\.(js|html)$/.test(f) && !/^(vendor|langues)\//.test(f)).map(f => { try { return lire(dossier + f); } catch { return ""; } }).join("\n");
    const groupes = Object.keys(charger(dossier).fr).join("|");
    for (const [, cle] of code.matchAll(new RegExp("['\"]((?:" + groupes + ")\\.[\\w.-]+)['\"]", "g")))
      if (!/\.(js|json|bin)$/.test(cle)) assert.ok(modele.has(cle), cle);
    for (const [, cle] of code.matchAll(/data-(?:texte|etiquette)="([^"]+)"/g)) assert.ok(modele.has(cle), cle);
  });
  test(nom + " suit la galerie, puis le système, puis l’anglais", () => {
    assert.equal(lire(dossier + "langues/langue.js"), lire("catastrophes/langues/langue.js"));
    for (const [requete, systeme, attendu] of [["?lang=en", "fr-FR", "en"], ["?lang=fr", "en-US", "fr"], ["", "fr-CA", "fr"], ["", "en-GB", "en"], ["", "de-DE", "en"], ["?lang=xx", "fr-FR", "fr"]])
      assert.equal(regle(dossier, requete, systeme).code, attendu, requete + " " + systeme);
  });
}
test("Les défis de Catastrophes ont un nom et une consigne dans chaque langue", async () => {
  const { default: defis } = await import("../catastrophes/jeu/defis.js");
  for (const t of Object.values(charger("catastrophes/")))
    assert.deepEqual(Object.keys(t.defis).sort(), defis.map(d => d.id).sort());
});
test("Les phrases se remplissent et s’accordent", () => {
  const fr = regle("catastrophes/", "?lang=fr", "fr"), en = regle("catastrophes/", "?lang=en", "fr");
  assert.equal(fr.t("progres.maisons", { n: 0, sur: 3 }), "0 maison à terre sur 3");
  assert.equal(fr.t("progres.maisons", { n: 2, sur: 3 }), "2 maisons à terre sur 3");
  assert.equal(en.t("etoiles.coups", { n: 1 }), "In 1 shot");
  assert.equal(en.nombre(43.934, 2), "43.93");
  assert.equal(fr.nombre(1.5, 1), "1,5");
});
