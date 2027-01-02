#!/usr/bin/env node
// Ranger un gros fichier de données pour le réseau, sans aucune perte.
//   node jeux/pli/plier.mjs <entrée> <sortie>
// L'entrée est brute, en gzip ou dans l'ancien format JPZLIB1. La sortie est relue et comparée octet par octet avant d'être écrite.
import { readFileSync, writeFileSync } from 'node:fs';
import { deflateSync, gunzipSync, inflateSync } from 'node:zlib';
import { deplier } from './pli.js';
const BLOC = 256 * 1024, PAS = [2, 4, 8, 12, 16, 20, 24, 32];
export function contenu(b) { return b.subarray(0, 7).toString() === 'JPZLIB1' ? inflateSync(b.subarray(16)) : b[0] === 31 && b[1] === 139 ? gunzipSync(b) : b; }
function ranger(src, pas) {
  const n = src.length, fin = n - n % pas, d = new Uint8Array(n); let k = 0;
  for (let c = 0; c < pas; c++) for (let i = c, a = 0; i < fin; i += pas) { d[k++] = src[i] - a; a = src[i]; }
  d.set(src.subarray(fin), fin); return d;
}
export function plier(brut) {
  const n = Math.ceil(brut.length / BLOC), tete = Buffer.alloc(24 + n), blocs = []; tete.write('JPPLI01'); tete.writeBigUInt64LE(BigInt(brut.length), 8); tete.writeUInt32LE(BLOC, 16); tete.writeUInt32LE(n, 20);
  for (let i = 0; i < n; i++) {
    const s = brut.subarray(i * BLOC, (i + 1) * BLOC), pese = x => deflateSync(x, { level: 1 }).length; let mieux = pese(s), garde = s, pas = 0;
    if (mieux > s.length * .01) for (const p of PAS) { const r = ranger(s, p), m = pese(r); if (m < mieux) { mieux = m; garde = r; pas = p; } }
    tete[24 + i] = pas; blocs.push(garde);
  }
  return Buffer.concat([tete, deflateSync(Buffer.concat(blocs), { level: 9 })]);
}
if (import.meta.main ?? process.argv[1]?.endsWith('plier.mjs')) {
  const [de, vers] = process.argv.slice(2), avant = readFileSync(de), brut = contenu(avant), apres = plier(brut);
  const relu = await deplier(new Response(apres)); if (Buffer.compare(brut, relu)) throw Error('La relecture diffère.');
  writeFileSync(vers, apres); console.log(`${de.split('/').slice(-3).join('/')} : ${(avant.length / 1e6).toFixed(1)} → ${(apres.length / 1e6).toFixed(1)} Mo, relu à l'identique (${(brut.length / 1e6).toFixed(0)} Mo dépliés)`);
}
