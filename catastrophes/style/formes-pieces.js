/* La forme de chaque pièce de carton : feuille découpée à la main, chant, papiers collés, boîte, tube, éclat.
   Tout s'écrit dans un `Sac` réutilisé, sans créer de géométrie three. Les `uv` et le numéro de matière suivent style/matiere.js. */
import { ShapeUtils, Color, Vector2 } from 'three';
import { COULEURS, EPAISSEUR, hasard } from '../socle/commun.js';
import { numero } from './matiere.js';

/** Sommets et triangles en cours d'écriture. Grandit au besoin, ne rétrécit jamais.
    `faces` porte ombre ; `bords` (chants, lèvres, papiers collés) n'en porte pas, trop mince pour se voir ;
    `flancs` (le tour des papiers collés à plat, moins de quatre centimètres de haut) ne se dessine que de près. */
export class Sac {
  constructor(sommets = 4096) { this.nv = 0; this.faces = { t: new Uint16Array(sommets * 3), n: 0 }; this.bords = { t: new Uint16Array(sommets * 3), n: 0 }; this.flancs = { t: new Uint16Array(sommets * 3), n: 0 }; this.L = this.faces; this.reserver(sommets); }
  reserver(v) {
    if (!this.P || v * 3 > this.P.length) { const n = Math.max(v, (this.P?.length ?? 0) / 1.5 | 0), g = (T, k, a) => { const t = new T(n * k); if (a) t.set(a); return t; }; this.P = g(Float32Array, 3, this.P); this.N = g(Int8Array, 4, this.N); this.U = g(Float32Array, 2, this.U); this.C = g(Uint8Array, 4, this.C); this.K = g(Uint8Array, 1, this.K); }
  }
  vider() { this.nv = this.faces.n = this.bords.n = this.flancs.n = 0; this.L = this.faces; }
  sommet(x, y, z, nx, ny, nz, u, v, teinte) {
    const n = this.nv++; if (this.nv * 3 > this.P.length) this.reserver(this.nv);
    const a = n * 3, b = n * 4, c = n * 2; this.P[a] = x; this.P[a + 1] = y; this.P[a + 2] = z; this.N[b] = nx * 127; this.N[b + 1] = ny * 127; this.N[b + 2] = nz * 127;
    this.U[c] = u; this.U[c + 1] = v; this.C[b] = teinte.r; this.C[b + 1] = teinte.g; this.C[b + 2] = teinte.b; this.C[b + 3] = 255; this.K[n] = teinte.k;
    return n;
  }
  tri(a, b, c) { const l = this.L, i = l.n; if (i + 3 > l.t.length) { const t = new Uint16Array(l.t.length * 2); t.set(l.t); l.t = t; } l.t[i] = a; l.t[i + 1] = b; l.t[i + 2] = c; l.n = i + 3; }
  carre(a, b, c, d) { this.tri(a, b, c); this.tri(a, c, d); }
}

/* Une teinte : couleur linéaire sur 8 bits et numéro de matière. */
const c0 = new Color(), lineaires = new Map();
function teinte(couleur, nom, eclat = 1) {
  let l = lineaires.get(couleur); if (!l) { c0.set(couleur); lineaires.set(couleur, l = [c0.r, c0.g, c0.b]); }
  const f = x => Math.min(255, Math.round(x * eclat * 255)); return { r: f(l[0]), g: f(l[1]), b: f(l[2]), k: numero(nom) };
}

/** Ce qui habille une pièce, et que ses éclats reprennent : teintes de la face, du dos, du chant, décalage du dessin.
    `dehors` : 1 si +z de la plaque regarde la rue, -1 si c'est -z, 0 si les deux faces sont en couleur. */
export function habit(piece, dehors = 0) {
  const r = hasard(piece.id), nom = piece.matiere ?? 'carton', clair = r.entre(0.95, 1.04), couleur = piece.couleur ?? COULEURS.kraft, carton = nom === 'carton' || nom === 'ondule';
  const peint = teinte(couleur, nom, clair), nu = piece.dos ? teinte(piece.dos, nom, clair) : carton && dehors ? teinte('#ffffff', nom === 'ondule' ? 'kraft-ondule' : 'kraft', clair) : peint;
  return { face: dehors < 0 && !piece.dos ? nu : peint, dos: dehors < 0 && !piece.dos ? peint : nu, chant: teinte(couleur, carton ? 'tranche-' + nom : 'tranche-papier', clair), levre: teinte(couleur, 'dechiree', clair), pele: teinte('#ffffff', 'kraft-ondule', clair), du: r() * 8, dv: r() * 8 };
}

