// L'établi vit ici, loin de l'image : la simulation et le son d'origine, compilés en WebAssembly.
import etabli from "./etabli.mjs";
let m, c, file = null, occupe = false, voie = null, dus = 0, avance = 0;
const TAUX = 48000, lire = (p, n) => m.HEAPF32.slice(p / 4, p / 4 + n);
async function deplier(nom) {
  const r = await fetch(nom); if (!r.ok) throw Error(nom + " : " + r.status);
  return new Uint8Array(await new Response(r.body.pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
}
function texte(s) { const o = new TextEncoder().encode(s + "\0"), p = m._malloc(o.length); m.HEAPU8.set(o, p); return p; }
async function ouvrir() {
  const [module, table, lot] = await Promise.all([etabli(), fetch("etabli/simulation.json").then(r => r.json()), deplier("etabli/simulation.bin")]);
  m = module; m.FS.mkdir("/e"); const vus = new Set(); let i = 0;
  for (const [nom, n] of table) {
    const d = nom.split("/"); if (d.length > 1 && !vus.has(d[0])) { vus.add(d[0]); m.FS.mkdir("/e/" + d[0]); }
    m.FS.writeFile("/e/" + nom, lot.subarray(i, i + n)); i += n;
  }
  c = m._malloc(60); const d = texte("/e"); m._ouvrir(d); m._ecouter(d);
  postMessage({ pret: true, ...etat() });
}
function etat() {
  const transfert = [], r = { poses: lire(m._lirePoses(), m._nombrePoses() * 10), faits: lire(m._lireFaits(), m._nombreFaits() * 13), etat: lire(m._lireEtat(), 15), verbe: m.UTF8ToString(m._lireVerbe()), formes: [], reliefs: [] };
  let p = m._formesNeuves() / 4; for (let n = m.HEAPU32[p++]; n--;) {
    const [id, version, s, as, k, ak, lots] = m.HEAPU32.subarray(p, p + 7); p += 7;
    const f = { id, version, sommets: m.HEAPF32.slice(as / 4, as / 4 + s * 12), indices: m.HEAPU32.slice(ak / 4, ak / 4 + k), lots: [] };
    for (let j = 0; j < lots; ++j, p += 3) f.lots.push([m.HEAPU32[p], m.HEAPU32[p + 1], m.UTF8ToString(m.HEAPU32[p + 2])]);
    r.formes.push(f); transfert.push(f.sommets.buffer, f.indices.buffer);
  }
  for (let j = 0; j < m._nombreReliefs(); ++j) {
    const l = lire(m._lireRelief(j), 18), cle = l[0] + "/" + j; if (vues.get(cle) === l[1]) continue; vues.set(cle, l[1]);
    const n = l[2] * l[3], a = m._ecraseRelief(j), f = { rang: j, l, creux: lire(m._creuxRelief(j), n), ecrase: m.HEAPU8.slice(a, a + n) };
    r.reliefs.push(f); transfert.push(f.creux.buffer, f.ecrase.buffer);
  }
  r.transfert = transfert; return r;
}
const vues = new Map();
function jouer(k) {
  m.HEAPF32.set(k.c, c / 4); m._avancer(k.dt, c, k.b);
  if (voie) {
    // Le haut-parleur réclame ce qu'il joue : on garde un douzième de seconde d'avance, jamais davantage.
    dus = Math.min(dus + k.dt * TAUX, 9600); const voulu = Math.max(0, Math.min(Math.round(dus), 9600)); dus -= voulu;
    const n = Math.max(0, voulu + Math.round((4000 - avance) * .1));
    if (n > 0) { m._fondre(n); const g = lire(m._voieGauche(), n), d = lire(m._voieDroite(), n); avance += n; voie.postMessage([g, d], [g.buffer, d.buffer]); }
  }
  const r = etat(), t = r.transfert; delete r.transfert; postMessage(r, t);
}
onmessage = e => {
  const k = e.data;
  if (k.voie) { voie = k.voie; avance = 0; voie.onmessage = x => { avance = x.data; }; return; }
  if (k.recommencer) { m._recommencer(); vues.clear(); postMessage({ neuf: true }); return; }
  jouer(k);
};
ouvrir().catch(x => postMessage({ erreur: String(x?.message || x) }));
