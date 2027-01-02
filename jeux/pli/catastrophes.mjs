#!/usr/bin/env node
// Alléger les deux gros fichiers de Catastrophes sans rien perdre.
//   node jeux/pli/catastrophes.mjs <rapier.mjs d'origine> <meteores.json> <dossier de sortie>
// Le moteur physique portait son binaire en texte, un tiers plus lourd. Il part à côté, et rapier.mjs le reçoit par init(octets).
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { plier } from './plier.mjs';
import { deplier } from './pli.js';
const [moteur, meteores, vers] = process.argv.slice(2); mkdirSync(vers, { recursive: true });
const ecrire = async (nom, brut) => { const r = plier(brut); if (Buffer.compare(brut, await deplier(new Response(r)))) throw Error('La relecture diffère.'); writeFileSync(join(vers, nom), r); console.log(nom, brut.length, '→', r.length); };
const source = readFileSync(moteur, 'utf8'), motif = /function FC\(\)\{return DC\(this,void 0,void 0,\(function\*\(\)\{yield EI\(\{module_or_path:oC\.toByteArray\("([A-Za-z0-9+/=]+)"\)\.buffer\}\)\}\)\)\}/, m = source.match(motif);
if (!m) throw Error('Ce rapier.mjs n’a pas la forme attendue.');
const binaire = Buffer.from(m[1], 'base64'); if (!WebAssembly.validate(binaire)) throw Error('Binaire illisible.');
await ecrire('rapier.bin', binaire);
writeFileSync(join(vers, 'rapier.mjs'), '/* Rapier, licence Apache 2.0. Modifié pour Ricochet : le binaire est dans rapier.bin et se donne à init(octets). */\n' + source.replace(motif, () => 'function FC(A){return DC(this,void 0,void 0,(function*(){yield EI({module_or_path:A})}))}'));
const d = JSON.parse(readFileSync(meteores)), T = { p: Int16Array, i: Uint16Array, t: Int8Array, l: Uint8Array }, tete = {}, suite = [];
for (const [id, f] of Object.entries(d)) { const { p, i, t, l, ...reste } = f, tailles = {}; for (const c in T) { const a = T[c].from(f[c]); if (a.some((v, k) => v !== f[c][k])) throw Error(`${id}.${c} ne tient pas.`); tailles[c] = a.length; suite.push(Buffer.from(a.buffer)); } tete[id] = { ...reste, tailles }; }
const e = Buffer.from(JSON.stringify(tete)), n = Buffer.alloc(4); n.writeUInt32LE(e.length); await ecrire('meteores.bin', Buffer.concat([n, e, ...suite]));
