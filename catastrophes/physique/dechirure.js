/* Le carton qui se déchire. Fonctions pures : mêmes entrées, mêmes éclats.
   La pièce est mise à plat (un tube se déroule, une boîte se déplie), maillée en triangles, partagée entre des lambeaux
   inégaux, puis chaque lambeau reprend son épaisseur et sa courbure. Les lambeaux se partagent les triangles d'un même
   maillage : leurs aires s'additionnent exactement. Les cannelures suivent l'axe y de la pièce. */
import { hasard, EPAISSEUR } from '../socle/commun.js';

const DENSITE = { carton: 130, ondule: 95, papier: 260, soie: 90 };   // kg par mètre cube du jeu
const GROUPES = ['face', 'dos', 'tranche', 'levre'];
const { min, max, abs, sqrt, sin, cos, PI } = Math;
const hypot = (a, b, c = 0) => sqrt(a * a + b * b + c * c);
const borne = (x, a, b) => x < a ? a : x > b ? b : x;

/* ---------- quaternions ---------- */
const QI = [0, 0, 0, 1];
const qmul = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
const conj = q => [-q[0], -q[1], -q[2], q[3]];
function tourner(q, v) {
  const [x, y, z, w] = q, a = 2 * (y * v[2] - z * v[1]), b = 2 * (z * v[0] - x * v[2]), c = 2 * (x * v[1] - y * v[0]);
  return [v[0] + w * a + y * c - z * b, v[1] + w * b + z * a - x * c, v[2] + w * c + x * b - y * a];
}
const direct = (ax, ay, bx, by, qx, qy) => (bx - ax) * (qy - ay) - (by - ay) * (qx - ax) > 1e-6;
const plus = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];

/* ---------- la pièce mise à plat ---------- */
const rect = (l, h) => [[-l / 2, -h / 2], [l / 2, -h / 2], [l / 2, h / 2], [-l / 2, h / 2]];
const R2 = Math.SQRT1_2;
const plat = (contour, trous, e, q, o) => ({ contour, trous, e, pose: (u, v) => ({ p: plus(o, tourner(q, [u, v, 0])), q }), viser: p => { const l = tourner(conj(q), [p[0] - o[0], p[1] - o[1], p[2] - o[2]]); return [l[0], l[1]]; }, plis: [], courbure: 0, sens: n => tourner(conj(q), n)[2] });
/** Feuilles qui composent la pièce : une pour une plaque ou un tube, ceinture et deux couvercles pour une boîte. */
function feuilles(piece) {
  const t = piece.taille, mat = EPAISSEUR[piece.matiere] ?? 0.12;
  if (piece.forme === 'tube') {
    const e = min(mat, t[0] * 0.22), R = (t[0] - e) / 2, P = 2 * PI * R;
    return [ceinture(P, t[1], e, [0, R], [], 1 / R, p => { const a = Math.atan2(p[0], p[2]); return (a < 0 ? a + 2 * PI : a) * R; })];
  }
  if (piece.forme !== 'boite') return [plat(piece.contour ?? rect(t[0], t[1]), piece.trous ?? [], t[2] || mat, QI, [0, 0, 0])];
  const [x, y, z] = t, m = min(x, y, z);
  if (m <= 0.32) {   // feuille ou baguette : sa plus petite cote est l'épaisseur
    if (m === z) return [plat(rect(x, y), [], z, QI, [0, 0, 0])];
    if (m === y) return [plat(rect(x, z), [], y, [-R2, 0, 0, R2], [0, 0, 0])];
    return [plat(rect(z, y), [], x, [0, R2, 0, R2], [0, 0, 0])];
  }
  const e = min(mat, m * 0.22), X = x - e, Z = z - e;
  return [
    ceinture(2 * (X + Z), y, e, [-X / 2, Z / 2], [X, X + Z, 2 * X + Z], 0, p => {
      const bx = borne(p[0], -X / 2, X / 2), bz = borne(p[2], -Z / 2, Z / 2);
      return abs(p[2]) / Z > abs(p[0]) / X ? (p[2] > 0 ? bx + X / 2 : X + Z + X / 2 - bx) : (p[0] > 0 ? X + Z / 2 - bz : 2 * X + Z + bz + Z / 2);
    }),
    plat(rect(X, Z), [], e, [-R2, 0, 0, R2], [0, (y - e) / 2, 0]), plat(rect(X, Z), [], e, [R2, 0, 0, R2], [0, (e - y) / 2, 0]),
  ];
}
function ceinture(P, h, e, [x0, z0], coins, courbure, aller) {
  const plis = coins.map(s => [s, PI / 2]), base = profil(plis, courbure, e), c = {};
  return { contour: [[0, -h / 2], [P, -h / 2], [P, h / 2], [0, h / 2]], trous: [], e, lignes: coins, plis, courbure,
    pose(u, v) { suivre(u, base, c); return { p: [x0 + c.S, v, z0 + c.Z], q: [0, sin(c.a / 2), 0, cos(c.a / 2)] }; },
    viser: p => [aller(p), p[1]], sens: () => -1 };
}
const aireDe = c => { let a = 0; for (let i = 0, j = c.length - 1; i < c.length; j = i++) a += c[j][0] * c[i][1] - c[i][0] * c[j][1]; return a / 2; };
const aireFeuille = f => abs(aireDe(f.contour)) - f.trous.reduce((a, t) => a + abs(aireDe(t)), 0);
/** Aire de carton d'une pièce, en m². */
export const aire = piece => feuilles(piece).reduce((a, f) => a + aireFeuille(f), 0);
/** Masse d'une pièce : la sienne si elle en porte une, sinon selon sa matière. */
export const masse = piece => piece.masse ?? feuilles(piece).reduce((a, f) => a + aireFeuille(f) * f.e, 0) * (DENSITE[piece.matiere] ?? 130);

/** Profil d'une feuille courbée le long de s, droit en s = 0. Chaque pli [place, angle] s'arrondit assez pour que
    l'épaisseur ne se retourne pas dans son creux. */
