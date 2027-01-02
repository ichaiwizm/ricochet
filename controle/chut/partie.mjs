// Rejoue deux parties entières de Chut, touche par touche, sur le moteur livré. Sans navigateur ni image.
// node partie.mjs <copie du dépôt>   → code 0 si les deux parties finissent à la manivelle, dans l'ordre des étapes.
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"; import { tmpdir } from "node:os"; import { gunzipSync } from "node:zlib"; import { resolve } from "node:path"; import { pathToFileURL } from "node:url";
const { deplier } = await import(pathToFileURL(resolve(process.argv[2] ?? ".", "jeux/chut/chut/pli.js")));
const jeu = resolve(process.argv[2] ?? ".", "jeux/chut"), ici = nom => new URL(nom, import.meta.url);
const { ressources } = await import(pathToFileURL(jeu + "/ressources.mjs"));
const lot = ressources instanceof Map ? ressources : ressources(); const lire = nom => lot.get?.(nom) ?? readFileSync(jeu + "/chut/" + nom);
const tmp = mkdtempSync(tmpdir() + "/chut-"); writeFileSync(tmp + "/chut.mjs", lire("chut.mjs")); const { default: chut } = await import(pathToFileURL(tmp + "/chut.mjs")); rmSync(tmp, { recursive: true });
let rate = 0;
for (const nom of ["partie-2-2", "partie-5-2"]) {
  const M = await chut({ wasmBinary: lire("chut.wasm") }), S = p => M.UTF8ToString(p);
  for (const [i, f] of ["monde.bin", "rodeur.bin", "tenus.bin", "lieu.json", "recit.json"].entries()) { const b = await deplier(new Response(lire("maison/" + f))), p = M._ch_place(i, b.length); M.HEAPU8.set(b, p); }
  const faute = S(M._ch_ouvrir()); if (faute) throw Error(faute);
  const vide = M._malloc(1), e = M._malloc(20); M.HEAPU8[vide] = 0; M._ch_commencer(+nom.split("-")[1], .5, vide);
  const u = gunzipSync(readFileSync(ici(nom + ".bin.gz"))), N = new DataView(u.buffer, u.byteOffset, u.length), total = u.length / 20, etapes = [], attendu = JSON.parse(readFileSync(ici(nom + ".json"))).map(x => x[1]); let fini = -1;
  for (let i = 0; i < total; i++) {
    const k = i * 20; M.HEAPF32.set([N.getFloat32(k, true), N.getFloat32(k + 4, true), N.getFloat32(k + 8, true), N.getFloat32(k + 12, true), 1], e >> 2); M._ch_avancer(e, N.getInt32(k + 16, true), Math.fround(1 / 60));
    if (fini < 0 && M.HEAPF32[(M._ch_vue() >> 2) + 10]) fini = i;
    if (i % 6 === 0) { const d = JSON.parse(S(M._ch_dire())); if (d.etape !== etapes.at(-1)) etapes.push(d.etape); }
  }
  const bon = fini > 0 && attendu.every(x => etapes.includes(x)); if (!bon) rate++;
  console.log(`${nom} : ${bon ? "finie" : "PAS FINIE"} à ${(fini / 3600).toFixed(1)} min, étapes ${etapes.join(" > ")}`);
}
process.exit(rate ? 1 : 0);
