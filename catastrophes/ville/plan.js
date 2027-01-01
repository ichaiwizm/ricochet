/* Le plan de la ville : la rive, la pente, les rues, puis les parcelles. Fonctions pures, aucun dessin.

   plan(graine) → { immeubles: [{genre, nom?, quartier, options, p, cap, emprise:[large, profond]}], toit, places, voies,
                    hauteur(x,z), rue(x,z), pave(x,z), terre(x,z), feuille(x,z), chaussee(x,z), ilot }
   rue < 0 : sur la chaussée. pave < 0 : chaussée, trottoir ou place. terre > 0 : hors de l'eau. En mètres.

   Forces du lieu : la rade au nord (−z), la colline à l'est, un bassin creusé à l'ouest avec son môle.
   Fondation : le bassin et la vieille ville, serrée autour de sa place. Changement : la grande rue et le boulevard, percés
   du quai vers le sud, ont amené les tours entre la place et la colline ; la gare est venue après, en lisière. */
import { ETAGE, hasard } from '../socle/commun.js';

export const NIVEAU_MER = -1.4, FEUILLE = 0.5, TROTTOIR = 1.5;
const { hypot, min, max, sin, cos, PI } = Math;
const borne = (x, a = 0, b = 1) => min(b, max(a, x));
const doux = (a, b, x) => { const t = borne((x - a) / (b - a)); return t * t * (3 - 2 * t); };

/* ---------- La rive et le relief ---------- */
export const RIVE = [[-120, -30], [-62, -27.5], [-44.5, -29], [-44.5, -44], [-43, -60], [-32.5, -59.5], [-33, -44], [-33.5, -28], [-12.5, -28.5], [-9, -33.5],
  [2, -36.5], [3.5, -46], [21.5, -48.5], [24, -42.5], [36, -43.5], [50, -49], [66, -53], [120, -58], [120, 120], [-120, 120]];
/** Distance à la rive, positive sur la terre. */
function terre(x, z) {
  let d = 1e9, dedans = false;
  for (let i = 0, j = RIVE.length - 1; i < RIVE.length; j = i++) {
    const [ax, az] = RIVE[j], [bx, bz] = RIVE[i], ux = bx - ax, uz = bz - az, t = borne(((x - ax) * ux + (z - az) * uz) / (ux * ux + uz * uz));
    d = min(d, hypot(x - ax - ux * t, z - az - uz * t));
    if (az > z !== bz > z && x < ax + (z - az) / (bz - az) * ux) dedans = !dedans;
  }
  return dedans ? d : -d;
}
function relief(x, z) {
  const bosse = (cx, cz, rx, rz, h) => h * Math.exp(-(((x - cx) / rx) ** 2) - ((z - cz) / rz) ** 2), bord = doux(7, 26, terre(x, z));
  const colline = 8.8 * doux(22, 78, x) * Math.exp(-(((z - 6) / 46) ** 2)), loin = bosse(98, -8, 20, 46, 9) + bosse(-98, 18, 26, 44, 13) + bosse(-30, 98, 60, 24, 10) + bosse(64, 94, 36, 24, 10);
  return bord * (colline + loin + 1.1 * doux(12, 50, z)) + 0.06;
}