function profil(plis, courbure, e) {
  const d = [-1e4], k = [courbure];
  for (const [s, a] of plis) { const w = max(abs(a) * 0.33 * e, 1e-5), b = max(s - w, d[d.length - 1] + 1e-6); d.push(b, s + w); k.push(courbure + a / (2 * w), courbure); }
  const n = d.length, S = new Float64Array(n), Z = new Float64Array(n), A = new Float64Array(n), c = { d, k, S, Z, A }, o = {};
  let z = n - 1; while (d[z] > 0) z--;
  for (let i = z + 1; i < n; i++) { const g = i - 1 === z ? z : i - 1; arc(i === z + 1 ? 0 : S[g], i === z + 1 ? 0 : Z[g], i === z + 1 ? 0 : A[g], k[g], i === z + 1 ? d[i] : d[i] - d[g], o); S[i] = o.S; Z[i] = o.Z; A[i] = o.a; }
  for (let i = z; i > 0; i--) { const t = i === z; arc(t ? 0 : S[i + 1], t ? 0 : Z[i + 1], t ? 0 : A[i + 1], k[i], t ? d[i] : d[i] - d[i + 1], o); S[i] = o.S; Z[i] = o.Z; A[i] = o.a; }
  c.z = z; return c;
}
function arc(S, Z, a, k, l, r) { if (abs(k) < 1e-6) { r.S = S + l * cos(a); r.Z = Z - l * sin(a); r.a = a; } else { const b = a + k * l; r.S = S + (sin(b) - sin(a)) / k; r.Z = Z + (cos(b) - cos(a)) / k; r.a = b; } }
function suivre(s, c, r) {
  let i = c.d.length - 1; while (c.d[i] > s) i--;
  if (i === c.z) arc(0, 0, 0, c.k[i], s, r); else if (i > c.z) arc(c.S[i], c.Z[i], c.A[i], c.k[i], s - c.d[i], r); else arc(c.S[i + 1], c.Z[i + 1], c.A[i + 1], c.k[i], s - c.d[i + 1], r);
}

/* ---------- maillage à plat ---------- */
function dedans(c, x, y) {
  let d = false;
  for (let i = 0, j = c.length - 1; i < c.length; j = i++) { const a = c[i], b = c[j]; if (a[1] > y !== b[1] > y && x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]) d = !d; }
  return d;
}
/** Triangulation de Delaunay qui respecte contour, trous et lignes de pli. Rend X, Y, T (triangles directs), coin (bords de trous). */
function mailler(f, h, r) {
  const X = [], Y = [], px = [], py = [], coin = [], contraintes = [];
  let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
  for (const [x, y] of f.contour) { x0 = min(x0, x); y0 = min(y0, y); x1 = max(x1, x); y1 = max(y1, y); }
  const D = max(x1 - x0, y1 - y0), mx = (x0 + x1) / 2, my = (y0 + y1) / 2, flou = D * 2e-6;
  const point = (x, y) => { for (let i = 3; i < X.length; i++) if (abs(X[i] - x) < 1e-5 && abs(Y[i] - y) < 1e-5) return i; X.push(x); Y.push(y); px.push(x + r.entre(-flou, flou)); py.push(y + r.entre(-flou, flou)); coin.push(0); return X.length - 1; };
  X.push(mx - 60 * D, mx + 60 * D, mx); Y.push(my - 40 * D, my - 40 * D, my + 70 * D); px.push(...X); py.push(...Y); coin.push(0, 0, 0);
  const suite = (a, b) => { const n = max(1, Math.ceil(hypot(b[0] - a[0], b[1] - a[1]) / h - 0.25)); let p = point(a[0], a[1]); for (let i = 1; i <= n; i++) { const q = point(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n); if (p !== q) contraintes.push(p, q); p = q; } };
  const murs = [];
  const boucle = (c, trou) => { for (let i = 0; i < c.length; i++) { const a = c[i], b = c[(i + 1) % c.length]; suite(a, b); murs.push(a[0], a[1], b[0], b[1]); if (trou) coin[point(a[0], a[1])] = 1; } };
  boucle(f.contour, false); for (const t of f.trous) boucle(t, true);
  const nBord = X.length;
  for (const u of f.lignes ?? []) { suite([u, y0], [u, y1]); murs.push(u, y0, u, y1); }
  const plein = (x, y) => { if (!dedans(f.contour, x, y)) return false; for (const t of f.trous) if (dedans(t, x, y)) return false; return true; };
  const pasY = h * 0.87, g2 = (0.5 * h) ** 2;
  for (let j = 0, y = y0 + pasY * 0.5; y < y1; y += pasY, j++) for (let x = x0 + (j & 1 ? 0.25 : 0.75) * h; x < x1; x += h) {
    const a = x + r.entre(-0.3, 0.3) * h, b = y + r.entre(-0.3, 0.3) * h;
    let libre = true;
    for (let k = 0; k < murs.length && libre; k += 4) { const ux = murs[k + 2] - murs[k], uy = murs[k + 3] - murs[k + 1], t = borne(((a - murs[k]) * ux + (b - murs[k + 1]) * uy) / (ux * ux + uy * uy), 0, 1); libre = (murs[k] + ux * t - a) ** 2 + (murs[k + 1] + uy * t - b) ** 2 > g2; }
    if (libre && plein(a, b)) { X.push(a); Y.push(b); px.push(a); py.push(b); coin.push(0); }
  }
  // insertion point par point
  const A = [], B = [], C = [], ox = [], oy = [], rr = [];
  const poser = (a, b, c) => {
    const bx = px[b] - px[a], by = py[b] - py[a], cx = px[c] - px[a], cy = py[c] - py[a], d = 2 * (bx * cy - by * cx), b2 = bx * bx + by * by, c2 = cx * cx + cy * cy;
    const ux = (cy * b2 - by * c2) / d, uy = (bx * c2 - cx * b2) / d; A.push(a); B.push(b); C.push(c); ox.push(px[a] + ux); oy.push(py[a] + uy); rr.push(ux * ux + uy * uy);
  };
  poser(0, 1, 2);
  const inserer = i => {
    const e = [], x = px[i], y = py[i]; let w = 0;
    for (let t = 0; t < A.length; t++) {
      const dx = ox[t] - x, dy = oy[t] - y;
      if (dx * dx + dy * dy < rr[t]) e.push(A[t], B[t], B[t], C[t], C[t], A[t]);
      else { if (w !== t) { A[w] = A[t]; B[w] = B[t]; C[w] = C[t]; ox[w] = ox[t]; oy[w] = oy[t]; rr[w] = rr[t]; } w++; }
    }
    A.length = B.length = C.length = ox.length = oy.length = rr.length = w;
    for (let k = 0; k < e.length; k += 2) { let seul = true; for (let l = 0; l < e.length && seul; l += 2) seul = !(e[l] === e[k + 1] && e[l + 1] === e[k]); if (seul) poser(e[k], e[k + 1], i); }
  };
  for (let i = 3; i < X.length; i++) inserer(i);
  for (let tour = 0, aVoir = contraintes; tour < 7 && aVoir.length; tour++) {   // une arête de bord manquante se coupe en deux
    const nt = A.length, tete = new Int32Array(X.length).fill(-1), suite = new Int32Array(3 * nt), vers = new Int32Array(3 * nt), suivantes = [];
    for (let t = 0, k = 0; t < nt; t++) { const a = A[t], b = B[t], c = C[t]; suite[k] = tete[a]; tete[a] = k; vers[k++] = b; suite[k] = tete[b]; tete[b] = k; vers[k++] = c; suite[k] = tete[c]; tete[c] = k; vers[k++] = a; }
    const la = (a, b) => { for (let k = tete[a]; k >= 0; k = suite[k]) if (vers[k] === b) return true; return false; };
    for (let k = 0; k < aVoir.length; k += 2) {
      const a = aVoir[k], b = aVoir[k + 1]; if (la(a, b) || la(b, a)) continue;
      const avant = X.length, m = point((X[a] + X[b]) / 2, (Y[a] + Y[b]) / 2); if (X.length > avant) inserer(m); if (m !== a && m !== b) suivantes.push(a, m, m, b);
    }
    aVoir = suivantes;
  }
  const T = [];
  for (let t = 0; t < A.length; t++) {
    const a = A[t], b = B[t], c = C[t]; if (a < 3 || b < 3 || c < 3) continue;
    if ((X[b] - X[a]) * (Y[c] - Y[a]) - (Y[b] - Y[a]) * (X[c] - X[a]) > 2e-7 && plein((X[a] + X[b] + X[c]) / 3, (Y[a] + Y[b] + Y[c]) / 3)) T.push(a, b, c);
  }
  const fixe = new Uint8Array(X.length); for (const u of f.lignes ?? []) for (let i = nBord; i < X.length; i++) if (abs(X[i] - u) < 1e-6) fixe[i] = 1;
  return { X, Y, T, coin, fixe };
}

