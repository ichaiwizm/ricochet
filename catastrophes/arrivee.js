/* Les deux gros fichiers du jeu, demandés d'avance par la page et suivis octet par octet : le moteur physique et les météores.
   apporter(nom) rend leurs octets, une seule demande par nom. avance() dit la part reçue de tout ce que la page attend, de 0 à 1. */
import { deplier } from './pli.js';
export const GROS = ['vendor/rapier.bin', 'formes/meteores.bin'];
const PART = 0.65, demandes = new Map(), recus = new Map();   // part des deux gros fichiers dans ce que la page attend
export function apporter(nom) {
  if (!demandes.has(nom)) demandes.set(nom, (async () => {
    const r = await fetch(new URL(nom, import.meta.url)); if (!r.ok) throw Error(`${nom} ${r.status}`);
    const e = [0, Number(r.headers.get('content-length')) || 1]; recus.set(nom, e);
    const b = await deplier(r, { avancer: (part, n) => { e[0] = Math.min(n, e[1]); } }); e[0] = e[1]; return b;
  })());
  return demandes.get(nom);
}
export function avance() {
  let a = 0, b = 0; for (const [x, y] of recus.values()) { a += x; b += y; }
  const gros = recus.size < GROS.length ? 0 : a / b, liens = document.querySelectorAll('link[rel=modulepreload]').length;
  const faits = liens ? Math.min(1, performance.getEntriesByType('resource').filter(e => e.responseEnd && /\.m?js$/.test(e.name)).length / liens) : gros;
  return PART * gros + (1 - PART) * faits;
}
/** Un tableau nommé par forme, dans l'ordre de l'en-tête : p en entiers sur 16 bits, i, t, l. Écrit par jeux/pli/catastrophes.mjs. */
export async function formes(nom) {
  const o = await apporter(nom), n = new DataView(o.buffer, o.byteOffset).getUint32(0, true), tete = JSON.parse(new TextDecoder().decode(o.subarray(4, 4 + n))), T = { p: Int16Array, i: Uint16Array, t: Int8Array, l: Uint8Array };
  let k = 4 + n; const f = {};
  for (const [id, { tailles, ...reste }] of Object.entries(tete)) { f[id] = reste; for (const c in tailles) { const z = tailles[c] * T[c].BYTES_PER_ELEMENT; f[id][c] = new T[c](o.slice(k, k + z).buffer); k += z; } }
  return f;
}