/* ---------- Les rues : un axe, une largeur ---------- */
const TRACES = {
  quai: [6, [[-96, -16], [-76, -15.5], [-58, -15], [-42, -16.6], [-26, -15.4], [-13, -17.6], [0, -26], [14, -31.5], [30, -34], [46, -38.5], [62, -43.5], [80, -47], [98, -49]]],
  grande: [6, [[14, 74], [12.6, 60], [11.2, 48], [10.3, 36], [8.6, 26], [5.6, 14], [1.6, 3], [-3, -8], [-5.6, -15], [-6.6, -21.4]]],
  vieille: [5, [[7.4, 20.5], [-3, 19], [-15, 16.8], [-27, 11], [-37.5, 2.6], [-43.6, -6.5], [-45.5, -15.8]]],
  ruelle: [3, [[-27.5, 10.6], [-26.5, 3], [-26.6, -4], [-28, -10], [-28.5, -15.5]]],
  gare: [5, [[-27, 11], [-30, 22], [-26, 34], [-14, 42.5], [0, 46.5], [11.2, 48]]],
  boulevard: [6, [[8.6, 26], [19, 26], [29, 21.5], [35, 10], [36, -5], [32.5, -19], [29.5, -33.9]]],
  traverse: [4.5, [[-2.4, -6.6], [7, -10.5], [18, -14], [33.8, -14.2]]],
  colline: [5, [[29, 21.5], [39, 27.5], [50, 24], [54.5, 13], [51, 0], [49, -13], [52, -26], [58, -35], [61, -43.2]]],
  haut: [4, [[51.3, 1], [61, -4], [71, 2], [73.5, 14], [64, 24], [50, 24]]],
};
function courbe(points) { // Catmull-Rom, un point par mètre environ
  const s = [], n = points.length, a = i => points[borne(i, 0, n - 1)];
  for (let i = 0; i < n - 1; i++) {
    const [p, q, r, t] = [a(i - 1), a(i), a(i + 1), a(i + 2)], m = Math.ceil(hypot(r[0] - q[0], r[1] - q[1]));
    for (let k = 0; k < m; k++) { const u = k / m, f = j => 0.5 * (2 * q[j] + (r[j] - p[j]) * u + (2 * p[j] - 5 * q[j] + 4 * r[j] - t[j]) * u * u + (3 * q[j] - p[j] - 3 * r[j] + t[j]) * u ** 3); s.push([f(0), f(1)]); }
  }
  s.push(points[n - 1]); return s;
}
export const VOIES = Object.entries(TRACES).map(([nom, [large, pts]]) => {
  const points = courbe(pts), longs = [0]; for (let i = 1; i < points.length; i++) longs.push(longs[i - 1] + hypot(points[i][0] - points[i - 1][0], points[i][1] - points[i - 1][1]));
  return { nom, large, points, longs, longueur: longs.at(-1) };
});
const voie = nom => VOIES.find(v => v.nom === nom);
/** Point, direction et côté droit de la marche à l'abscisse s d'une rue. */
export function sur(v, s) {
  let i = 1; while (i < v.longs.length - 1 && v.longs[i] < s) i++;
  const [ax, az] = v.points[i - 1], [bx, bz] = v.points[i], l = v.longs[i] - v.longs[i - 1], t = (s - v.longs[i - 1]) / l, tx = (bx - ax) / l, tz = (bz - az) / l;
  return { x: ax + (bx - ax) * t, z: az + (bz - az) * t, tx, tz, dx: -tz, dz: tx };
}
function presDe(v, x, z) { let b = 0, d = 1e9; v.points.forEach((p, i) => { const e = hypot(p[0] - x, p[1] - z); if (e < d) { d = e; b = i; } }); return { s: v.longs[b], d }; }

/* Les vides : pavés au niveau du trottoir. Aucun immeuble dessus. */
const PAVES = [{ nom: 'place', x: -13.6, z: 5.4, rx: 8.6, rz: 7.2, cap: 0.3 }, { nom: 'parvis', x: 9.5, z: 10, rx: 7, rz: 4, cap: -0.3 }, { nom: 'gare', x: -37.5, z: 27, rx: 4.2, rz: 8, cap: 0.1 }, { nom: 'belvedere', x: 45, z: -5, rx: 4, rz: 5, cap: 0.1 }];
const ovale = (q, x, z) => { const c = cos(q.cap), s = sin(q.cap), a = ((x - q.x) * c - (z - q.z) * s) / q.rx, b = ((x - q.x) * s + (z - q.z) * c) / q.rz, k = (a ** 4 + b ** 4) ** 0.25; return (k - 1) * min(q.rx, q.rz); };
const CASE = 8, PORTEE = 13, clef = (a, b) => a * 1000 + b;
function ranger(liste, place, portee) { const m = new Map(); for (const o of liste) { const [x, z] = place(o); for (let a = Math.floor((x - portee) / CASE); a * CASE <= x + portee; a++) for (let b = Math.floor((z - portee) / CASE); b * CASE <= z + portee; b++) { const c = clef(a, b); (m.get(c) ?? m.set(c, []).get(c)).push(o); } } return m; }
const casier = (m, x, z) => m.get(clef(Math.floor(x / CASE), Math.floor(z / CASE))) ?? [];
const TRONCONS = ranger(VOIES.flatMap(v => v.points.slice(1).map((b, i) => [...v.points[i], b[0] - v.points[i][0], b[1] - v.points[i][1], v.large / 2])), o => o, PORTEE + 1);
/** Distance au bord de la chaussée, négative dessus, plafonnée au loin. */
function rue(x, z) {
  let d = PORTEE - 3;
  for (const [ax, az, ux, uz, demi] of casier(TRONCONS, x, z)) { const gx = x - ax, gz = z - az, t = borne((gx * ux + gz * uz) / (ux * ux + uz * uz)); d = min(d, hypot(gx - ux * t, gz - uz * t) - demi); }
  return d;
}
const pave = (x, z, r = rue(x, z)) => PAVES.reduce((d, q) => min(d, ovale(q, x, z)), r - TROTTOIR);