/** Le côté rue de chaque plaque d'un Plan : celle qui borde l'immeuble dans le sens de sa normale. */
export function dehors(plan) {
  const normale = q => { const [x, y, z, w] = q ?? [0, 0, 0, 1]; return [2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)]; }, m = new Map();
  let b = [1e9, 1e9, 1e9], h = [-1e9, -1e9, -1e9];
  for (const { p } of plan.pieces) for (let i = 0; i < 3; i++) { b[i] = Math.min(b[i], p[i]); h[i] = Math.max(h[i], p[i]); }
  for (const piece of plan.pieces) {
    if (piece.forme !== 'plaque') continue;
    const n = normale(piece.q); if (Math.abs(n[1]) > 0.9) continue;   // planchers et toits plats : les deux côtés en couleur
    let d = 0, portee = 0; for (let i = 0; i < 3; i++) { d += n[i] * (piece.p[i] - (b[i] + h[i]) / 2); portee += Math.abs(n[i]) * (h[i] - b[i]) / 2; }
    if (Math.abs(d) > 0.55 * portee && portee > 0.3) m.set(piece.id, Math.sign(d));
  }
  return m;
}

const aire = c => { let s = 0; for (let i = 0, j = c.length - 1; i < c.length; j = i++) s += c[j][0] * c[i][1] - c[i][0] * c[j][1]; return s; };
const tourner = (c, sens) => aire(c) * sens < 0 ? [...c].reverse() : c;
/** Le coup de ciseaux : coins un peu à côté, longs bords qui flottent. */
function ciseaux(contour, r, jeu, pas = 0) {
  const o = [];
  for (let i = 0; i < contour.length; i++) {
    const a = contour[i], b = contour[(i + 1) % contour.length], dx = b[0] - a[0], dy = b[1] - a[1], l = Math.hypot(dx, dy);
    o.push(new Vector2(a[0] + r.entre(-jeu, jeu), a[1] + r.entre(-jeu, jeu)));
    if (pas && l > pas) { const t = r.entre(0.35, 0.65), e = r.entre(-jeu, jeu) * 1.3; o.push(new Vector2(a[0] + dx * t - dy / l * e, a[1] + dy * t + dx / l * e)); }
  }
  return o;
}
const boiteDe = c => c.reduce((b, [x, y]) => [Math.min(b[0], x), Math.min(b[1], y), Math.max(b[2], x), Math.max(b[3], y)], [1e9, 1e9, -1e9, -1e9]);

function plaque(s, q, h, r) {
  const [l, H] = q.taille, e = q.taille[2] ?? EPAISSEUR[q.matiere] ?? 0.1, brut = q.contour?.length > 2 ? q.contour : [[-l / 2, -H / 2], [l / 2, -H / 2], [l / 2, H / 2], [-l / 2, H / 2]];
  const B = boiteDe(brut), petit = Math.min(B[2] - B[0], B[3] - B[1]); let jeu = Math.min(0.013, petit * 0.02);
  const trous = (q.trous ?? []).filter(t => t.length > 2);
  for (const t of trous) { const b = boiteDe(t); if (Math.min(b[0] - B[0], b[1] - B[1], B[2] - b[2], B[3] - b[3]) < 0.03) jeu = 0; }   // un trou au ras du bord ne doit pas le croiser
  const bords = [ciseaux(tourner(brut, 1), r, jeu, 2.2), ...trous.map(t => ciseaux(tourner(t, -1), r, Math.min(jeu, 0.009)))], faces = ShapeUtils.triangulateShape(bords[0], bords.slice(1));
  const tx = r.entre(-0.022, 0.022), ty = r.entre(-0.022, 0.022);   // chaque feuille est collée un peu de travers : sa lumière diffère
  for (const c of [1, -1]) {
    const d = s.nv, t = c > 0 ? h.face : h.dos; for (const b of bords) for (const p of b) s.sommet(p.x, p.y, c * e / 2, tx, ty, c * 0.999, p.x + h.du, p.y + h.dv, t);
    for (const f of faces) c > 0 ? s.tri(d + f[0], d + f[1], d + f[2]) : s.tri(d + f[0], d + f[2], d + f[1]);
  }
  s.L = s.bords; for (const b of bords) for (let i = 0; i < b.length; i++) chant(s, b[i], b[(i + 1) % b.length], -e / 2, e / 2, h.chant, h.du);
  s.L = s.faces; return e;
}
function chant(s, a, b, bas, haut, t, du) {
  const dx = b.x - a.x, dy = b.y - a.y, l = Math.hypot(dx, dy); if (l < 1e-5) return; const nx = dy / l, ny = -dx / l;
  s.carre(s.sommet(a.x, a.y, bas, nx, ny, 0, a.x + du, 0, t), s.sommet(b.x, b.y, bas, nx, ny, 0, b.x + du, 0, t), s.sommet(b.x, b.y, haut, nx, ny, 0, b.x + du, 1, t), s.sommet(a.x, a.y, haut, nx, ny, 0, a.x + du, 1, t));
}
/** Papiers collés : posés à deux centimètres, un coin qui se relève, un bord plus sombre qui les détache du fond.
    `plat: true` : ni coin relevé ni bord, pour un papier dont le tour est caché. */
