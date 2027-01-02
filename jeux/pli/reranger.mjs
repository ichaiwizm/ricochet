#!/usr/bin/env node
// Refaire le lot d'un jeu en y remplaçant ou en y ajoutant des fichiers.
//   node jeux/pli/reranger.mjs <jeu, ou .. pour Catastrophes> <nom dans le lot>=<fichier> … -<nom à retirer> …
// Le reste du lot ne change pas d'un octet. Le nouveau lot porte son empreinte dans son nom ; l'ancien reste en place.
import { readFileSync, writeFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { gunzipSync, gzipSync } from 'node:zlib';
const [jeu, ...paires] = process.argv.slice(2), base = new URL(`../${jeu}/`, import.meta.url), cle = x => createHash('sha256').update(x).digest('hex');
const plan = JSON.parse(readFileSync(new URL('ressources.json', base))), lot = readFileSync(new URL(plan.nom, base)); if (cle(lot) !== plan.sha256) throw Error('Le lot de départ est endommagé.');
const brut = gunzipSync(lot), tout = new Map(); let i = 0; for (const [nom, n] of plan.contenus) { tout.set(nom, brut.subarray(i, i += n)); }
for (const p of paires) { if (p.startsWith('-')) { if (!tout.delete(p.slice(1))) throw Error('Absent du lot : ' + p); continue; } const k = p.indexOf('='); tout.set(p.slice(0, k), readFileSync(p.slice(k + 1))); }
const contenus = [...tout].map(([nom, d]) => [nom, d.length, cle(d)]), neuf = Buffer.concat([...tout.values()]), serre = gzipSync(neuf, { level: 9 }), sha256 = cle(serre), tag = `${plan.tag.replace(/-[0-9a-f]{16}$/, '')}-${sha256.slice(0, 16)}`;
writeFileSync(new URL(tag + '.gz', base), serre);
writeFileSync(new URL('ressources.json', base), JSON.stringify({ ...plan, nom: tag + '.gz', tag, sha256, octets: serre.length, taille: neuf.length, contenus }, null, 2) + '\n');
console.log(`${jeu} : ${(lot.length / 1e6).toFixed(1)} → ${(serre.length / 1e6).toFixed(1)} Mo, ${contenus.length} fichiers, ${tag}`);
