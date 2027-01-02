// Prépare le paquet du jeu : la vallée creusée par le trajet, le camion sans sa bâche, les pastèques et leurs quartiers.
// Usage : node fabriquer.mjs <lieu> <actifs> <sortie> <images...>
import { readFileSync as lire, writeFileSync } from "node:fs"; 
import { tracer, emballer } from "./tracer.mjs";
const [LIEU, ACTIFS, SORTIE, ...IMAGES] = process.argv.slice(2), json = f => JSON.parse(lire(f, "utf8"));
const f32 = n => { const b = lire(LIEU + "/" + n + ".bin"); return new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)); };
const fichiers = []; const ranger = (nom, d) => fichiers.push([nom, Buffer.isBuffer(d) ? d : typeof d === "string" ? Buffer.from(d) : Buffer.from(d.buffer, d.byteOffset, d.byteLength)]);

// MARK: la vallée
// La vallée nue part à côté, dans vallee.paquet, que la page ne charge pas : tracer.mjs y redessine la route sans refaire le reste.
const nu = [], nue = Object.fromEntries(["grilles", "pres", "loin", "pousse", "places", "murs"].map(n => [n, f32(n)])); nue.faces = new Uint32Array(f32("faces").buffer);
for (const n of ["pres", "pousse", "places", "murs", "faces"]) nu.push([n, Buffer.from(nue[n].buffer, nue[n].byteOffset, nue[n].byteLength)]); 
writeFileSync(SORTIE.replace(/[^/]*$/, "vallee.paquet"), emballer(nu));
for (const [n, a] of Object.entries(tracer(nue))) ranger("lieu." + n, a);