function decors(s, q, e, r) {
  const poses = []; s.L = s.bords;
  for (const d of q.decor) {
    if (!(d.contour?.length > 2)) continue;
    const c = d.face === -1 ? -1 : 1, b = boiteDe(d.contour), petit = Math.min(b[2] - b[0], b[3] - b[1]);
    let etage = 0; for (const o of poses) if (o.c === c && o.b[0] < b[2] && b[0] < o.b[2] && o.b[1] < b[3] && b[1] < o.b[3]) etage = Math.max(etage, o.etage + 1);
    poses.push({ b, c, etage });
    const bord = ciseaux(tourner(d.contour, 1), r, Math.min(0.01, petit * 0.03)), coin = r.entier(0, bord.length - 1), leve = Math.min(0.06, petit * 0.14) * r() * (d.plat ? 0 : 1), fond = e / 2 + etage * 0.014;
    const clair = r.entre(0.95, 1.04), t = teinte(d.couleur, 'papier', clair), sombre = teinte(d.couleur, 'papier', clair * 0.7), du = r() * 8, z = i => fond + 0.018 + (i === coin ? leve : 0), n = s.nv, k = leve / Math.max(petit, 0.1);
    bord.forEach((p, i) => s.sommet(p.x, p.y, c * z(i), i === coin ? k * Math.sign(-p.x + (b[0] + b[2]) / 2) : 0, 0, c * 0.99, p.x + du, p.y + du, t));
    for (const f of ShapeUtils.triangulateShape(bord, [])) c > 0 ? s.tri(n + f[0], n + f[1], n + f[2]) : s.tri(n + f[0], n + f[2], n + f[1]);
    if (!d.plat) bord.forEach((a, i) => {
      const j = (i + 1) % bord.length; s.L = Math.max(z(i), z(j)) - e / 2 > 0.04 ? s.bords : s.flancs;   // tuiles qui se chevauchent, coin relevé : leur trait sombre se voit de loin
      const g = bord[j], dx = g.x - a.x, dy = g.y - a.y, l = Math.hypot(dx, dy) || 1, nx = dy / l, ny = -dx / l, S = (p, h) => s.sommet(p.x, p.y, c * h, nx, ny, 0, p.x + du, p.y + du, sombre);
      const A = S(a, e / 2), D = S(g, e / 2), E = S(g, z(j)), F = S(a, z(i)); c > 0 ? s.carre(A, D, E, F) : s.carre(A, F, E, D);
    }); s.L = s.bords;
  }
}
const COTES = [[0, 1, 2, 1], [0, 1, 2, -1], [1, 2, 0, 1], [1, 2, 0, -1], [2, 0, 1, 1], [2, 0, 1, -1]];
function boite(s, q, h, r) {
  const t = q.taille, jeu = Math.min(0.012, Math.min(...t) * 0.03), coins = Array.from({ length: 8 }, (_, i) => [0, 1, 2].map(k => ((i >> k & 1) - 0.5) * t[k] + r.entre(-jeu, jeu)));
  for (const [a, b, c, g] of COTES) {   // a : normale ; b, c : les deux autres axes, dans le sens direct
    const n = [0, 0, 0]; n[a] = g; const S = (i, j) => { const p = coins[(g > 0) << a | i << b | j << c], [u, v] = a === 1 ? [p[0], p[2]] : a === 0 ? [p[2], p[1]] : [p[0], p[1]]; return s.sommet(p[0], p[1], p[2], n[0], n[1], n[2], u + h.du, v + h.dv, h.face); };
    const A = S(0, 0), B = S(1, 0), C = S(1, 1), D = S(0, 1); g > 0 ? s.carre(A, B, C, D) : s.carre(A, D, C, B);
  }
  return t[2];
}
function tube(s, q, h, r) {
  const [d, H] = q.taille, R = d / 2, n = d < 0.15 ? 7 : d < 0.7 ? 12 : 20, a0 = r() * 6.28, ovale = r.entre(0.97, 1);
  for (let i = 0; i <= n; i++) { const a = a0 + i % n / n * 2 * Math.PI, x = Math.cos(a), z = Math.sin(a), u = i / n * Math.PI * d + h.du; s.sommet(x * R, -H / 2, z * R * ovale, x, 0, z, u, -H / 2 + h.dv, h.face); s.sommet(x * R, H / 2, z * R * ovale, x, 0, z, u, H / 2 + h.dv, h.face); }
  const o = s.nv - 2 * n - 2; for (let i = 0; i < n; i++) { const k = o + 2 * i; s.carre(k, k + 1, k + 3, k + 2); }
  for (const c of [1, -1]) {
    const m = s.nv; for (let i = 0; i < n; i++) { const a = a0 + i / n * 2 * Math.PI, x = Math.cos(a) * R, z = Math.sin(a) * R * ovale; s.sommet(x, c * H / 2, z, 0, c, 0, x + h.du, z + h.dv, h.face); }
    for (let i = 1; i < n - 1; i++) c > 0 ? s.tri(m, m + i + 1, m + i) : s.tri(m, m + i, m + i + 1);
  }
  return d;
}
const FORMES = { plaque, boite, tube };
/** Écrit une pièce de Plan dans le sac, dans son propre repère. */
export function batirPiece(s, piece, h) {
  const r = hasard(piece.id + '/coupe'), e = (FORMES[piece.forme] ?? boite)(s, piece, h, r);
  if (piece.decor?.length) decors(s, piece, e, r);
}

