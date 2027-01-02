import { desserrer } from "./scene/serre.js";
import { test, after } from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { createHash } from "node:crypto";
import { once } from "node:events";
import { servir } from "./jouer.mjs";
import { ressources } from "./ressources.mjs";
import { Enchainement, solSous } from "./scene/son.js";
import { trajet } from "./essais/trajet.js";

const s = servir();
after(() => s.close());
await once(s, "listening");
const base = "http://127.0.0.1:" + s.address().port;
const lire = (nom) => JSON.parse(readFileSync(new URL("./scene/" + nom, import.meta.url)));
const sha = (x) => createHash("sha256").update(x).digest("hex");

test("Chaque fichier de la page répond depuis la boucle locale", async () => {
  for (const nom of lire("fichiers.json").fichiers) {
    const r = await fetch(base + "/" + nom);
    assert.equal(r.status, 200, nom);
    assert.ok((await r.arrayBuffer()).byteLength > 0);
  }
  const page = await fetch(base + "/");
  assert.match(await page.text(), /visite\.js/);
  assert.match(page.headers.get("Content-Security-Policy"), /frame-ancestors 'none'/);
  assert.equal((await fetch(base + "/", { method: "POST" })).status, 403);
  assert.equal((await fetch(base + "/ressources.json")).status, 404);
});
test("Les sons et les musiques concordent avec les crédits", () => {
  const { sons } = lire("mondes/commun/sons/sons.json");
  const variantes = Object.values(sons).flatMap((x) => x.variantes);
  assert.equal(variantes.length, 59);
  const credits = readFileSync(new URL("./SONS.md", import.meta.url), "utf8");
  for (const v of variantes) {
    assert.equal(sha(ressources.get("mondes/commun/sons/" + v.fichier)), v.sha256, v.fichier);
    assert.ok(["CC0 1.0", "Domaine public"].includes(v.licence) && v.auteur && v.source);
    assert.ok(credits.includes(v.fichier) && credits.includes(v.source) && credits.includes(v.sha256), v.fichier);
  }
  for (const m of Object.values(lire("mondes/commun/musiques/musiques.json").musiques))
    for (const f of [m, m.fins]) assert.equal(sha(ressources.get("mondes/commun/musiques/" + f.fichier)), f.sha256);
});
test("Le pas suit le sol et la musique change sur une fin de phrase", () => {
  const { pas } = lire("mondes/village-marees/sons.json");
  for (const [ou, son] of [[[4.4, -20, 0.5], "pas-ponton"], [[6, 2, 1.3], "pas-bois"], [[1.35, -13.6, 1.2], "pas-pierre"], [[0, 30, 5], "pas-mousse"]])
    assert.equal(solSous(pas, ou, 0).son, son);
  const { musiques } = lire("mondes/commun/musiques/musiques.json");
  const suite = new Enchainement([
    { ...musiques["jour-de-marche"], heures: [6, 17] },
    { ...musiques["fenetres-allumees"], heures: [17, 6] },
  ]);
  const jour = suite.prochain(12), fin = suite.prochain(22), nuit = suite.prochain(22);
  assert.deepEqual([jour.depuis, fin.fin, nuit.depuis], [0, true, 0]);
  assert.equal(fin.piste, jour.piste);
  assert.notEqual(nuit.piste, jour.piste);
});
test("Chaque phrase d’un lieu existe en anglais", () => {
  for (const { id } of lire("lieux.json").lieux) {
    const anglais = lire(`mondes/${id}/anglais.json`), { gestes, histoire } = lire(`mondes/${id}/gestes.json`);
    const phrases = [lire(`mondes/${id}/monde.json`).nom, ...histoire.etapes.map((e) => e.dit)];
    for (const g of gestes) phrases.push(...[g.verbe, g.titre].filter(Boolean), ...(g.pages ?? []), ...(g.repliques ?? []), ...(g.selon ?? []).flatMap((x) => x.repliques));
    for (const p of phrases) assert.ok(anglais[p], id + " : " + p);
  }
});
test("Les trajets de chaque lieu arrivent au bout avec le moteur du navigateur", async () => {
  const temporaire = mkdtempSync(join(tmpdir(), "village-"));
  after(() => rmSync(temporaire, { recursive: true }));
  const lecteur = join(temporaire, "lecteur.mjs");
  writeFileSync(lecteur, ressources.get("lecteur.mjs"));
  const { default: charger } = await import(pathToFileURL(lecteur));
  const trajets = { "village-marees": ["histoire", "sayo", "logis", "chat", "velo", "lecture-entier", "genzo", "jardin", "montee"], marees: ["histoire"] };
  for (const [lieu, noms] of Object.entries(trajets)) {
  const brut = await desserrer(new Response(ressources.get("mondes/" + lieu + "/monde.bin")), readFileSync(new URL("./scene/serre.wasm", import.meta.url)));
  for (const nom of noms) {
    const m = await charger({ wasmBinary: ressources.get("lecteur.wasm") });
    m.FS.mkdir("/lieu");
    for (const f of ["monde.json", "gestes.json"]) m.FS.writeFile("/lieu/" + f, readFileSync(new URL("./scene/mondes/" + lieu + "/" + f, import.meta.url)));
    const ou = m._reserver(brut.length);
    m.HEAPU8.set(brut, ou);
    assert.ok(m._demarrer(true), m.UTF8ToString(m._refus()));
    await trajet(m, readFileSync(new URL("./essais/trajets/" + lieu + "/" + nom + ".txt", import.meta.url), "utf8"));
  }
  }
});
test("Une maquette coupée ou abîmée est refusée", async () => {
  const lecteur = readFileSync(new URL("./scene/serre.wasm", import.meta.url)), lot = Buffer.from(ressources.get("mondes/village-marees/monde.bin"));
  const faux = (o, v) => { const b = Buffer.from(lot); b.writeUInt32LE(v, o); return b; }, refuse = (b, r) => assert.rejects(desserrer(new Response(b), lecteur, r));
  const blocs = lot.readUInt32LE(16), debut = 20 + 20 * blocs, gros = Buffer.from(lot); gros.fill(0x5a, debut + 3000, debut + 9000);
  for (const b of [lot.subarray(0, 10), lot.subarray(0, debut + 99), lot.subarray(0, debut + 2e6), faux(8, 1000), faux(16, 9e6), faux(20, 7), faux(28, 2 ** 31), faux(36, 9), gros]) await refuse(b);
  await refuse(lot, { plafond: 1000 });
});