/* ---------- partage en lambeaux ---------- */
function partager(M, n, vise, h, r) {
  const { X, Y, T, coin } = M, N = X.length, nt = T.length / 3, voisin = new Int32Array(nt * 3).fill(-1), tete = new Int32Array(N).fill(-1), suite = new Int32Array(nt * 3), pli = M.pli = M.fixe, bord = M.bord = pli.slice();
  for (let k = 0; k < nt * 3; k++) { suite[k] = tete[T[k]]; tete[T[k]] = k; }
  for (let k = 0; k < nt * 3; k++) { const b = T[k % 3 === 2 ? k - 2 : k + 1]; for (let o = tete[b]; o >= 0; o = suite[o]) if (T[o % 3 === 2 ? o - 2 : o + 1] === T[k]) { voisin[k] = o / 3 | 0; break; } }
  const libre = new Uint8Array(N);
  for (let k = 0; k < nt * 3; k++) if (voisin[k] < 0) { const a = T[k], b = T[k - k % 3 + (k % 3 + 1) % 3]; bord[a] = bord[b] = libre[a] = libre[b] = 1; }
  const gx = new Float64Array(nt), gy = new Float64Array(nt), at = new Float64Array(nt);
  for (let t = 0; t < nt; t++) { const a = T[3 * t], b = T[3 * t + 1], c = T[3 * t + 2]; gx[t] = (X[a] + X[b] + X[c]) / 3; gy[t] = (Y[a] + Y[b] + Y[c]) / 3; at[t] = ((X[b] - X[a]) * (Y[c] - Y[a]) - (Y[b] - Y[a]) * (X[c] - X[a])) / 2; }
  n = min(n, nt);
  // départs : une couronne irrégulière autour du choc, puis les grands vides
  const proche = (x, y, pris) => { let m = -1, d = 1e18; for (let t = 0; t < nt; t++) if (!pris.has(t)) { const q = (gx[t] - x) ** 2 + (gy[t] - y) ** 2; if (q < d) { d = q; m = t; } } return m; };
  const S = new Set(), couronne = min(n, max(2, Math.round(n * 0.5))), phase = r() * 6.28;
  for (let i = 0; i < couronne; i++) { const a = phase + (i + r.entre(-0.3, 0.3)) * 2 * PI / couronne, d = h * r.entre(0.5, 2); S.add(proche(vise[0] + cos(a) * d, vise[1] + sin(a) * d, S)); }
  while (S.size < n) { let m = -1, d = -1; for (let k = 0; k < 7; k++) { const t = r.entier(0, nt - 1); if (S.has(t)) continue; let q = 1e9; for (const s of S) q = min(q, hypot(gx[t] - gx[s], gy[t] - gy[s])); if (q > d) { d = q; m = t; } } if (m < 0) m = proche(vise[0], vise[1], S); S.add(m); }
  // chaque départ avance à son allure, mieux le long des cannelures ; les ponts entre deux trous retiennent
  const label = new Int32Array(nt).fill(-1), cout = new Float64Array(nt).fill(1e18), fait = new Uint8Array(nt), allure = [];
  let i = 0; for (const s of S) { label[s] = i; cout[s] = 0; allure[i++] = 0.55 + 1.5 * r() ** 1.6; }
  for (let k = 0; k < nt; k++) {
    let t = -1, d = 1e18; for (let j = 0; j < nt; j++) if (!fait[j] && cout[j] < d) { d = cout[j]; t = j; } if (t < 0) break; fait[t] = 1;
    for (let e = 0; e < 3; e++) {
      const v = voisin[3 * t + e]; if (v < 0 || fait[v]) continue; const a = T[3 * t + e], b = T[3 * t + (e + 1) % 3];
      const c = d + (hypot(gx[v] - gx[t], (gy[v] - gy[t]) * 0.62) * r.entre(0.75, 1.35) + (libre[a] && libre[b] ? 1.3 * h : 0) + (coin[a] || coin[b] ? 0.4 * h : 0)) / allure[label[t]];
      if (c < cout[v]) { cout[v] = c; label[v] = label[t]; }
    }
  }
  return Object.assign(M, { voisin, label, gx, gy, at, n, nt });
}

