#!/usr/bin/env node
// Creuse la route de trajet.js dans la vallée nue, et pose le marché au bout.
// Usage, après avoir changé trajet.js : node fabrique/tracer.mjs
import { readFileSync, realpathSync, writeFileSync } from "node:fs"; import { gunzipSync, gzipSync } from "node:zlib"; import { fileURLToPath } from "node:url";
import { relief, surRoute, MARCHE } from "../pasteques/trajet.js"; import { decorer } from "./marche.mjs";

export function tracer(nue) {
  const pres = nue.pres.slice(), pousse = nue.pousse.slice(), [fx, fz] = surRoute(MARCHE, 0), places = nue.places.filter((_, i) => { const k = i - i % 9; return Math.hypot(nue.places[k] - fx, nue.places[k + 2] - fz) > 20; }), murs = nue.murs.slice();
  for (let j = 0; j <= 512; j++) for (let i = 0; i <= 512; i++) pres[j * 513 + i] += relief(i - 256, j - 256, false);
  for (let i = 0; i < places.length; i += 9) places[i + 1] += relief(places[i], places[i + 2], true);
  // Les sommets d'un mur montent ensemble : la côte est douce, un mur n'en sent pas la pente.
  for (let i = 0; i < murs.length; i += 10) murs[i + 1] += relief(murs[i], murs[i + 2], true);
  const hauteur = (x, z) => { const a = x + 256, b = z + 256, i = Math.floor(a), j = Math.floor(b), u = a - i, v = b - j, h = (i, j) => pres[j * 513 + i]; return h(i, j) * (1 - u) * (1 - v) + h(i + 1, j) * u * (1 - v) + h(i, j + 1) * (1 - u) * v + h(i + 1, j + 1) * u * v; };
  const d = decorer(hauteur), base = murs.length / 10, M = new Float32Array(murs.length + d.sommets.length), F = new Uint32Array(nue.faces.length + d.faces.length);
  M.set(murs); M.set(d.sommets, murs.length); F.set(nue.faces); F.set(d.faces.map(x => x + base), nue.faces.length);
  // Rien ne pousse sous le marché, et aucun rocher ne traîne entre les étals.
  const [mx, mz] = surRoute(MARCHE, 9); for (let j = 0; j <= 512; j++) for (let i = 0; i <= 512; i++) if (Math.hypot(i - 256 - mx, j - 256 - mz) < 7) pousse[j * 513 + i] = -1;
  return { ...(nue.grilles ? { grilles: nue.grilles } : {}), pres, ...(nue.loin ? { loin: nue.loin } : {}), pousse, places, murs: M, faces: F };
}

// Un paquet : la liste des fichiers et de leurs tailles, puis les fichiers à la suite, le tout comprimé.
export const emballer = f => { const liste = Buffer.from(JSON.stringify(f.map(([k, b]) => [k, b.length]))), tete = Buffer.alloc(4); tete.writeUInt32LE(liste.length); return gzipSync(Buffer.concat([tete, liste, ...f.map(x => x[1])]), { level: 9 }); };
const deballer = u => { const o = gunzipSync(readFileSync(u)), n = o.readUInt32LE(0), m = new Map; let i = 4 + n; for (const [k, t] of JSON.parse(o.subarray(4, 4 + n))) m.set(k, o.subarray(i, i += t)); return m; };

if (process.argv[1] && realpathSync(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const ici = new URL("../pasteques/pasteques.paquet", import.meta.url), sacs = deballer(ici), nue = {};
  for (const [k, b] of deballer(new URL("../pasteques/vallee.paquet", import.meta.url))) nue[k] = new (k === "faces" ? Uint32Array : Float32Array)(b.buffer.slice(b.byteOffset, b.byteOffset + b.length));
  for (const [k, a] of Object.entries(tracer(nue))) sacs.set("lieu." + k, Buffer.from(a.buffer, a.byteOffset, a.byteLength));
  writeFileSync(ici, emballer([...sacs])); console.log("La route est retracée. Recharge la page.");
}
