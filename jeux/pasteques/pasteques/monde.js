// Ouvre le paquet, prépare le moteur, puis traduit chaque instant du calcul en ce qui se dessine.
import creer from "./pasteques.mjs"; import { surRoute, DEPART, MARCHE, routeP, OBSTACLES, ETALS } from "./trajet.js";
export const SORTES = ["camion", "pasteque", "baril", "caisse", "jarre", "table", "tabouret", "lanterne", "etagere", "arbre", "rocher"], CORPS = 12;
export async function ouvrir(avance) {
  let recu = 0; const r = await fetch("./pasteques.paquet"); if (!r.ok) throw Error("pasteques.paquet " + r.status);
  const compte = new TransformStream({ transform(x, c) { recu += x.length; avance(recu); c.enqueue(x); } }), [o, m] = await Promise.all([new Response(r.body.pipeThrough(compte).pipeThrough(new DecompressionStream("gzip"))).arrayBuffer(), creer()]);
  const n = new DataView(o).getUint32(0, true), f = {}; let i = 4 + n; for (const [nom, t] of JSON.parse(new TextDecoder().decode(new Uint8Array(o, 4, n)))) f[nom] = o.slice(i, i += t);
  const plan = JSON.parse(new TextDecoder().decode(f.plan)), lieu = {}; for (const k of ["grilles", "pres", "loin", "pousse", "places", "murs"]) lieu[k] = new Float32Array(f["lieu." + k]); lieu.faces = new Uint32Array(f["lieu.faces"]);
  const fiches = Object.fromEntries(SORTES.map(s => [s, { vue: plan.vues[s], octets: new Uint8Array(f[s + ".vue"]) }])), sac = new Uint8Array(f.images), images = {}; for (const [k, x] of Object.entries(plan.images)) images[k] = { cote: x.cote, octets: sac.subarray(x.debut, x.debut + x.octets) };
  return { m, lieu, fiches, images, monde: preparer(m, lieu, plan) };
}
// Une roue garde sa place dans le camion ; on la ramène à son axe avant de la faire tourner.
const tourne = ([x, y, z, w], v) => { const a = y * v[2] - z * v[1] + w * v[0], b = z * v[0] - x * v[2] + w * v[1], c = x * v[1] - y * v[0] + w * v[2]; return [v[0] + 2 * (y * c - z * b), v[1] + 2 * (z * a - x * c), v[2] + 2 * (x * b - y * a)]; };
export function preparer(m, lieu, plan) {
  const reels = a => { const p = m._malloc(a.length * 4); m.HEAPF32.set(a, p >> 2); return p; }, { vues, solides } = plan, H = lieu.pres;
  const hauteur = (x, z) => { const a = Math.max(0, Math.min(511.99, x + 256)), b = Math.max(0, Math.min(511.99, z + 256)), i = a | 0, j = b | 0, u = a - i, v = b - j, k = j * 513 + i; return v >= u ? H[k] + v * (H[k + 513] - H[k]) + u * (H[k + 514] - H[k + 513]) : H[k] + u * (H[k + 1] - H[k]) + v * (H[k + 514] - H[k + 1]); };
  m._m_debut(); { const t = new Float32Array(512 * 512); for (let j = 0; j < 512; j++) t.set(H.subarray(j * 513, j * 513 + 512), j * 512); const p = reels(t); m._m_terrain(p); m._free(p); }
  { const n = lieu.murs.length / 10, s = new Float32Array(n * 3); for (let i = 0; i < n; i++) s.set(lieu.murs.subarray(i * 10, i * 10 + 3), i * 3); const p = reels(s), q = m._malloc(lieu.faces.length * 4); m.HEAPU32.set(lieu.faces, q >> 2); m._m_murs(p, n, q, lieu.faces.length); m._free(p); m._free(q); }
  SORTES.forEach(s => { const x = solides[s] ?? { points: [[0, 0, 0], [1, 0, 0], [0, 1, 0], [0, 0, 1]], masse: 1 }, p = reels(x.points.flat()); m._m_forme(p, x.points.length, x.masse); m._free(p); }); solides.quartiers.forEach((q, k) => { const p = reels(q.flat()); m._m_quartier(k, p, q.length); m._free(p); });
  const P = [...lieu.places]; for (let i = 0; i < P.length; i += 9) if (Math.max(Math.abs(P[i]), Math.abs(P[i + 2])) < 250) P[i + 8] ? m._m_fixe(SORTES.indexOf("rocher"), ...P.slice(i, i + 8)) : m._m_tronc(P[i], P[i + 1] - .3, P[i + 2], .24 * P[i + 3], 4);
  // Les rochers de la route sont plantés comme les autres ; le reste attend le camion.
  const libres = [], plantes = []; for (const [nom, x, u, a, ech = 1, y = 0] of OBSTACLES) { const [X, Z] = surRoute(x, u), h = hauteur(X, Z); if (nom === "rocher") { const q = [X, h - .1 * ech, Z, ech, 0, Math.sin(a / 2), 0, Math.cos(a / 2)]; m._m_fixe(SORTES.indexOf(nom), ...q); plantes.push(...q, 1); } else libres.push([SORTES.indexOf(nom), X, h + y, Z, a]); }
  lieu.places = new Float32Array([...P, ...plantes]);
  // Les pastèques déjà au marché : elles se dessinent, mais rien ne les touche.
  const exposees = []; ETALS.forEach(([x, u, tour], k) => { const [X, Z] = surRoute(x, u), a = Math.atan(routeP(x)) + tour, c = Math.cos(a), s = Math.sin(a), y = hauteur(X, Z) + .9; for (let i = 0; i < 18; i++) { if ((i * 7 + k * 5) % 9 > 4) continue; const p = -1.17 + (i / 3 | 0) * .36 + (i > 5 ? .22 : 0) + (i > 11 ? .22 : 0), r = -.5 + i % 3 * .4, t = i * 2.4 + k; exposees.push([X + c * p - s * r, y, Z + s * p + c * r, Math.sin(t / 2), Math.cos(t / 2)]); } });
  let etat, im = { rangs: SORTES.map((_, i) => i), poses: new Float32Array(4096), corps: new Float32Array(0), tirages: new Uint32Array(0) }; for (const k of ["volutes", "braises", "filets", "foyers", "lampes", "eclats", "gerbes", "departs", "balles"]) im[k] = new Float32Array(0);
  const lire = () => { const p = m._m_etat() >> 2; etat = m.HEAPF32.slice(p, p + m._m_nombre()); };
  return {
    hauteur, im, get etat() { return etat; },
    partie(charge) { const [x, z] = surRoute(DEPART, 0); m._m_partie(x, hauteur(x, z), z, -Math.atan(routeP(DEPART)), charge, 1); for (const l of libres) m._m_poser(...l); m._m_avancer(.1, 0, 1, 0, 1); lire(); },
    avancer(dt, c) { m._m_avancer(dt, c.gaz, c.frein, c.volant, c.main); lire(); const p = m._m_evenements() >> 2; return m.HEAPF32.slice(p, p + m._m_evenementsNombre()); },
    bord() { const p = m._m_bord() >> 2, t = m.HEAPF32; return { v: t[p], regime: t[p + 1], rapport: t[p + 2], droit: t[p + 3], volant: t[p + 4], sol: t[p + 5] }; },
    bilan() { let a = 0, e = 0; for (let i = 0; i < etat.length; i += CORPS) if (etat[i] === 2 && etat[i + 3]) { e++; a += etat[i + 11]; } return { bord: a, entieres: e }; },
    // Un groupe de triangles par corps : sa place va dans `poses`, au rang que portent ses sommets.
    image(oeil) {
      const n = etat.length / CORPS, t = Math.max(4096, Math.ceil((n + exposees.length) * 8 / 4096) * 4096); if (im.poses.length < t) im.poses = new Float32Array(t); const corps = [], tirages = [];
      for (let i = 0; i < n; i++) { const e = i * CORPS, [genre, s, g, la, x, y, z] = etat.subarray(e, e + 7); if (!la || genre === 4 && Math.hypot(x - oeil[0], z - oeil[2]) > 70) continue; const q = etat.subarray(e + 7, e + 11); const o = !s && g ? tourne(q, vues.camion.centres[g]) : [0, 0, 0]; im.poses.set([...q, x - o[0], y - o[1], z - o[2], 0], i * 8); const k = vues[SORTES[s]].groupes[g]; if (!k) continue; corps.push(s, i - g, -1, 1, tirages.length / 2, 1, x, y, z, s ? .9 : 7, 0, i); tirages.push(k[0], k[1]); }
      if (oeil[0] > MARCHE - 90) exposees.forEach(([x, y, z, s, c], j) => { const i = n + j, k = vues.pasteque.groupes[0]; im.poses.set([0, s, 0, c, x, y, z, 0], i * 8); corps.push(1, i, -1, 1, tirages.length / 2, 1, x, y, z, .9, 0, i); tirages.push(k[0], k[1]); });
      im.corps = new Float32Array(corps); im.tirages = new Uint32Array(tirages); return im;
    },
  };
}