/** Adoucit le tracé des déchirures, puis lui donne ses dents. Une dent reste entre les centres des deux triangles voisins. */
function denteler(M, pas, mordant, r) {
  const { X, Y, T, voisin, label, bord, nt, gx, gy } = M, N = X.length, deg = new Uint8Array(N), va = new Int32Array(N), vb = new Int32Array(N), autour = Array.from({ length: N }, () => []);
  for (let t = 0; t < nt; t++) for (let e = 0; e < 3; e++) {
    const a = T[3 * t + e], b = T[3 * t + (e + 1) % 3], v = voisin[3 * t + e]; autour[a].push(t);
    if (v > t && label[v] !== label[t]) { if (deg[a]++) vb[a] = b; else va[a] = b; if (deg[b]++) vb[b] = a; else va[b] = a; }
  }
  const surf = t => { const a = T[3 * t], b = T[3 * t + 1], c = T[3 * t + 2]; return ((X[b] - X[a]) * (Y[c] - Y[a]) - (Y[b] - Y[a]) * (X[c] - X[a])) / 2; };
  for (let tour = 0; tour < 3; tour++) for (let v = 3; v < N; v++) if (deg[v] === 2 && !bord[v]) {
    const x = X[v], y = Y[v], f = r.entre(0.35, 0.75); X[v] += ((X[va[v]] + X[vb[v]]) / 2 - x) * f; Y[v] += ((Y[va[v]] + Y[vb[v]]) / 2 - y) * f;
    for (const t of autour[v]) if (surf(t) < 0.3 * M.at[t]) { X[v] = x; Y[v] = y; break; }
  }
  for (let t = 0; t < nt; t++) { gx[t] = (X[T[3 * t]] + X[T[3 * t + 1]] + X[T[3 * t + 2]]) / 3; gy[t] = (Y[T[3 * t]] + Y[T[3 * t + 1]] + Y[T[3 * t + 2]]) / 3; M.at[t] = surf(t); }
  const fil = M.fil = new Array(nt * 3);   // par arête déchirée : points intermédiaires, dans le sens du triangle
  for (let t = 0; t < nt; t++) for (let e = 0; e < 3; e++) {
    const v = voisin[3 * t + e]; if (v < t || label[v] === label[t]) continue;
    const a = T[3 * t + e], b = T[3 * t + (e + 1) % 3], dx = X[b] - X[a], dy = Y[b] - Y[a], L = hypot(dx, dy), m = borne(Math.round(L / pas), 2, 5), nx = -dy / L, ny = dx / L, pts = [], ecarts = [];
    const limite = (c, s, q) => { const l = ((gx[c] - X[a]) * dx + (gy[c] - Y[a]) * dy) / (L * L), H = s * ((gx[c] - X[a]) * nx + (gy[c] - Y[a]) * ny); return 0.72 * H * min(q / max(l, 1e-3), (1 - q) / max(1 - l, 1e-3), 1); };
    const travers = 0.3 + 0.7 * abs(dx) / L, droit = M.pli[a] && M.pli[b] ? 0 : 1, houle = droit * r.entre(-1, 1) * 0.16 * L; let cote = r() < 0.5 ? 1 : -1;
    for (let k = 1; k < m; k++) {
      const q = (k + r.entre(-0.38, 0.38)) / m, dent = droit * r() ** 1.5 * mordant * travers; if (r() < 0.72) cote = -cote;
      const o = borne(houle * 4 * q * (1 - q) + cote * dent, -limite(v, -1, q), limite(t, 1, q)); ecarts.push(q, o);
    }
    for (let f = 1; ; f *= 0.7) {   // vus de chaque centre, les points doivent se suivre sans revenir en arrière
      let px = X[a], py = Y[a], bon = true; pts.length = 0; if (f < 0.05) f = 0;
      for (let k = 0; k <= ecarts.length && bon; k += 2) { const q = ecarts[k] ?? 1, o = (ecarts[k + 1] ?? 0) * f, x = X[a] + dx * q + nx * o, y = Y[a] + dy * q + ny * o; bon = direct(gx[t], gy[t], px, py, x, y) && direct(gx[v], gy[v], x, y, px, py); if (k < ecarts.length) pts.push(x, y); px = x; py = y; }
      if (bon || !f) break;
    }
    fil[3 * t + e] = pts; const w = [0, 1, 2].find(i => voisin[3 * v + i] === t && T[3 * v + i] === b), inv = []; for (let k = pts.length - 2; k >= 0; k -= 2) inv.push(pts[k], pts[k + 1]); fil[3 * v + w] = inv;
  }
  Object.assign(M, { autour, deg, RX: new Float64Array(N), RY: new Float64Array(N), bas: new Float64Array(N), vu: new Uint8Array(N), dessus: new Int32Array(N), dessous: new Int32Array(N), retraits: new Array(3 * nt) });   // tampons repris par chaque lambeau
}