/* Profil en long : chaque point de rue porte sa hauteur, et le sol alentour suit les plus proches. */
const JALONS = VOIES.flatMap(v => v.points.filter((_, i) => i % 2 === 0).map(p => [...p, relief(...p)]));
const CASIERS = ranger(JALONS, j => j, 16);
function chaussee(x, z) {
  let a = 0, b = 0;
  for (const j of casier(CASIERS, x, z)) { const d = (x - j[0]) ** 2 + (z - j[1]) ** 2; if (d > 256) continue; const w = (1 - d / 256) ** 2 / (d + 1.5) ** 2; a += w * j[2]; b += w; }
  return b ? a / b : relief(x, z);
}

/* ---------- Les parcelles ---------- */
/** Emprise prévue [large, profond] quand immeubles/index.js n'en dit rien. */
const EMPRISE = { 'tour/rouge': [9, 9], 'tour/gradins': [10.2, 9.6], 'tour/ronde': [8, 8], 'tour/horloge': [7.2, 7.2], 'public/gare': [17, 11.4], 'public/chateau-eau': [7, 7], 'public/phare': [7.8, 7.8], 'public/roue': [15, 6.4], 'public/panneau': [11, 3],
  'port/hangar': [12.4, 10], 'port/grue': [17, 6.2], 'port/conteneurs': [10, 5.4], 'port/reservoirs': [13.6, 8] };
const coins = (e, m = 0) => { const c = cos(e.cap), s = sin(e.cap), a = e.large / 2 + m, b = e.profond / 2 + m; return [[-a, -b], [a, -b], [a, b], [-a, b]].map(([x, z]) => [e.x + x * c + z * s, e.z - x * s + z * c]); };
/** Deux emprises tournées se touchent-elles, à `marge` près ? */
export function seTouchent(e, f, marge = 0) {
  if (hypot(e.x - f.x, e.z - f.z) > (hypot(e.large, e.profond) + hypot(f.large, f.profond)) / 2 + marge * 1.5) return false;
  const A = coins(e, marge / 2), B = coins(f, marge / 2);
  for (const c of [e.cap, e.cap + PI / 2, f.cap, f.cap + PI / 2]) {
    const ux = cos(c), uz = -sin(c), a = A.map(p => p[0] * ux + p[1] * uz), b = B.map(p => p[0] * ux + p[1] * uz);
    if (max(...a) <= min(...b) || max(...b) <= min(...a)) return false;
  }
  return true;
}
const bords = e => { const c = coins(e); return c.flatMap((p, i) => [0, 1, 2, 3].map(k => { const q = c[(i + 1) % 4]; return [p[0] + (q[0] - p[0]) * k / 4, p[1] + (q[1] - p[1]) * k / 4]; })); };
const TOIT = { x: 0, z: 34, cap: 0, large: 9.6, profond: 7.6, seuil: 2 };
/* Le coin de la grande rue et du boulevard reste nu : bâti, il cacherait du toit le pied des tours et la chaussée. */
const NU = { x: 20.56, z: 16.53, cap: 0.1, large: 11, profond: 3 };

