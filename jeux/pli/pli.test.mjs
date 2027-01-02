import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { deflateSync, gzipSync } from 'node:zlib';
import { deplier } from './pli.js';
import { plier } from './plier.mjs';
const lire = f => readFileSync(new URL(f, import.meta.url)), egal = (a, b) => assert.equal(Buffer.compare(Buffer.from(a), Buffer.from(b)), 0);
// Des sommets qui avancent doucement, puis du hasard, puis une queue qui ne tombe pas juste.
const brut = (() => { const f = new Float32Array(150000); for (let i = 0; i < f.length; i++) f[i] = Math.sin(i / 90) + i % 3; let h = 7; return Buffer.concat([Buffer.from(f.buffer), Buffer.from(Uint8Array.from({ length: 70001 }, () => (h = h * 1103515245 + 12345 & 0x7fffffff) >> 16))]); })();
test('Chaque jeu lit avec le même lecteur', () => { for (const j of ['village/scene', 'promenades/scene', 'marteau/marteau', 'cube/cube']) egal(lire('./pli.js'), lire(`../${j}/pli.js`)); });
test('Le rangement rend chaque octet, même arrivé par petits morceaux', async () => {
  const range = plier(brut); assert.ok(range.length < deflateSync(brut, { level: 9 }).length);
  egal(await deplier(new Response(range)), brut); let i = 0, dit = 0;
  const miettes = new ReadableStream({ pull(s) { if (i >= range.length) s.close(); else s.enqueue(new Uint8Array(range.subarray(i, i += i < 99 ? 7 : 4099))); } });
  egal(await deplier(new Response(miettes, { headers: { 'content-length': String(range.length) } }), { avancer: p => { assert.ok(p >= dit && p <= 1); dit = p; } }), brut); assert.equal(dit, 1);
});
test('Les anciens fichiers se lisent toujours', async () => {
  const tete = Buffer.alloc(16); tete.write('JPZLIB1'); tete.writeBigUInt64LE(BigInt(brut.length), 8);
  egal(await deplier(new Response(Buffer.concat([tete, deflateSync(brut)]))), brut); egal(await deplier(new Response(gzipSync(brut))), brut); egal(await deplier(new Response(brut)), brut);
});
test('Un fichier coupé, menteur ou démesuré est refusé', async () => {
  const range = plier(brut), faux = (o, v) => { const b = Buffer.from(range); b.writeUInt32LE(v, o); return b; };
  for (const b of [range.subarray(0, 20), range.subarray(0, range.length >> 1), faux(8, brut.length - 400000), faux(8, brut.length + 1), faux(16, 0), faux(20, 9e6)]) await assert.rejects(deplier(new Response(b)));
  await assert.rejects(deplier(new Response(range), { plafond: 1000 }), /plus grand/);
});
test("Chaque page qui lit un fichier rangé importe le lecteur commun, identique partout", async () => {
  const { readdirSync, readFileSync } = await import("node:fs"), ici = new URL("../", import.meta.url), commun = readFileSync(new URL("./pli.js", import.meta.url), "utf8");
  let lecteurs = 0;
  for (const jeu of ["chut/chut/", "cube/cube/", "marteau/marteau/", "promenades/scene/", "village/scene/"]) {
    const dossier = new URL(jeu, ici); assert.equal(readFileSync(new URL("pli.js", dossier), "utf8"), commun, jeu);
    for (const f of readdirSync(dossier).filter(f => f.endsWith(".js") && f !== "pli.js")) {
      const t = readFileSync(new URL(f, dossier), "utf8"); if (!/\bdeplier\(/.test(t)) continue;
      assert.match(t, /import\s*\{\s*deplier\s*\}\s*from\s*["']\.\/pli\.js["']/, jeu + f); lecteurs++;
    }
  }
  assert.ok(lecteurs >= 5);
});
