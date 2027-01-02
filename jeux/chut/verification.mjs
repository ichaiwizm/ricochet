import { test, after } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { once } from "node:events";
import { servir } from "./jouer.mjs";
const s = servir();
after(() => s.close());
await once(s, "listening");
const base = "http://127.0.0.1:" + s.address().port;
test("Les fichiers du jeu répondent depuis la boucle locale", async () => {
  const noms = JSON.parse(
    readFileSync(new URL("./chut/fichiers.json", import.meta.url)),
  ).fichiers;
  for (const nom of noms) {
    if (nom.endsWith(".txt")) continue;
    const r = await fetch(base + "/" + nom);
    assert.equal(r.status, 200, nom);
    assert.ok((await r.arrayBuffer()).byteLength > 0);
  }
  const monde = Buffer.from(await (await fetch(base + "/maison/monde.bin")).arrayBuffer());
  assert.equal(monde.subarray(0, 7).toString(), "JPPLI01");
  const page = await fetch(base + "/");
  assert.match(await page.text(), /commandes.js/);
  assert.match(
    page.headers.get("Content-Security-Policy"),
    /frame-ancestors 'none'/,
  );
});
test("Le serveur local ne reçoit ni modification ni ressources non déclarées", async () => {
  assert.equal((await fetch(base + "/", { method: "POST" })).status, 403);
  assert.equal((await fetch(base + "/LICENSE")).status, 404);
  assert.equal(
    (
      await fetch(base + "/", {
        headers: { Origin: "https://example.invalid" },
      })
    ).status,
    403,
  );
});