// MARK: les objets
const garder = { camion: p => !/^(bache|moteur|interieur-ressorts|benne-(banc|support-banc|console-banc|blocage)|commandes-(piston|bielle|culasse)|transmission-couvercle)/.test(p), pasteque: p => /^(peau|tige)/.test(p), baril: () => true };
const ROUES = ["avant-gauche", "avant-droit", "milieu-gauche", "milieu-droit", "arriere-gauche", "arriere-droit"], vues = {}, solides = {}, utiles = new Set, GROSSEUR = 1.4;
for (const nom of ["camion", "pasteque", "baril", "caisse", "jarre", "table", "tabouret", "lanterne", "etagere", "arbre", "rocher"]) {
  const fiche = json(`${ACTIFS}/${nom}/fiche.json`), vue = json(`${ACTIFS}/${nom}/vue.json`), o = lire(`${ACTIFS}/${nom}/vue.bin`), n = vue.sommets, S = 20, ind = new Uint32Array(o.buffer.slice(o.byteOffset + n * S, o.byteOffset + n * S + vue.indices * 4));
  // Les pastèques de concours : plus grosses que nature, pour se voir de loin et remplir la benne.
  if (nom === "pasteque") { vue.p = vue.p.map(v => v.map(x => x * GROSSEUR)); for (const m of fiche.morceaux) { m.centre = m.centre.map(x => x * GROSSEUR); m.coque = m.coque.map(v => v.map(x => x * GROSSEUR)); } }
  const plante = nom === "arbre" || nom === "rocher", niveau = nom === "camion" || nom === "pasteque" || nom === "table" ? 1 : 2, morceaux = [], sortie = []; let listes;
  const groupe = id => { const k = ROUES.findIndex(r => id.startsWith("roue-" + r)); return k < 0 ? 0 : k + 1; };
  if (plante) listes = vue.niveaux.map(l => [l, 0]).map(([l]) => ({ g: 0, plages: l }));
  else { const l = new Map; fiche.pieces.forEach((p, i) => { if (!(garder[nom] ?? (() => true))(p.id)) return; const g = nom === "camion" ? groupe(p.id) : 0; if (!l.has(g)) l.set(g, []); l.get(g).push(vue.niveaux[Math.min(niveau, vue.niveaux.length - 1)][i]); }); listes = [...l].sort((a, b) => a[0] - b[0]).map(([g, plages]) => ({ g, plages })); }
  // Une pastèque cassée part en huit quartiers, chacun pris dans les morceaux du vrai fruit.
  if (nom === "pasteque") { const l = Array.from({ length: 8 }, (_, g) => ({ g: g + 1, plages: [], points: [] })); fiche.morceaux.forEach((m, i) => { const c = m.centre, q = l[(c[0] > .01 * GROSSEUR ? 1 : 0) + (c[1] > .122 * GROSSEUR ? 2 : 0) + (c[2] > 0 ? 4 : 0)]; q.plages.push(vue.morceaux[i]); q.points.push(...m.coque); }); listes.push(...l); solides.quartiers = l.map(q => extremes(q.points, 20)); }
  const neuf = new Map, sommets = [], indices = []; const groupes = listes.map(({ g, plages }) => { const debut = indices.length; for (const [a, k] of plages) for (let i = a; i < a + k; i++) { const s = ind[i], cle = s * 16 + g; let r = neuf.get(cle); if (r === undefined) { r = neuf.size; neuf.set(cle, r); const v = Buffer.from(o.subarray(s * S, s * S + S)); v.writeUInt16LE(plante ? 0 : g, 6); sommets.push(v); } indices.push(r); } return [debut, indices.length - debut]; });
  const b = Buffer.concat([...sommets, Buffer.from(new Uint32Array(indices).buffer)]); ranger(nom + ".vue", b); vues[nom] = { sommets: sommets.length, indices: indices.length, p: vue.p, matieres: vue.matieres, groupes, niveaux: plante ? groupes.map(g => [g]) : undefined };
  if (nom === "camion") vues[nom].centres = groupes.map(([debut, k]) => [0, 1, 2].map(a => { let bas = 1e9, haut = -1e9; for (let i = debut; i < debut + k; i++) { const x = sommets[indices[i]].readUInt16LE(a * 2); bas = Math.min(bas, x); haut = Math.max(haut, x); } return +(vue.p[0][a] + (bas + haut) / 2 / 65535 * (vue.p[1][a] - vue.p[0][a])).toFixed(4); }));
  for (const m of vue.matieres) for (const i of m.images) utiles.add(i); if (nom !== "camion") solides[nom] = { points: extremes(fiche.morceaux.flatMap(m => m.coque), 60), masse: fiche.morceaux.reduce((a, m) => a + m.masse, 0) };
  console.log(nom, sommets.length, "sommets", indices.length / 3, "triangles", groupes.length, "groupes");
}
function extremes(pts, n) { const r = new Set; for (let i = 0; i < n; i++) { const y = 1 - 2 * (i + .5) / n, a = i * 2.39996, s = Math.sqrt(1 - y * y), d = [s * Math.cos(a), y, s * Math.sin(a)]; let m = -1e9, q; for (const p of pts) { const k = p[0] * d[0] + p[1] * d[1] + p[2] * d[2]; if (k > m) { m = k; q = p; } } r.add(q); } return [...r].map(p => p.map(x => +x.toFixed(4))); }
const images = {}, sacs = []; let ici = 0; for (const c of IMAGES) { const l = json(c + "/images.json"), o = lire(c + "/images.bin"); for (const [k, x] of Object.entries(l)) if (utiles.delete(k)) { sacs.push(o.subarray(x.debut, x.debut + x.octets)); images[k] = { cote: x.cote, debut: ici, octets: x.octets }; ici += x.octets; } }
if (utiles.size) throw Error("images absentes : " + [...utiles].join(" ")); ranger("images", Buffer.concat(sacs));
fichiers.unshift(["plan", Buffer.from(JSON.stringify({ vues, solides, images }))]);
const paquet = emballer(fichiers); writeFileSync(SORTIE, paquet); console.log((paquet.length / 1e6).toFixed(1) + " Mo");