const GROUPE = { face: 'face', dos: 'dos', tranche: 'chant', levre: 'levre' };
/** Écrit un éclat de physique/dechirure.js. Sans `groupes`, la normale dit la face ; `pele` : peau arrachée, cannelures à nu ; sans `uv`, la position. */
export function batirEclat(s, e, h) {
  const P = e.sommets, N = e.normales, U = e.uv, n = P.length / 3, d = s.nv, t = h.face;
  s.reserver(d + n);
  for (let i = 0; i < n; i++) s.sommet(P[3 * i], P[3 * i + 1], P[3 * i + 2], N[3 * i], N[3 * i + 1], N[3 * i + 2], h.du + (U ? U[2 * i] : P[3 * i]), U ? U[2 * i + 1] : P[3 * i + 1] + h.dv, e.groupes ? t : N[3 * i + 2] > 0.5 ? h.face : N[3 * i + 2] < -0.5 ? h.dos : h.levre);
  const I = e.indices;
  for (const g of e.groupes ?? [{ nom: 'face', debut: 0, compte: I.length, tout: true }]) {
    const x = e.pele && g.nom === 'face' ? h.pele : h[GROUPE[g.nom]] ?? h.levre, bord = g.nom === 'tranche' || g.nom === 'levre'; s.L = bord ? s.bords : s.faces;
    for (let i = g.debut; i < g.debut + g.compte; i += 3) s.tri(d + I[i], d + I[i + 1], d + I[i + 2]);
    if (!g.tout) for (let i = g.debut; i < g.debut + g.compte; i++) { const v = d + I[i], k = v * 4; s.C[k] = x.r; s.C[k + 1] = x.g; s.C[k + 2] = x.b; s.K[v] = x.k; if (!bord && U) s.U[v * 2 + 1] = U[2 * I[i] + 1] + h.dv; }
  }
  s.L = s.bords;
  for (const c of e.decor ?? []) {
    const m = s.nv, q = teinte(c.couleur, 'papier'), A = c.sommets, B = c.normales;
    for (let i = 0; i < A.length; i += 3) s.sommet(A[i], A[i + 1], A[i + 2], B[i], B[i + 1], B[i + 2], A[i] + h.du, A[i + 1] + h.dv, q);
    for (let i = 0; i < c.indices.length; i += 3) s.tri(m + c.indices[i], m + c.indices[i + 1], m + c.indices[i + 2]);
  }
}
