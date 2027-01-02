import { test, after } from "node:test";
import assert from "node:assert/strict";
import { cpSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { createHash } from "node:crypto";
import { once } from "node:events";
import { servir } from "./jouer.mjs";
import { ressources } from "./ressources.mjs";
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
test("Les sons et la musique concordent avec les crédits", () => {
  const { sons } = lire("sons/sons.json");
  const variantes = Object.values(sons).flatMap((x) => x.variantes);
  assert.equal(variantes.length, 109);
  const credits = readFileSync(new URL("./SONS.md", import.meta.url), "utf8");
  for (const v of variantes) {
    assert.equal(sha(ressources.get("sons/" + v.fichier)), v.sha256, v.fichier);
    assert.ok(["CC0 1.0", "Domaine public"].includes(v.licence) && v.auteur && v.source);
    assert.ok(credits.includes(v.fichier) && credits.includes(v.source) && credits.includes(v.sha256), v.fichier);
  }
  for (const m of lire("musiques/musiques.json").morceaux)
    for (const f of [m, m.fins]) assert.equal(sha(ressources.get("musiques/" + f.fichier)), f.sha256);
  for (const page of ["ORIGINES.md", "scene/credits.html"])
    assert.match(readFileSync(new URL("./" + page, import.meta.url), "utf8"), /100STYLE[\s\S]*Ian Mason, Sebastian Starke et Taku Komura/);
});
test("Sayo descend la ruelle jusqu’à l’eau avec le moteur du navigateur", async () => {
  const temporaire = mkdtempSync(join(tmpdir(), "ruelle-"));
  after(() => rmSync(temporaire, { recursive: true }));
  cpSync(fileURLToPath(new URL("./scene/simulation.js", import.meta.url)), join(temporaire, "simulation.mjs"));
  for (const nom of ["lecteur.mjs", "lecteur.wasm"]) writeFileSync(join(temporaire, nom), ressources.get(nom));
  // La page lit ses fichiers sur le réseau : ici, dans l'archive.
  const reseau = globalThis.fetch;
  globalThis.fetch = async (u) => {
    const nom = String(u).replace(/^\.\//, ""), b = ressources.get(nom) ?? readFileSync(new URL("./scene/" + nom, import.meta.url));
    return new Response(b, { headers: { "content-length": String(b.length) } });
  };
  after(() => { globalThis.fetch = reseau; });
  const { ouvrir } = await import(pathToFileURL(join(temporaire, "simulation.mjs")));
  const { m } = await ouvrir();
  await trajet(m, readFileSync(new URL("./essais/descente.txt", import.meta.url), "utf8"));
  const o = m._etat() / 4;
  assert.ok(m.HEAPF32[o + 1] < -29.5);
});