/* Posés à la main : chacun a sa raison. cap = vers où regarde la façade. */
const UNIQUES = [
  ['tour', 'rouge', 'tour', 'centre', 12.4, 1.2, -0.12],         // à la charnière de la grande rue et du parvis
  ['tour', 'gradins', 'gradins', 'centre', 26.2, -5, 1.5],       // regarde le boulevard
  ['tour', 'ronde', 'ronde', 'centre', 19.4, -23.2, 0.16],          // cachée derrière la rouge, paraît quand elle tombe
  ['tour', 'horloge', 'horloge', 'vieille-ville', -18.6, -6.2, 0.24], // ferme la place
  ['rue', 'mairie', 'mairie', 'vieille-ville', -38.5, 14, 2.2, { variante: 'mairie', large: 6.6, profond: 6, etages: 4 }],
  ['public', 'gare', 'gare', 'gare', -48, 27.6, PI / 2 + 0.1],
  ['public', 'phare', 'phare', 'port', -38, -54.6, 0.1],
  ['public', 'roue', 'roue', 'port', 12.4, -41.6, 0.14],         // son éperon avance dans la rade, entre le pont et la tour rouge
  ['public', 'chateau-eau', 'chateau-eau', 'colline', 63, 10.4, -0.9],
  ['public', 'panneau', 'panneau', 'centre', -2.6, -31.9, 0.36],  // au bord du quai, entre l'horloge et la roue, tourné vers le toit
  ['port', 'hangar', null, 'port', -57.5, -4.7, PI + 0.04], ['port', 'hangar', null, 'port', -71.5, -5.4, PI - 0.05],
  ['port', 'reservoirs', null, 'port', -60, 8, 0.25], ['port', 'grue', null, 'port', -38.6, -40, PI / 2 + 0.03], ['port', 'grue', null, 'port', -22, -24.2, PI + 0.05],
  ['port', 'conteneurs', null, 'port', -52, -23.6, 0.07], ['port', 'conteneurs', null, 'port', -64, -23, -0.05], ['port', 'conteneurs', null, 'port', -38.4, -24.6, 0.05],
];
/* Rangées : rue, côté (1 = à droite en marchant), de, à (points repères), genre, quartier, largeurs, profondeur, étages, recul, jeu entre voisins. */
const RANGEES = [
  ['grande', 1, [9.2, 31], [10.6, 46], 'rue', 'centre', [5.5, 6.5], 6, [4, 5], 0.65, 0.4],
  ['boulevard', -1, [14, 26], [27, 23], 'rue', 'centre', [5, 6], 6, [3, 4], 0.65, 0.5],
  ['boulevard', 1, [12, 26], [34, 12], 'rue', 'centre', [5, 6], 5.5, [3, 4], 0.65, 0.5],
  ['boulevard', -1, [33, 15], [30, -30], 'maison', 'colline', [5, 6], 5, [2, 3], 0.8, 1.4],
  ['grande', -1, [7, 18], [3.5, 8], 'rue', 'vieille-ville', [5, 5.5], 5, [3, 3], 0.65, 0.3],
  ['grande', -1, [-3.5, -9], [-6.4, -18], 'rue', 'vieille-ville', [5, 5.5], 5.5, [3, 4], 0.65, 0.2],
  ['grande', 1, [-4, -10], [-7, -20], 'rue', 'centre', [5, 6], 5.5, [4, 5], 0.65, 0.3],
  ['quai', 1, [-2, -26], [26, -33.4], 'rue', 'centre', [5, 6], 5.5, [3, 5], 0.65, 0.3],
  ['quai', 1, [-27, -15.5], [-9, -20], 'rue', 'vieille-ville', [4.8, 5.6], 5, [3, 3], 0.65, 0.2],
  ['ruelle', -1, [-27, 6], [-30, -14], 'maison', 'vieille-ville', [4.6, 5], 4.6, [2, 2], 0.65, 0.3],
  ['vieille', -1, [2, 19.5], [-25, 12], 'maison', 'vieille-ville', [4.6, 5.6], 4.6, [2, 2], 0.65, 0.4],
  ['vieille', 1, [-29, 9], [-42, -14], 'rue', 'vieille-ville', [4.8, 5.8], 5, [3, 4], 0.65, 0.3],
  ['vieille', -1, [-28, 10], [-42, -12], 'rue', 'vieille-ville', [4.8, 5.8], 5, [3, 4], 0.65, 0.3],
  ['gare', 1, [-29, 17], [6, 47], 'rue', 'gare', [5, 6.4], 5.5, [3, 4], 0.7, 0.9],
  ['gare', -1, [-28, 34], [4, 47], 'maison', 'gare', [5, 6], 5, [2, 3], 0.8, 1.6],
  ['colline', 1, [33, 24], [57, -34], 'maison', 'colline', [4.8, 5.8], 5, [2, 3], 0.9, 2.3],
  ['quai', 1, [33, -35], [57, -42], 'rue', 'colline', [5, 6], 5.5, [3, 4], 0.7, 1.2],
  ['colline', -1, [34, 25], [56, -33], 'maison', 'colline', [4.8, 5.8], 5, [2, 3], 0.9, 1.8],
  ['haut', 1, [56, -1.6], [56, 24.5], 'maison', 'colline', [5, 6], 5, [2, 3], 1, 3.4],
  ['haut', -1, [57, -2], [60, 24], 'maison', 'colline', [5, 6], 5, [2, 3], 1, 3.2],
];
const METIERS = { rue: ['boulangerie', 'fleuriste', 'librairie', 'tailleur', 'hotel', 'musique', 'peintre', 'poissonnerie'], maison: ['pecheur', 'jardiniere', 'famille', 'chats', 'astronome', 'pigeons', 'bricoleur'] };
/** Le départ du joueur, juste à droite du toit. jeu/camera.js le lit ici. */
const OEIL = [5.3, 14.4, 36.5], REGARD = [4, 12, 2], CHAMP = 58;
/* Son regard vers la mer et la tour : rien de haut entre ces deux tangentes. */
function plafond(e, h) { const d = OEIL[2] - e.z, a = (e.x - OEIL[0]) / d; if (d < 6 || a < -0.48 || a > 0.44) return h; return min(h, max(4.6, OEIL[1] - d * 0.11 - max(0, 34 - d) * 0.07)); }