/* ---------- mise en volume d'un lambeau ---------- */
let P3 = new Float64Array(65536 * 3), N3 = new Float64Array(65536 * 3), UV = new Float64Array(65536 * 2);   // brouillons réemployés
function lambeau(M, f, lab, forme, reglage, r, essai = 0) {
  const { X, Y, T, voisin, label, fil, gx, gy, at, nt, bord, deg, autour } = M, e = f.e, haut = e / 2, ix = { face: [], dos: [], tranche: [], levre: [] };
  const mien = []; let cx = 0, cy = 0, A = 0;
  for (let t = 0; t < nt; t++) if (label[t] === lab) { mien.push(t); A += at[t]; cx += at[t] * gx[t]; cy += at[t] * gy[t]; }
  cx = cx / A + 1.3e-4; cy /= A;
  const F = forme(cx, cy, A), { dx, dy, plis, courbure } = F, ligne = profil(plis, courbure, e), c = {};
  let nv = 0;
  const sommet = (x, y, z, u = x, v = y, face = 0) => {
    const s = (x - cx) * dx + (y - cy) * dy, t = (y - cy) * dx - (x - cx) * dy; suivre(s, ligne, c);
    const sa = sin(c.a), ca = cos(c.a), w = c.S + sa * z, i = 3 * nv;
    P3[i] = w * dx - t * dy; P3[i + 1] = w * dy + t * dx; P3[i + 2] = c.Z + ca * z; UV[2 * nv] = u; UV[2 * nv + 1] = v;
    if (face) { N3[i] = face * sa * dx; N3[i + 1] = face * sa * dy; N3[i + 2] = face * ca; }
    return nv++;
  };
  const jumeau = i => { for (let k = 0; k < 3; k++) P3[3 * nv + k] = P3[3 * i + k]; UV[2 * nv] = UV[2 * i]; UV[2 * nv + 1] = UV[2 * i + 1]; return nv++; };
  const facette = (g, a, b, d, q) => {   // quadrilatère à arêtes vives, sommets à lui ; rend plat ce qui est dégénéré
    const ax = P3[3 * d] - P3[3 * a], ay = P3[3 * d + 1] - P3[3 * a + 1], az = P3[3 * d + 2] - P3[3 * a + 2], o = q < 0 ? a : q, bx = P3[3 * o] - P3[3 * b], by = P3[3 * o + 1] - P3[3 * b + 1], bz = P3[3 * o + 2] - P3[3 * b + 2];
    let x = ay * bz - az * by, y = az * bx - ax * bz, z = ax * by - ay * bx; const l = hypot(x, y, z) || 1; x /= l; y /= l; z /= l;
    const penche = (i, j, k) => { i *= 3; j *= 3; k *= 3; const ux = P3[j] - P3[i], uy = P3[j + 1] - P3[i + 1], uz = P3[j + 2] - P3[i + 2], vx = P3[k] - P3[i], vy = P3[k + 1] - P3[i + 1], vz = P3[k + 2] - P3[i + 2]; return (uy * vz - uz * vy) * x + (uz * vx - ux * vz) * y + (ux * vy - uy * vx) * z < 0; };
    if (g === 'levre' && q >= 0 && (penche(a, b, d) || penche(a, d, q))) { facette(g, a, b, d, -1); facette(g, jumeau(a), jumeau(d), q, -1); return; }   // trop gauche : deux facettes
    for (const i of q < 0 ? [a, b, d] : [a, b, d, q]) { N3[3 * i] = x; N3[3 * i + 1] = y; N3[3 * i + 2] = z; }
    ix[g].push(a, b, d); if (q >= 0) ix[g].push(a, d, q);
  };
  // retrait de la couche du dessus : aux sommets, vers l'intérieur du lambeau ; aux dents, vers le centre du triangle
  const { RX, RY, bas, dessus, dessous, vu } = M, { levre } = reglage, pele = reglage.pele;
  const largeur = () => levre * (r() < 0.22 ? 0.06 : 0.2 + 1.5 * r() ** 2.2), creux = () => e * r.entre(0.22, 0.55);
  const rx = v => RX[v], ry = v => RY[v], retraits = M.retraits;
  for (const t of mien) for (let k = 3 * t; k < 3 * t + 3; k++) { const v = T[k]; RX[v] = X[v]; RY[v] = Y[v]; bas[v] = vu[v] = 0; dessus[v] = dessous[v] = -1; }
  for (const t of mien) for (let k = 0; k < 3; k++) { const p = fil[3 * t + k]; if (!p) continue; const o = [], W = largeur(); for (let i = 0; i < p.length; i += 2) { const ax = gx[t] - p[i], ay = gy[t] - p[i + 1], l = hypot(ax, ay), w = min(W * r.entre(0.45, 1.5), 0.6 * l) / l; o.push(p[i] + ax * w, p[i + 1] + ay * w, creux()); } retraits[3 * t + k] = o; }
  const valable = t => {
    const a = T[3 * t], b = T[3 * t + 1], d = T[3 * t + 2]; if (!fil[3 * t] && !fil[3 * t + 1] && !fil[3 * t + 2]) return direct(rx(a), ry(a), rx(b), ry(b), rx(d), ry(d));
    for (let k = 0; k < 3; k++) {
      const u = T[3 * t + k], v = T[3 * t + (k + 1) % 3], p = fil[3 * t + k]; if (!p) { if (!direct(gx[t], gy[t], rx(u), ry(u), rx(v), ry(v))) return false; continue; }
      const o = retraits[3 * t + k], l = p.length, z = o.length;
      if (!direct(gx[t], gy[t], rx(u), ry(u), o[0], o[1]) || !direct(gx[t], gy[t], o[z - 3], o[z - 2], rx(v), ry(v))) return false;
      if ((RX[u] !== X[u] || RY[u] !== Y[u]) && !direct(X[u], Y[u], o[0], o[1], rx(u), ry(u))) return false;
      if ((RX[v] !== X[v] || RY[v] !== Y[v]) && !(direct(p[l - 2], p[l - 1], X[v], Y[v], rx(v), ry(v)) && direct(p[l - 2], p[l - 1], rx(v), ry(v), o[z - 3], o[z - 2]))) return false;
    }
    return true;
  };
  for (const t of mien) for (let k = 0; k < 3; k++) {
    const v = T[3 * t + k]; if (!deg[v] || bord[v] || vu[v]) continue; vu[v] = 1; bas[v] = creux();
    let ax = 0, ay = 0, l = 1e9; const miens = autour[v].filter(i => label[i] === lab); for (const i of miens) { const ux = gx[i] - X[v], uy = gy[i] - Y[v], d = hypot(ux, uy); ax += ux / d; ay += uy / d; l = min(l, d); }
    const d = hypot(ax, ay); if (d < 0.2) continue;
    for (let w = min(largeur(), 0.6 * l), i = 0; i < 4; i++, w *= 0.5) { RX[v] = X[v] + ax / d * w; RY[v] = Y[v] + ay / d * w; if (miens.every(valable)) break; RX[v] = X[v]; RY[v] = Y[v]; }
  }
  // dessus et dessous
  const plats = [];
  const sup = v => dessus[v] < 0 ? dessus[v] = sommet(RX[v], RY[v], haut, RX[v], RY[v], 1) : dessus[v], inf = v => dessous[v] < 0 ? dessous[v] = sommet(X[v], Y[v], -haut, X[v], Y[v], -1) : dessous[v];
  const long = [];
  for (const t of mien) {
    const a = T[3 * t], b = T[3 * t + 1], d = T[3 * t + 2];
    if (!fil[3 * t] && !fil[3 * t + 1] && !fil[3 * t + 2]) { ix['face'].push(sup(a), sup(b), sup(d)); ix.dos.push(inf(a), inf(d), inf(b)); plats.push(sup(a), sup(b), sup(d)); }
    else {
      const hc = sommet(gx[t], gy[t], haut, gx[t], gy[t], 1), bc = sommet(gx[t], gy[t], -haut, gx[t], gy[t], -1);
      for (let k = 0; k < 3; k++) {
        const u = T[3 * t + k], v = T[3 * t + (k + 1) % 3], p = fil[3 * t + k], o = retraits[3 * t + k]; let hu = sup(u), bu = inf(u);
        for (let i = 0, n = p ? p.length / 2 : 0; i <= n; i++) { const fin = i === n, hv = fin ? sup(v) : sommet(o[3 * i], o[3 * i + 1], haut, o[3 * i], o[3 * i + 1], 1), bv = fin ? inf(v) : sommet(p[2 * i], p[2 * i + 1], -haut, p[2 * i], p[2 * i + 1], -1); ix['face'].push(hc, hu, hv); plats.push(hc, hu, hv); ix.dos.push(bc, bv, bu); hu = hv; bu = bv; }
      }
    }
    for (let k = 0; k < 3; k++) {   // côtés
      const w = voisin[3 * t + k]; if (w >= 0 && label[w] === lab) continue;
      const u = T[3 * t + k], v = T[3 * t + (k + 1) % 3], p = fil[3 * t + k], o = retraits[3 * t + k], n = p ? p.length / 2 : 0;
      let ax = X[u], ay = Y[u], az = p ? haut - (bas[u]) : haut, jx = rx(u), jy = ry(u);
      for (let i = 0; i <= n; i++) {
        const fin = i === n, bx = fin ? X[v] : p[2 * i], by = fin ? Y[v] : p[2 * i + 1], bz = !p ? haut : haut - (fin ? bas[v] : o[3 * i + 2]), kx = fin ? rx(v) : o[3 * i], ky = fin ? ry(v) : o[3 * i + 1];
        facette('tranche', sommet(ax, ay, -haut, ax, 0), sommet(bx, by, -haut, bx, 0), sommet(bx, by, bz, bx, (bz + haut) / e), sommet(ax, ay, az, ax, (az + haut) / e));
        if (p) {
          const pa = az === haut, pb = bz === haut;   // au bord de la pièce la lèvre finit en pointe
          const S = (x, y, z) => sommet(x, y, z, x, y / 0.3);
          if (pa) facette('levre', S(ax, ay, az), S(bx, by, bz), S(kx, ky, haut), -1);
          else if (pb) facette('levre', S(ax, ay, az), S(bx, by, bz), S(jx, jy, haut), -1);
          else facette('levre', S(ax, ay, az), S(bx, by, bz), S(kx, ky, haut), S(jx, jy, haut));
        }
        ax = bx; ay = by; az = bz; jx = kx; jy = ky;
      }
      if (n >= 2) long.push(3 * t + k);
    }
  }
  // peau décollée qui se retrousse au bord, encore tenue par sa base
  if (long.length && r() < reglage.peau) {
    const id = r.parmi(long), t = id / 3 | 0, o = retraits[id], u = T[id], v = T[3 * t + (id % 3 + 1) % 3], lx = X[v] - X[u], ly = Y[v] - Y[u], l = hypot(lx, ly), ex = ly / l, ey = -lx / l, L = min(0.55 * l, levre * r.entre(1.4, 3.2)), tau = min(0.02, e * 0.3), base = [];
    for (let i = 0; i < min(o.length, 9); i += 3) base.push([o[i], o[i + 1]]);
    const n = base.length, pt = base.map(([x, y], i) => { const w = L * (n > 2 && (i === 0 || i === n - 1) ? r.entre(0.08, 0.35) : r.entre(0.6, 1.1)); return [[0, 0], [0.55, 0.22], [0.8, 0.68]].map(([d, z], j) => [x + ex * d * w, y + ey * d * w, haut + 0.003 + z * w, [0, 0.35, 0.9][j]]); });
    const S = (i, j, k) => { const q = pt[i][j], g = k ? 0 : tau; return sommet(q[0] + ex * g * q[3], q[1] + ey * g * q[3], q[2] + tau - g, q[0], q[1]); };   // k=1 dessus, k=0 dessous
    for (let i = 0; i + 1 < n; i++) for (let j = 0; j < 2; j++) { facette('face', S(i, j, 1), S(i, j + 1, 1), S(i + 1, j + 1, 1), S(i + 1, j, 1)); facette('levre', S(i, j, 0), S(i + 1, j, 0), S(i + 1, j + 1, 0), S(i, j + 1, 0)); }
    for (let i = 0; i + 1 < n; i++) { facette('levre', S(i, 2, 1), S(i, 2, 0), S(i + 1, 2, 0), S(i + 1, 2, 1)); facette('levre', S(i, 0, 0), S(i, 0, 1), S(i + 1, 0, 1), S(i + 1, 0, 0)); }
    for (let j = 0; j < 2; j++) { facette('levre', S(0, j, 0), S(0, j + 1, 0), S(0, j + 1, 1), S(0, j, 1)); facette('levre', S(n - 1, j, 1), S(n - 1, j + 1, 1), S(n - 1, j + 1, 0), S(n - 1, j, 0)); }
  }
  // un triangle trop mince peut basculer dans un pli serré : le pli s'ouvre un peu et le lambeau se refait
  if (essai < 5 && (bascule(ix.face) || bascule(ix.dos))) { const g = essai > 3 ? 0 : 0.6, G = { dx, dy, courbure: courbure * g, plis: plis.map(([s, a]) => [s, a * g]) }; return lambeau(M, f, lab, () => G, reglage, r, essai + 1); }
  // centre de masse à l'origine
  let mx = 0, my = 0, mz = 0, ma = 0;
  for (let i = 0; i < plats.length; i += 3) { const a = 3 * plats[i], b = 3 * plats[i + 1], d = 3 * plats[i + 2], w = hypot((P3[b + 1] - P3[a + 1]) * (P3[d + 2] - P3[a + 2]) - (P3[b + 2] - P3[a + 2]) * (P3[d + 1] - P3[a + 1]), (P3[b + 2] - P3[a + 2]) * (P3[d] - P3[a]) - (P3[b] - P3[a]) * (P3[d + 2] - P3[a + 2]), (P3[b] - P3[a]) * (P3[d + 1] - P3[a + 1]) - (P3[b + 1] - P3[a + 1]) * (P3[d] - P3[a])); ma += w; mx += w * (P3[a] + P3[b] + P3[d]) / 3; my += w * (P3[a + 1] + P3[b + 1] + P3[d + 1]) / 3; mz += w * (P3[a + 2] + P3[b + 2] + P3[d + 2]) / 3; }
  const g = [mx / ma, my / ma, mz / ma - haut];
  const sommets = new Float32Array(3 * nv), normales = new Float32Array(3 * nv), uv = new Float32Array(2 * nv);
  for (let i = 0; i < 3 * nv; i += 3) { sommets[i] = P3[i] - g[0]; sommets[i + 1] = P3[i + 1] - g[1]; sommets[i + 2] = P3[i + 2] - g[2]; normales[i] = N3[i]; normales[i + 1] = N3[i + 1]; normales[i + 2] = N3[i + 2]; }
  for (let i = 0; i < 2 * nv; i++) uv[i] = UV[i];
  const indices = new Uint16Array(ix.face.length + ix.dos.length + ix.tranche.length + ix.levre.length), groupes = []; let o = 0;
  for (const nom of GROUPES) { indices.set(ix[nom], o); groupes.push({ nom, debut: o, compte: ix[nom].length }); o += ix[nom].length; }
  const dessin = { sommets, normales, uv, indices, groupes, decor: [] };
  // papiers collés : découpés sur la couche du dessus (ou du dessous) qui reste
  for (const d of reglage.decor) {
    const face = d.face < 0 ? -1 : 1; if (face > 0 && pele) continue;
    const liste = face > 0 ? ix.face : ix.dos, debut = nv, id = [];
    for (let i = 0; i < liste.length; i += 3) for (const bout of d.bouts) {
      const p = rogner(bout, liste[i], liste[i + 1], liste[i + 2], face); if (p.length < 6) continue;
      const a = nv; for (let k = 0; k < p.length; k += 2) sommet(p[k], p[k + 1], face * (haut + 0.012), p[k], p[k + 1], face);
      for (let k = 2; k < p.length / 2; k++) face > 0 ? id.push(a, a + k - 1, a + k) : id.push(a, a + k, a + k - 1);
    }
    if (id.length) dessin.decor.push({ couleur: d.couleur, sommets: Float32Array.from({ length: 3 * (nv - debut) }, (_, i) => P3[3 * debut + i] - g[i % 3]), normales: Float32Array.from(N3.subarray(3 * debut, 3 * nv)), indices: Uint16Array.from(id, i => i - debut) });
  }
  const garde = []; for (const t of mien) for (let k = 3 * t; k < 3 * t + 3; k++) { const v = T[k]; if (vu[v] !== 2) { vu[v] = 2; garde.push(dessus[v], dessous[v]); } }   // les dents ne comptent pas pour l'enveloppe
  return { dessin, points: enveloppe(sommets, garde.length > 13 && garde), aire: A, centre: [cx, cy], g };
}
function bascule(l) {
  for (let i = 0; i < l.length; i += 3) {
    const a = 3 * l[i], b = 3 * l[i + 1], c = 3 * l[i + 2], ux = P3[b] - P3[a], uy = P3[b + 1] - P3[a + 1], uz = P3[b + 2] - P3[a + 2], vx = P3[c] - P3[a], vy = P3[c + 1] - P3[a + 1], vz = P3[c + 2] - P3[a + 2];
    if ((uy * vz - uz * vy) * (N3[a] + N3[b] + N3[c]) + (uz * vx - ux * vz) * (N3[a + 1] + N3[b + 1] + N3[c + 1]) + (ux * vy - uy * vx) * (N3[a + 2] + N3[b + 2] + N3[c + 2]) < 1e-7) return true;
  }
  return false;
}
/** Polygone convexe `c` limité à un triangle du brouillon (coordonnées à plat), sens direct. */
function rogner(c, i, j, k, sens) {
  const s = sens > 0 ? [i, j, k] : [i, k, j]; let p = c;
  for (let e = 0; e < 3 && p.length; e++) {
    const a = s[e], b = s[(e + 1) % 3], ax = UV[2 * a], ay = UV[2 * a + 1], ux = UV[2 * b] - ax, uy = UV[2 * b + 1] - ay, q = [], n = p.length;
    for (let m = 0; m < n; m += 2) {
      const x = p[m], y = p[m + 1], X = p[(m + 2) % n], Y = p[(m + 3) % n], d = ux * (y - ay) - uy * (x - ax), D = ux * (Y - ay) - uy * (X - ax);
      if (d >= 0) q.push(x, y); if (d * D < 0) { const t = d / (d - D); q.push(x + (X - x) * t, y + (Y - y) * t); }
    }
    p = q;
  }
  return p;
}
/** Contour quelconque en morceaux convexes (triangles s'il est creux). */
function convexes(c) {
  const p = aireDe(c) < 0 ? [...c].reverse() : [...c], tour = (a, b, d) => (b[0] - a[0]) * (d[1] - a[1]) - (b[1] - a[1]) * (d[0] - a[0]), bouts = [];
  if (p.every((b, i) => tour(p[(i + p.length - 1) % p.length], b, p[(i + 1) % p.length]) >= -1e-9)) return [p.flat()];
  while (p.length > 2) {
    const n = p.length; let i = p.findIndex((b, k) => { const a = p[(k + n - 1) % n], d = p[(k + 1) % n]; return tour(a, b, d) > 1e-12 && !p.some(q => q !== a && q !== b && q !== d && tour(a, b, q) >= 0 && tour(b, d, q) >= 0 && tour(d, a, q) >= 0); });
    if (i < 0) break; bouts.push([...p[(i + n - 1) % n], ...p[i], ...p[(i + 1) % n]]); p.splice(i, 1);
  }
  return bouts;
}

/** Seize points au plus, pris aux extrêmes de la forme : de quoi faire l'enveloppe du corps physique. */
function enveloppe(tout, garde) {
  let s = tout; if (garde) { s = new Float32Array(3 * garde.length); for (let i = 0, o = 0; i < garde.length; i++) for (let k = 0; k < 3; k++) s[o++] = tout[3 * garde[i] + k]; }
  const a = [1e9, 1e9, 1e9], b = [-1e9, -1e9, -1e9]; for (let i = 0; i < s.length; i++) { const k = i % 3; if (s[i] < a[k]) a[k] = s[i]; if (s[i] > b[k]) b[k] = s[i]; }
  const ex = 1 / max(b[0] - a[0], 1e-6), ey = 1 / max(b[1] - a[1], 1e-6), ez = 1 / max(b[2] - a[2], 1e-6), pris = [];
  for (let d = 0; d < 16; d++) {
    const t = (d % 7) * 2 * PI / 7 + (d < 7 ? 0 : 0.45), x = d > 13 ? 0 : cos(t) * ex, y = d > 13 ? 0 : sin(t) * ey, z = (d > 13 ? (d === 14 ? 1 : -1) : d < 7 ? 0.45 : -0.45) * ez; let m = 0, v = -1e9;
    for (let i = 0; i < s.length; i += 3) { const q = s[i] * x + s[i + 1] * y + s[i + 2] * z; if (q > v) { v = q; m = i; } }
    if (!pris.some(q => abs(q[0] - s[m]) + abs(q[1] - s[m + 1]) + abs(q[2] - s[m + 2]) < 1e-4)) pris.push([s[m], s[m + 1], s[m + 2]]);
  }
  return pris;
}