export function plan(graine = 1) {
  const r = hasard(`ville ${graine}`), parcelles = [], toit = { ...TOIT };
  // derrière chaque immeuble de rue, un appentis ou une corde à linge
  const cour = e => e.cour ? { ...e, profond: e.profond + e.cour, x: e.x - sin(e.cap) * e.cour / 2, z: e.z - cos(e.cap) * e.cour / 2 } : e;
  const libre = e => !seTouchent(e, toit, 1.2) && !seTouchent(cour(e), NU, 0.15) && !parcelles.some(f => seTouchent(cour(e), cour(f), 0.15)) && bords(e).every(([x, z]) => pave(x, z) > 0.12 && terre(x, z) > 0.4);
  const poser = (e, genre, nom, quartier, options) => parcelles.push({ ...e, genre, nom, quartier, options: { graine: r.entier(1, 99999), ...options } });
  for (const [genre, variante, nom, quartier, x, z, cap, o = {}] of UNIQUES) {
    const [l, p] = EMPRISE[`${genre}/${variante}`] ?? [o.large, o.profond];
    // la place exacte se trouve en s'écartant pas à pas du bord du trottoir
    let e = { x, z, cap, large: l, profond: p }; for (let k = 1; !libre(e) && k < 200; k++) { const a = k * 2.4, d = 0.28 * Math.sqrt(k); e = { ...e, x: x + cos(a) * d, z: z + sin(a) * d }; }
    poser(e, genre, nom, quartier, genre === 'rue' ? { variante: o.variante, largeur: o.large, profondeur: o.profond, etages: o.etages } : { variante, ...o });
  }
  for (const [nom, cote, de, a, genre, quartier, [l0, l1], prof, [e0, e1], recul, jeu] of RANGEES) {
    const v = voie(nom), fin = presDe(v, ...a).s; let s = presDe(v, ...de).s;
    while (s < fin && parcelles.length < 60) {
      let fait = false;
      for (const reduit of [1, 0]) {
        const large = reduit ? max(4.7, r.entre(l0, l1)) : 4.6, profond = reduit ? max(4.6, prof * r.entre(0.94, 1.06)) : 4.6, m = sur(v, s + large / 2), ecart = v.large / 2 + TROTTOIR + recul * r.entre(0.85, 1.4) + profond / 2, nx = m.dx * cote, nz = m.dz * cote;
        // la façade suit la corde de la rue devant elle, à un ou deux degrés près : l'équerre du maçon, pas un tirage libre
        const e = { x: m.x + nx * ecart, z: m.z + nz * ecart, cap: Math.atan2(-nx, -nz) + r.entre(-0.035, 0.035), large, profond, cour: genre === 'rue' ? 1.2 : 0.7 };
        if (s + large / 2 > v.longueur || !libre(e)) continue;
        // un immeuble de rue fait 8 m au moins : sous le regard du toit, une maison prend sa place
        const permis = plafond(e, 14), bas = genre === 'maison' || permis < 9, etages = bas ? r.entier(1, 2) : min(r.entier(e0, e1), Math.floor((permis - 1.9) / ETAGE) - 1);
        poser(e, bas ? 'maison' : 'rue', undefined, quartier, { largeur: +large.toFixed(2), profondeur: +profond.toFixed(2), etages }); s += large + jeu * r.entre(0.6, 1.5); fait = true; break;
      }
      if (!fait) s += 0.7;
    }
  }
  // l'école : la parcelle de rue la plus proche du pied de la colline
  const ecole = parcelles.filter(e => e.genre === 'rue' && !e.nom).sort((a, b) => hypot(a.x - 32, a.z - 27) - hypot(b.x - 32, b.z - 27))[0]; if (ecole) { ecole.nom = 'ecole'; ecole.options.variante = 'ecole'; }
  // les métiers : au plus loin de leurs semblables, pour que deux voisins ne se répètent jamais
  for (const genre of ['rue', 'maison']) {
    const noms = METIERS[genre], faits = []; for (const e of parcelles.filter(e => e.genre === genre && !e.options.variante)) {
      const note = n => min(60, ...faits.filter(f => f.options.variante === n).map(f => hypot(f.x - e.x, f.z - e.z))) - faits.filter(f => f.options.variante === n).length * 6 + r() * 4, notes = noms.map(note);
      e.options.variante = noms[notes.indexOf(max(...notes))]; faits.push(e);
    }
  }
  // seuil : la feuille la plus proche du trottoir devant la porte
  for (const e of [...parcelles, toit]) { const x = e.x + sin(e.cap) * (e.profond / 2 + 0.6), z = e.z + cos(e.cap) * (e.profond / 2 + 0.6); e.rang = e.nom === 'phare' || e.quartier === 'port' ? 0 : Math.round(chaussee(x, z) / FEUILLE); e.y = e.rang * FEUILLE; }

  const PAD = [...parcelles, toit].map(e => ({ ...e, c: cos(e.cap), s: sin(e.cap), r: hypot(e.large, e.profond) / 2 + 2.5 }));
  /** Le terrain découpé en feuilles : relief, raccordé aux rues, taillé à plat sous chaque immeuble. */
  function feuille(x, z, d = pave(x, z)) {
    const t = doux(0.5, 9, d); let h = t < 1 ? chaussee(x, z) * (1 - t) + relief(x, z) * t : relief(x, z);
    let poids = 0, somme = 0, fort = 0;
    for (const e of PAD) {
      const gx = x - e.x, gz = z - e.z; if (gx * gx + gz * gz > e.r * e.r) continue;
      const a = Math.abs(gx * e.c - gz * e.s) - e.large / 2, b = Math.abs(gx * e.s + gz * e.c) - e.profond / 2, k = hypot(max(a, 0), max(b, 0)), w = 1 - doux(1.1, 2.4, k); // plat jusqu'à un pas du mur
      if (w > 0) { const q = w / (k + 0.02) ** 2; poids += q; somme += q * (e.y + 0.2); fort = max(fort, w); }
    }
    return poids ? h * (1 - fort) + somme / poids * fort : h;
  }
  /** Ce sur quoi on pose : chaussée, trottoir, dessus de feuille ou mer. */
  function hauteur(x, z) {
    if (terre(x, z) < 0) return NIVEAU_MER;
    const d = rue(x, z), p = pave(x, z, d);
    if (p < 0) return chaussee(x, z) + (d < 0 ? CHAUSSEE : DALLE);
    return Math.floor(feuille(x, z, p) / FEUILLE) * FEUILLE;
  }
  const places = { ...lieux(hauteur), ...mobilier(r, hauteur, parcelles) };
  return {
    graine, voies: VOIES, places, rue, pave, terre, feuille, chaussee, hauteur,
    immeubles: parcelles.map(e => ({ genre: e.genre, ...(e.nom && { nom: e.nom }), quartier: e.quartier, options: e.options, p: [e.x, e.y, e.z], cap: e.cap, emprise: [e.large, e.profond] })),
    toit: { p: [0, 11, 34], taille: [9, 7], oeil: [...OEIL], regard: [...REGARD], champ: CHAMP, sol: toit.y, options: { graine, hauteur: 11 - toit.y }, emprise: [toit.large, toit.profond] },
  };
}
/** Dessus de la chaussée et du trottoir par rapport au profil de la rue. */
export const CHAUSSEE = -0.1, DALLE = 0.04;