/** Déchire une pièce. `p` et `n` (point et sens du coup) sont dans le repère où la pièce est posée ; les éclats aussi.
    `energie` de 1 à 100, `finesse` règle le nombre de dents, `parts` limite le nombre de lambeaux. */
export function dechirer(piece, { p, n, energie = 20, graine = 1, finesse = 1, parts: auPlus = 9 } = {}) {
  const r = hasard(`${piece.id}:${graine}`), F = feuilles(piece), aires = F.map(aireFeuille), total = aires.reduce((a, b) => a + b, 0), kg = masse(piece);
  const q0 = piece.q ?? QI, p0 = piece.p ?? [0, 0, 0], inv = conj(q0), local = p ? tourner(inv, [p[0] - p0[0], p[1] - p0[1], p[2] - p0[2]]) : null, nl = n ? tourner(inv, n) : null;
  const fort = borne(energie / 60, 0.15, 1), mince = piece.matiere === 'papier' || piece.matiere === 'soie', nb = borne(Math.round(3 + energie / 17 + Math.log2(max(total, 0.5)) * 0.45 + r.entre(-1, 1)), Math.min(3, auPlus), auPlus), eclats = [];
  const volume = F.reduce((a, f, i) => a + aires[i] * f.e, 0), decor = (piece.decor ?? []).map(d => ({ ...d, bouts: convexes(d.contour) }));
  F.forEach((f, rang) => {
    const ceint = f.courbure || f.plis.length, parts = F.length === 1 ? nb : rang ? 1 : max(3, nb - 2), h = borne(sqrt(aires[rang] / (parts * 3.7)), 0.12, 1.5);
    const boite = f.contour.reduce((b, c) => [min(b[0], c[0]), min(b[1], c[1]), max(b[2], c[0]), max(b[3], c[1])], [1e9, 1e9, -1e9, -1e9]);
    const v = local ? f.viser(local) : [r.entre(boite[0], boite[2]), r.entre(boite[1], boite[3])], vise = [borne(v[0], boite[0], boite[2]), borne(v[1], boite[1], boite[3])];
    const M = partager(mailler(f, h, r), parts, vise, h, r), cote = sqrt(aires[rang] / parts); denteler(M, borne(cote * 0.2, 0.12, 0.5) / finesse, borne(cote * 0.11, 0.02, 0.17), r);
    const pousse = nl ? Math.sign(f.sens(nl)) || 1 : r() < 0.5 ? 1 : -1, premier = eclats.length;
    for (let k = 0; k < M.n; k++) {
      const forme = (cx, cy, A) => {
        const L = sqrt(A), pres = 1 / (1 + hypot(cx - vise[0], cy - vise[1]) / cote);
        if (ceint) { const o = 1 - 0.55 * r() * (0.3 + fort); return { dx: 1, dy: 0, plis: f.plis.map(([s, a]) => [s - cx, a * o]), courbure: f.courbure * o }; }
        const biais = r() < 0.22 ? PI / 2 + r.entre(-0.3, 0.3) : r.entre(-0.5, 0.5), sens = r() < 0.78 ? -pousse : pousse, tour = (mince ? 1.5 : 0.75) * (0.25 + r() ** 1.3) * (0.35 + 0.65 * fort) * (0.6 + 0.8 * pres);
        const plie = r() < (mince ? 0.25 : 0.5) * (0.5 + 0.5 * fort);
        return { dx: cos(biais), dy: sin(biais), courbure: sens * tour * (plie ? 0.45 : 1) / max(L * 1.2, 4 * f.e), plis: plie ? [[r.entre(-0.22, 0.22) * L, sens * r.entre(0.3, 1.15) * (0.4 + 0.6 * fort)]] : [] };
      };
      const reglage = { levre: borne(cote * 0.07, 0.02, 0.15) * (mince ? 0.6 : 1), pele: !mince && r() < 0.13, peau: mince ? 0 : 0.2, decor }, l = lambeau(M, f, k, forme, reglage, r), pose = f.pose(l.centre[0], l.centre[1]), q = qmul(q0, pose.q);
      eclats.push({ id: `${piece.id}~${eclats.length}`, p: plus(plus(p0, tourner(q0, pose.p)), tourner(q, l.g)), q, points: l.points, ...l.dessin, masse: kg * l.aire * f.e / volume, aire: l.aire, couleur: piece.couleur, matiere: piece.matiere, epaisseur: f.e, pele: reglage.pele, attache: null, graine: r.entier(1, 1e9) });
    }
    // languette : deux lambeaux voisins restent parfois tenus par leur plus courte déchirure
    if (M.n > 1 && r() < 0.6 - 0.45 * fort) {
      const paires = new Map(); for (let t = 0; t < M.nt; t++) for (let e = 0; e < 3; e++) { const w = M.voisin[3 * t + e]; if (w <= t || M.label[w] === M.label[t]) continue; const a = M.T[3 * t + e], b = M.T[3 * t + (e + 1) % 3], i = min(M.label[t], M.label[w]) * 16 + max(M.label[t], M.label[w]), o = paires.get(i) ?? [0, 0, 0]; o[0] += hypot(M.X[a] - M.X[b], M.Y[a] - M.Y[b]); o[1] = (M.X[a] + M.X[b]) / 2; o[2] = (M.Y[a] + M.Y[b]) / 2; paires.set(i, o); }
      const [i, o] = [...paires].reduce((a, b) => b[1][0] < a[1][0] ? b : a), e = eclats[premier + (i & 15)];
      e.attache = { avec: eclats[premier + (i >> 4)].id, p: plus(p0, tourner(q0, f.pose(o[1], o[2]).p)), force: Math.round(900 * f.e * min(o[0], 1.5)) };
    }
  });
  return eclats;
}