/* ---------- Places nommées pour les scénarios, et mobilier pour ville/vie.js ---------- */
function lieux(h) {
  const l = (x, z, rayon, vue) => ({ p: [x, h(x, z), z], rayon, vue });
  return {
    place: l(-13.6, 5.4, 8, 'vide, l’horloge au nord, la tour rouge à l’est'), parvis: l(9.5, 9, 4, 'au pied de la tour rouge, sur la grande rue'),
    gare: l(-37.5, 27, 5, 'devant la gare, à l’ouest du toit'), quai: l(-10.5, -29, 2, 'au bord de l’eau, face au pont, à côté du panneau'), mole: l(-38.5, -49.5, 3, 'entre la rade et le bassin, vers le phare'),
    belvedere: l(45, -5, 4, 'toute la ville d’en haut, vers l’ouest'), carrefour: l(8.6, 26, 5, 'au pied du toit du joueur, grande rue et boulevard'),
    // ancrages des voisins
    grues: [[-38.6, -40, PI / 2 + 0.03], [-22, -24.2, PI + 0.05]], bateaux: [[-28.5, -38, 0.1], [-21, -32, 1.5], [-49, -40, 0.05], [30, -49, 1.5], [-3, -43, 0.5]], port: [-26, 9, -34],
  };
}
function trajet(etapes) { // suite de bouts de rues, tenus à droite, coins arrondis
  const bouts = etapes.map(([nom, a, b]) => {
    const v = voie(nom), s0 = presDe(v, ...a).s, s1 = presDe(v, ...b).s, sens = Math.sign(s1 - s0), P = [], marge = 5.2, e = v.large * 0.25;
    for (let s = s0 + sens * marge; (s1 - s) * sens > marge; s += sens * 1.5) { const m = sur(v, s); P.push([m.x + m.dx * e * sens, m.z + m.dz * e * sens]); }
    return P;
  });
  return bouts.flatMap((P, i) => {
    const Q = bouts[(i + 1) % bouts.length], a = P.at(-1), b = Q[0], da = [a[0] - P.at(-2)[0], a[1] - P.at(-2)[1]], db = [Q[1][0] - b[0], Q[1][1] - b[1]], l = hypot(a[0] - b[0], a[1] - b[1]) * 0.42, na = hypot(...da), nb = hypot(...db), c = [a[0] + da[0] / na * l, a[1] + da[1] / na * l], d = [b[0] - db[0] / nb * l, b[1] - db[1] / nb * l];
    return [...P, ...[1, 2, 3, 4, 5].map(k => { const t = k / 6, u = 1 - t; return [0, 1].map(j => u ** 3 * a[j] + 3 * u * u * t * c[j] + 3 * u * t * t * d[j] + t ** 3 * b[j]); })];
  });
}
function mobilier(r, h, parcelles) {
  const sud = [8.6, 26], rade = [-6.6, -21.4], est = [29.5, -33.9], pied = [29, 21.5], ouest = [-45.5, -15.8], coude = [-27, 11], nord = [7.4, 21], bas = [11.2, 48], cap = [61, -43.2];
  const occupe = (x, z, m) => parcelles.some(e => seTouchent(e, { x, z, cap: 0, large: m, profond: m }));
  const chemins = [
    { genre: 'voiture', boucle: true, points: trajet([['grande', sud, rade], ['quai', rade, est], ['boulevard', est, sud]]) },
    { genre: 'voiture', boucle: true, points: trajet([['vieille', nord, ouest], ['quai', ouest, rade], ['grande', rade, nord]]) },
    { genre: 'voiture', boucle: true, points: trajet([['grande', nord, bas], ['gare', bas, coude], ['vieille', coude, nord]]) },
    { genre: 'tram', boucle: true, points: trajet([['boulevard', pied, est], ['quai', est, cap], ['colline', cap, pied]]) },
  ];
  const lampadaires = [], arbres = [], bancs = [], feux = [], kiosques = [[-7.5, 7.5, -2.2], [-36.6, 33, 2], [22, -39.5, -2.6]], gares = [];
  for (const v of VOIES) {
    let cote = 1;
    for (let s = 5; s < v.longueur - 3; s += 13, cote = -cote) {
      const m = sur(v, s), e = v.large / 2 + 0.38, x = m.x + m.dx * e * cote, z = m.z + m.dz * e * cote; if (rue(x, z) < 0.3 || Math.abs(x) > 74 || z > 58) continue;
      lampadaires.push([x, z, Math.atan2(-m.dx * cote, -m.dz * cote)]);
      const n = sur(v, min(v.longueur, s + 6.5)), k = v.large / 2 + 0.95, a = n.x - n.dx * k * cote, b = n.z - n.dz * k * cote; if (v.nom !== 'ruelle' && rue(a, b) > 0.8 && !occupe(a, b, 1.2) && r() < 0.6) arbres.push([a, b]);
    }
    for (let i = 4; i < v.points.length - 4; i++) for (const w of VOIES) { // un feu avant chaque grand croisement
      if (w === v || v.large < 6 || w.large < 5) continue; for (const [bout, sens] of [[w.points[0], 1], [w.points.at(-1), -1]]) if (presDe(v, ...bout).s === v.longs[i] && presDe(v, ...bout).d < 2) { const m = sur(v, borne(v.longs[i] - 6.5, 0, v.longueur)), e = v.large / 2 + 0.4, x = m.x + m.dx * e, z = m.z + m.dz * e; if (rue(x, z) > 0.2 && Math.abs(x) < 70) feux.push([x, z, Math.atan2(-m.tx, -m.tz)]); void sens; }
    }
  }
  const P = PAVES[0]; for (const a of [0.5, 1.15, 2.5, 3.2, 3.8, 5.3]) arbres.push([P.x + cos(a) * 7.6, P.z + sin(a) * 6.2]); // en lisière de la place, son milieu reste nu
  for (const a of [0.85, 2.85, 4.5]) bancs.push([P.x + cos(a) * 7.2, P.z + sin(a) * 5.8, Math.atan2(-cos(a), -sin(a))]);
  for (const x of [-4, 9, 21, 33]) { let z = -30; while (terre(x, z - 1.2) > 0) z -= 0.25; bancs.push([x, z, PI]); } // face à la mer
  for (let n = 0; n < 260 && arbres.length < 120; n++) { // bosquets de la colline et des jardins, par trois ou quatre
    const x = r.entre(38, 76), z = r.entre(-34, 44); if (pave(x, z) < 1.6 || terre(x, z) < 8 || occupe(x, z, 2.4)) continue;
    for (let k = r.entier(1, 4); k-- > 0;) { const a = x + r.entre(-2.4, 2.4), b = z + r.entre(-2.4, 2.4); if (pave(a, b) > 1 && !occupe(a, b, 1.8) && !arbres.some(t => hypot(t[0] - a, t[1] - b) < 1.3)) arbres.push([a, b]); }
  }
  for (const [x, z] of [[-37, 22.5], [-37.4, 25.2], [-37.6, 28]]) gares.push([x, z, PI / 2]);
  return { chemins, lampadaires, arbres, bancs, feux, kiosques, gares };
}