/** Froisse un éclat : plis francs et bosses, `force` de 0 à 1. Rend un nouvel éclat de même masse. */
export function froisser(eclat, force = 0.5) {
  force = borne(force, 0, 1); const r = hasard((eclat.graine ?? 1) ^ 0x5f3a), L = sqrt(eclat.aire), ondes = [];
  for (let i = 0; i < 4; i++) { const a = i * 0.9 + r.entre(-0.5, 0.5), f = (0.9 + 0.55 * i) / L; ondes.push([cos(a) * f, sin(a) * f, r() * 2, force * L * 0.17 / (1 + 0.6 * i)]); }
  const serre = 1 - 0.14 * force, creux = (x, y) => { let z = 0; for (const [a, b, c, h] of ondes) { const t = a * x + b * y + c, u = t - 2 * Math.floor(t / 2); z += h * (abs(u - 1) - 0.5); } return z; }, z0 = creux(0, 0);
  const bouger = s => { const o = new Float32Array(s.length); for (let i = 0; i < s.length; i += 3) { o[i] = s[i] * serre; o[i + 1] = s[i + 1] * serre; o[i + 2] = s[i + 2] + creux(s[i], s[i + 1]) - z0; } return o; };
  const facettes = ({ sommets, indices, uv }) => {   // chaque pli garde son arête vive
    const s = bouger(sommets), n = indices.length, S = new Float32Array(3 * n), N = new Float32Array(3 * n), U = uv && new Float32Array(2 * n), I = new Uint16Array(n);
    for (let i = 0; i < n; i += 3) {
      for (let k = 0; k < 3; k++) { const a = indices[i + k], b = i + k; I[b] = b; S[3 * b] = s[3 * a]; S[3 * b + 1] = s[3 * a + 1]; S[3 * b + 2] = s[3 * a + 2]; if (U) { U[2 * b] = uv[2 * a]; U[2 * b + 1] = uv[2 * a + 1]; } }
      const o = 3 * i, ax = S[o + 3] - S[o], ay = S[o + 4] - S[o + 1], az = S[o + 5] - S[o + 2], bx = S[o + 6] - S[o], by = S[o + 7] - S[o + 1], bz = S[o + 8] - S[o + 2], x = ay * bz - az * by, y = az * bx - ax * bz, z = ax * by - ay * bx, l = hypot(x, y, z) || 1;
      for (let k = 0; k < 9; k += 3) { N[o + k] = x / l; N[o + k + 1] = y / l; N[o + k + 2] = z / l; }
    }
    return { sommets: S, normales: N, indices: I, ...(U && { uv: U }) };
  };
  const d = facettes(eclat);
  return { ...eclat, ...d, decor: eclat.decor.map(x => ({ couleur: x.couleur, ...facettes(x) })), points: enveloppe(d.sommets) };
}
