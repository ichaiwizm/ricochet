/* Le sol de la ville : feuilles de carton empilées selon les courbes de niveau, chaussées, trottoirs, quai, et les cratères.

   construire(opts, contexte) → { objet, avancer(dt,t), collisions, creuser({p, rayon, profondeur?, dir?}) → bool, hauteur(x,z), remettre() }
   contexte.ville (ou opts.graine) donne le plan. Avec contexte.monde, le sol pose et refait lui-même ses collisions et
   `collisions` est vide ; sans lui, `collisions` rend les def[] à poser. Sur `remise`, le sol redevient intact :
   appeler `remettre()` après un monde.vider() qui viendrait ensuite.
   Trois maillages : le sol, dont on retranche les trous, les éclats de cette découpe, et les cratères avec leurs lambeaux. */
import * as THREE from 'three';
import { COULEURS, hasard } from '../socle/commun.js';
import { commune, numero } from '../style/matiere.js';
import { plan, sur, FEUILLE, CHAUSSEE, DALLE } from './plan.js';

const { min, max, sin, cos, PI, hypot, floor, ceil } = Math, DALLAGE = 12, FOND = -3.5, CRATERES = 40, RESERVE = 30000;
const C = Object.fromEntries(Object.entries(COULEURS).map(([n, v]) => [n, new THREE.Color(v)])), melange = (a, b, t) => C[a].clone().lerp(C[b], t);
const NOIR = C.kraft, FACE = { carton: numero('carton'), papier: numero('papier'), ondule: numero('ondule'), kraft: numero('kraft'), nu: numero('kraft-ondule'), dechiree: numero('dechiree') };
const CHANT = { ondule: numero('tranche-ondule'), carton: numero('tranche-carton'), papier: numero('tranche-papier') };
const CHAMPS = { position: 3, normal: 3, uv: 2, color: 3, couche: 2 };

/** Triangles à plat, rangés dans des tableaux fixes. Un sommet = { x, y, z, u, v }. */
function tas(capacite) {
  const A = Object.fromEntries(Object.entries(CHAMPS).map(([n, k]) => [n, new Float32Array(capacite * 3 * k)]));
  const T = { A, n: 0, capacite, sommet(i, a, nx, ny, nz, c, couche, dechire) {
      const j = i * 3, k = i * 2, p = A.position, n = A.normal, t = A.color; p[j] = a.x; p[j + 1] = a.y; p[j + 2] = a.z; n[j] = nx; n[j + 1] = ny; n[j + 2] = nz; t[j] = c.r; t[j + 1] = c.g; t[j + 2] = c.b;
      A.uv[k] = a.u; A.uv[k + 1] = a.v; A.couche[k] = couche; A.couche[k + 1] = dechire;
    },
    triangle(a, b, c, couleur, couche, dechire = 0) {
      if (T.n >= capacite) return -1; const ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z; let nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx; const l = hypot(nx, ny, nz); if (l < 1e-9) return -1; nx /= l; ny /= l; nz /= l;
      const i = T.n++ * 3, d = typeof dechire !== 'number';
      T.sommet(i, a, nx, ny, nz, couleur, couche, d ? dechire[0] : dechire); T.sommet(i + 1, b, nx, ny, nz, couleur, couche, d ? dechire[1] : dechire); T.sommet(i + 2, c, nx, ny, nz, couleur, couche, d ? dechire[2] : dechire); return T.n - 1;
    },
    geometrie() { const g = new THREE.BufferGeometry(); for (const [n, k] of Object.entries(CHAMPS)) g.setAttribute(n, new THREE.BufferAttribute(A[n], k)); g.setDrawRange(0, T.n * 3); return g; } };
  return T;
}
const plat = (x, y, z) => ({ x, y, z, u: x, v: z });

/** Coupe un polygone là où la valeur n° k devient négative. L'arête neuve reçoit `bord`. */
function couper(P, k, seuil, sens, bord) {
  const R = []; for (let i = 0; i < P.length; i++) {
    const a = P[i], b = P[(i + 1) % P.length], da = (a.f[k] - seuil) * sens, db = (b.f[k] - seuil) * sens;
    if (da >= 0) R.push(a);
    if (da >= 0 !== db >= 0) { const t = da / (da - db); R.push({ x: a.x + (b.x - a.x) * t, z: a.z + (b.z - a.z) * t, f: a.f.map((v, j) => v + (b.f[j] - v) * t), e: da >= 0 ? bord : a.e }); }
  }
  return R;
}

/* ---------- Les couleurs des îlots : un papier par quartier ---------- */
const SEMIS = [[-54, -23, 'quai'], [-3, -32, 'quai'], [50, -45, 'quai'], [-20, -4, 'vieille'], [-34, -6, 'vieille'], [-56, 2, 'gare'], [-10, 24, 'jardin'], [20, 6, 'centre'], [14, -22, 'centre'], [42, 8, 'pente'], [62, 10, 'haut'], [70, -20, 'colline'], [30, 40, 'sud']];
const TEINTES = {
  quai: melange('gris', 'blanc', 0.45), vieille: melange('kraftClair', 'creme', 0.35), gare: melange('kraftClair', 'vert', 0.28), jardin: melange('vert', 'creme', 0.15), centre: melange('creme', 'kraftClair', 0.3),
  pente: melange('vert', 'jaune', 0.28), haut: melange('vert', 'jaune', 0.12), colline: melange('vert', 'vertFonce', 0.3), sud: melange('vert', 'vertFonce', 0.5), loin: melange('vertFonce', 'turquoise', 0.25),
  route: C.bitume, dalle: melange('blanc', 'gris', 0.28), marque: melange('blanc', 'creme', 0.3), bordure: melange('blanc', 'gris', 0.1),
};

export function construire(opts = {}, contexte = {}) {
  const V = contexte.ville?.feuille ? contexte.ville : plan(opts.graine ?? contexte.ville?.graine ?? 1), { bus, monde } = contexte;
  const pas = opts.pas ?? 1, X0 = -100, Z0 = -62, nx = 200 / pas, nz = 134 / pas, L = nx + 1, N = L * (nz + 1);
  const [D, T, S, F, H] = Array.from({ length: 5 }, () => new Float32Array(N));
  for (let j = 0, o = 0; j <= nz; j++) for (let i = 0; i <= nx; i++, o++) {
    const x = X0 + i * pas, z = Z0 + j * pas, bout = min(i, nx - i, nz - j) * pas - 0.5;
    D[o] = V.rue(x, z); T[o] = V.pave(x, z, D[o]); S[o] = min(z > -5 ? 20 : V.terre(x, z), bout); H[o] = T[o] < 1.6 ? V.chaussee(x, z) : 0; F[o] = S[o] > -2 && T[o] > -1.6 ? max(0.02, V.feuille(x, z, T[o])) : 0.02;
  }
  // îlots : tout ce qui se touche sans traverser une rue prend le même papier
  const ilot = new Int8Array(N).fill(-1), noms = SEMIS.map(s => s[2]).concat('loin');
  SEMIS.forEach(([x, z], n) => { const p = [Math.round((z - Z0) / pas) * L + Math.round((x - X0) / pas)]; while (p.length) { const o = p.pop(); if (o < 0 || o >= N || ilot[o] >= 0 || T[o] <= 0 || S[o] <= 0) continue; ilot[o] = n; if (o % L) p.push(o - 1); if (o % L < nx) p.push(o + 1); p.push(o - L, o + L); } });
  const nuances = new Map();
  function papier(n, k) { const c = n * 100 + k; let t = nuances.get(c); if (!t) nuances.set(c, t = (k > 2 && /gare|vieille|centre/.test(noms[n]) ? TEINTES.colline : TEINTES[noms[n]]).clone().lerp(C.creme, [0, 0.1, 0.03, 0.15][k % 4]).lerp(C.vertFonce, k > 1 ? min(0.35, k * 0.016) : 0)); return t; }
  const couleurSol = (x, z) => { if (V.rue(x, z) < 0) return TEINTES.route; if (V.pave(x, z) < 0) return TEINTES.dalle; const o = Math.round((z - Z0) / pas) * L + Math.round((x - X0) / pas), n = max(...[0, 1, -1, L, -L, L + 1, L - 1, 1 - L, -1 - L].map(q => ilot[o + q] ?? -1)); return papier(n < 0 ? noms.length - 1 : n, floor(V.hauteur(x, z) / FEUILLE)); };

  /* ---------- Découpe ---------- */
  const G = tas(opts.capacite ?? 150000);
  const eventail = (P, y, c, couche) => { for (let i = 2; i < P.length; i++) G.triangle(plat(P[0].x, y(P[0]), P[0].z), plat(P[i - 1].x, y(P[i - 1]), P[i - 1].z), plat(P[i].x, y(P[i]), P[i].z), c, couche); };
  function mur(a, b, ya, yb, bas, chant, c0 = NOIR) { // la tranche, sous une arête
    const l = hypot(b.x - a.x, b.z - a.z); if (l < 1e-4) return; const tx = (b.x - a.x) / l, tz = (b.z - a.z) / l, u = a.x * tx + a.z * tz, v = bas / FEUILLE, m = max(1, Math.round(v));
    const A = { x: a.x, y: ya, z: a.z, u, v: m }, B = { x: b.x, y: yb, z: b.z, u: u + l, v: m }, c = { x: b.x, y: yb - bas, z: b.z, u: u + l, v: 0 }, d = { x: a.x, y: ya - bas, z: a.z, u, v: 0 };
    G.triangle(A, d, c, c0, chant); G.triangle(A, c, B, c0, chant);
  }
  const murs = (P, faire) => P.forEach((a, i) => { if (a.e) faire(a, P[(i + 1) % P.length], a.e); });
  // Un carreau entier et plat rejoint la bande de ses voisins, puis les bandes pareilles s'empilent, sans sortir de leur DALLAGE
  let lot = null; const empiles = new Map();
  const etaler = b => { const x = X0 + b.i * pas, z = Z0 + b.j * pas, l = b.n * pas, p = b.m * pas; eventail([[x, z], [x, z + p], [x + l, z + p], [x + l, z]].map(([a, q]) => ({ x: a, z: q })), () => b.y, b.c, b.couche); };
  const finir = () => { if (!lot) return; const b = lot, a = empiles.get(b.i); lot = null; if (a && a.j + a.m === b.j && a.n === b.n && a.y === b.y && a.c === b.c && b.j % DALLAGE) a.m++; else { if (a) etaler(a); empiles.set(b.i, b); } };
  const etendre = (i, j, y, c, couche) => { if (lot && lot.y === y && lot.c === c && i === lot.i + lot.n && i % DALLAGE) lot.n++; else { finir(); lot = { i, j, n: 1, m: 1, y, c, couche }; } };
  for (let j = 0; j < nz; j++) {
    for (let i = 0; i < nx; i++) {
      const o = [j * L + i, (j + 1) * L + i, (j + 1) * L + i + 1, j * L + i + 1], mx = f => max(f[o[0]], f[o[1]], f[o[2]], f[o[3]]), mi = f => min(f[o[0]], f[o[1]], f[o[2]], f[o[3]]);
      const sMax = mx(S); if (sMax <= 0) { finir(); continue; }
      const x = X0 + i * pas, z = Z0 + j * pas, carre = [[x, z], [x, z + pas], [x + pas, z + pas], [x + pas, z]].map(([a, b], n) => ({ x: a, z: b, f: [D[o[n]], T[o[n]], S[o[n]], F[o[n]], H[o[n]]], e: 0 }));
      const sMin = mi(S), tMax = mx(T), tMin = mi(T), dMin = mi(D), terrain = sMin < 0 ? couper(carre, 2, 0, 1, 'quai') : carre;
      if (tMax > 0) {
        const k0 = floor(mi(F) / FEUILLE), k1 = floor(mx(F) / FEUILLE), n = max(...o.map(q => ilot[q])), teinte = n < 0 ? noms.length - 1 : n;
        const fond = tMin < 0 ? couper(terrain, 1, 0, 1, 'dalle') : terrain;
        if (fond === carre && k0 === k1) { etendre(i, j, k0 * FEUILLE, papier(teinte, k0), FACE.carton); }
        else {
          finir(); const lointain = x > 72 || x < -66 || z > 52; // les collines du fond : feuilles teintées dans la masse, tranche pâle
          for (let k = k0; k <= k1; k++) {
            const P = k > k0 ? couper(fond, 3, k * FEUILLE, 1, 'feuille') : fond, y = k * FEUILLE; if (P.length < 3) continue; eventail(P, () => y, papier(teinte, k), FACE.carton);
            murs(P, (a, b, e) => { if (e === 'quai' ? k === k0 : true) mur(a, b, y, y, e === 'quai' ? y - FOND : e === 'feuille' ? FEUILLE : 1.6, lointain ? CHANT.papier : CHANT.ondule, lointain ? papier(teinte, k) : NOIR); });
          }
        }
        if (sMin < 0.55 && Math.abs(x) < 97 && z < 0) { const P = couper(terrain, 2, 0.55, -1, 'bordure'); if (P.length > 2) { const y = k0 * FEUILLE + 0.1; eventail(P, () => y, TEINTES.bordure, FACE.papier); murs(P, (a, b) => mur(a, b, y, y, 0.1, CHANT.carton)); } }
      } else { // en pleine chaussée ou en plein trottoir, là où la rue est plate
        const plate = terrain === carre && mx(H) - mi(H) < 1e-5, y = Math.round(mi(H) * 1e5) / 1e5;
        if (plate && mx(D) <= 0) { etendre(i, j, y + CHAUSSEE, TEINTES.route, FACE.papier); continue; }
        if (plate && dMin >= 0) { etendre(i, j, y + DALLE, TEINTES.dalle, FACE.carton); continue; }
        finir();
      }
      if (tMin < 0) { // le trottoir, tenu entre la chaussée et la parcelle
        const P = couper(couper(terrain, 1, 0, -1, 'dehors'), 0, 0, 1, 'caniveau'), y = a => a.f[4] + DALLE; if (P.length > 2) { eventail(P, y, TEINTES.dalle, FACE.carton); murs(P, (a, b, e) => mur(a, b, y(a), y(b), e === 'caniveau' ? 0.2 : e === 'quai' ? 3 : 1.6, e === 'caniveau' ? CHANT.carton : CHANT.ondule)); }
      }
      if (dMin < 0) { const P = couper(terrain, 0, 0, -1, 0), y = a => a.f[4] + CHAUSSEE; if (P.length > 2) { eventail(P, y, TEINTES.route, FACE.papier); murs(P, (a, b, e) => e === 'quai' && mur(a, b, y(a), y(b), 3, CHANT.ondule)); } }
    }
    finir();
  }
  for (const b of empiles.values()) etaler(b);
  const marques = G.n;

  /* ---------- Papiers collés : passages, tirets, rose de la place ---------- */
  const r = hasard('marques ' + V.graine), colle = (pts, c, haut, h) => { const P = pts.map(([x, z]) => ({ x, z })); let s = 0; P.forEach((a, i) => { const b = P[(i + 1) % P.length]; s += a.x * b.z - b.x * a.z; }); if (s > 0) P.reverse(); const y = a => h(a.x, a.z) + haut; eventail(P, y, c, FACE.papier); P.forEach((a, i) => { const b = P[(i + 1) % P.length]; mur(a, b, y(a), y(b), 0.02, CHANT.papier); }); };
  const route = (x, z) => V.chaussee(x, z) + CHAUSSEE, dalle = (x, z) => V.chaussee(x, z) + DALLE, j = () => r.entre(-0.035, 0.035);
  const bande = (m, a, l, le, c) => { // l le long de la rue, le en travers, a écart à l'axe
    const q = [[-l, a - le], [l, a - le], [l, a + le], [-l, a + le]].map(([s, e]) => [m.x + m.tx * (s + j()) + m.dx * (e + j()), m.z + m.tz * (s + j()) + m.dz * (e + j())]);
    if (q.every(([x, z]) => V.rue(x, z) < -0.05)) colle(q, c, 0.022, route);
  };
  for (const v of V.voies) {
    const autres = V.voies.filter(w => w !== v), ecart = (x, z) => { let d = 99; for (const w of autres) for (const p of w.points) d = min(d, hypot(p[0] - x, p[1] - z) - w.large / 2); return d; };
    let dedans = true, dernier = -20;
    for (let s = 0.5; s < v.longueur; s += 0.5) {
      const m = sur(v, s); if (Math.abs(m.x) > 88 || m.z > 64) continue; const d = ecart(m.x, m.z), libre = d > 2.6;
      const passage = s0 => { if (v.large < 4 || s0 - dernier < 9) return; dernier = s0; const p = sur(v, s0), n = Math.round(v.large / 0.92); for (let i = 0; i < n; i++) bande(p, (i - (n - 1) / 2) * 0.92, 0.95, 0.25, TEINTES.marque); };
      if (libre && dedans && s > 1) passage(s + 0.6); else if (!libre && !dedans) passage(s - 1.4);
      if (libre && d > 5.2 && v.large >= 5 && s % 3 === 0 && s - dernier > 3) bande(m, 0, 0.65, 0.08, TEINTES.marque);
      dedans = !libre;
    }
    for (let s = 14; s < v.longueur - 14; s += 1) { const m = sur(v, s); if (v.large >= 5 && Math.abs(m.x) < 60 && s - dernier > 24 && ecart(m.x, m.z) > 9) { dernier = s; const n = Math.round(v.large / 0.92); for (let i = 0; i < n; i++) bande(m, (i - (n - 1) / 2) * 0.92, 0.95, 0.25, TEINTES.marque); } }
  }
  { const [px, , pz] = V.places.place.p, rond = (q, n, a0 = 0) => Array.from({ length: n }, (_, i) => { const a = a0 + i / n * 2 * PI, k = typeof q === 'function' ? q(i) : q; return [px + cos(a) * k, pz + sin(a) * k]; }); // étoile découpée, lisible du toit
    colle(rond(5.2, 30), TEINTES.vieille, 0.03, dalle); colle(rond(4.7, 30), C.creme, 0.055, dalle);
    for (let i = 0; i < 16; i++) { const a = i / 16 * 2 * PI + 0.3, l = i % 2 ? 2.7 : 4.3, e = 0.2, p = q => [px + cos(q[0]) * q[1], pz + sin(q[0]) * q[1]]; colle([[px, pz], p([a - e, l * 0.36]), p([a, l])], i % 2 ? C.jaune : C.corail, 0.08, dalle); colle([[px, pz], p([a, l]), p([a + e, l * 0.36])], i % 2 ? C.orange : C.rouge, 0.08, dalle); }
  }

  /* ---------- Carreaux : pour retrouver vite un triangle, et pour les collisions ---------- */
  /* Quatre rangs. Un relevé d'ombre ne dessine que les dos : les tranches à contre-jour suffisent au soleil. Puis les autres tranches,
     les dessus en hauteur, seuls utiles à la vue de haut, et le reste. */
  const COTE_SOLEIL = new THREE.Vector3(-0.53, 0.58, 0.62).normalize(); // celui de style/ciel.js ; sous un autre soleil, toutes les tranches portent ombre
  const base = G.n, [dos, tranches, hauts] = (() => {
    const A = G.A, CADRE = [66, 56]; // au-delà, le relevé du dessus de style/ciel.js ne voit plus rien
    const rang = t => { const i = t * 9; if (t >= marques) return 3; if (Math.abs(A.normal[i + 1]) < 0.5) return A.normal[i] * COTE_SOLEIL.x + A.normal[i + 1] * COTE_SOLEIL.y + A.normal[i + 2] * COTE_SOLEIL.z < 0.02 ? 0 : 1; return bout(i + 1, max) > 0.3 && bout(i, max) > -CADRE[0] && bout(i, min) < CADRE[0] && bout(i + 2, min) < CADRE[1] ? 2 : 3; };
    const bout = (i, f) => f(A.position[i], A.position[i + 3], A.position[i + 6]), files = [[], [], [], []]; for (let t = 0; t < base; t++) files[rang(t)].push(t);
    const ordre = files.flat(); for (const [n, k] of Object.entries(CHAMPS)) { const w = k * 3, v = A[n].slice(0, base * w); ordre.forEach((t, i) => A[n].set(v.subarray(t * w, (t + 1) * w), i * w)); }
    return [files[0].length, files[0].length + files[1].length, files[2].length];
  })();
  const intact = G.A.position.slice(0, base * 9), LC = ceil(200 / DALLAGE), carreaux = new Map(), P = G.A.position;
  const rangC = (x, z) => floor((z - Z0) / DALLAGE) * LC + floor((x - X0) / DALLAGE);
  const ranger = t => { const i = t * 9, c = rangC((P[i] + P[i + 3] + P[i + 6]) / 3, (P[i + 2] + P[i + 5] + P[i + 8]) / 3); (carreaux.get(c) ?? carreaux.set(c, { t: [], n: 0, corps: null, sale: false }).get(c)).t.push(t); };
  for (let t = 0; t < base; t++) ranger(t); for (const c of carreaux.values()) c.n = c.t.length;
  function coque(lire, liste) { // sommets soudés
    const vus = new Map(), sommets = [], indices = []; for (const t of liste) { const f = []; for (let k = 0; k < 3; k++) { const i = t * 9 + k * 3, x = lire[i], y = lire[i + 1], z = lire[i + 2], q = (Math.round((x + 128) * 128) * 32768 + Math.round((z + 128) * 128)) * 8192 + Math.round((y + 16) * 128); let n = vus.get(q); if (n === undefined) { vus.set(q, n = sommets.length); sommets.push([x, y, z]); } f.push(n); } if (f[0] !== f[1] && f[1] !== f[2] && f[0] !== f[2]) indices.push(...f); }
    return indices.length ? { sommets, indices, p: [0, 0, 0], q: [0, 0, 0, 1], matiere: 'carton', donnee: { sol: true } } : null;
  }

  /* ---------- Cratères ---------- */
  const TRI = 1100, K = tas(CRATERES * TRI), trous = [], sales = [];
  for (const n of Object.keys(CHAMPS)) if (n !== 'position') { const k = CHAMPS[n], t = new Float32Array((base + RESERVE) * 3 * k); t.set(G.A[n].subarray(0, base * 3 * k)); G.A[n] = t; }
  const objet = new THREE.Group(); objet.name = 'sol'; const gP = new Float32Array((base + RESERVE) * 9); gP.set(intact); G.A.position = gP; G.capacite = base + RESERVE;
  return finirSol();

  function finirSol() {
    const A = G.A, geo = new THREE.BufferGeometry(), geoK = K.geometrie(), M = commune({ sommets: true }), MK = commune({ sommets: true });
    for (const [n, k] of Object.entries(CHAMPS)) geo.setAttribute(n, new THREE.BufferAttribute(A[n], k));
    geo.setDrawRange(0, base * 3); geo.boundingSphere = new THREE.Sphere(new THREE.Vector3(0, 0, 5), 130); geoK.boundingSphere = geo.boundingSphere;
    // Les éclats de découpe partagent les tableaux du sol, mais se dessinent à part : ils gardent leur ombre entière.
    const geoE = new THREE.BufferGeometry(); for (const n of Object.keys(CHAMPS)) geoE.setAttribute(n, geo.attributes[n]); geoE.boundingSphere = geo.boundingSphere; geoE.setDrawRange(base * 3, 0);
    const sol = new THREE.Mesh(geo, M), eclats = new THREE.Mesh(geoE, M), restes = new THREE.Mesh(geoK, MK); eclats.visible = false;
    const axe = new THREE.Vector3();
    sol.onBeforeShadow = (_r, _o, _c, vue) => { if (vue.name === 'dessus') geo.setDrawRange(tranches * 3, hauts * 3); else geo.setDrawRange(0, 3 * (axe.setFromMatrixColumn(vue.matrixWorld, 2).dot(COTE_SOLEIL) > 0.9999 ? dos : tranches)); };
    sol.onAfterShadow = () => geo.setDrawRange(0, base * 3);
    for (const m of [sol, eclats, restes]) { m.castShadow = m.receiveShadow = true; m.matrixAutoUpdate = false; objet.add(m); } restes.visible = false;
    let fin = base; const pos = A.position, touche = (attr, de, n) => { attr.addUpdateRange(de, n); attr.needsUpdate = true; };
    const vide = t => { const i = t * 9; for (let k = 3; k < 9; k += 3) { pos[i + k] = pos[i]; pos[i + k + 1] = pos[i + 1]; pos[i + k + 2] = pos[i + 2]; } touche(geo.attributes.position, i, 9); };
    const estNul = t => { const i = t * 9; return pos[i] === pos[i + 3] && pos[i] === pos[i + 6] && pos[i + 2] === pos[i + 5] && pos[i + 2] === pos[i + 8]; };
    const defDe = c => coque(pos, c.t.filter(t => !estNul(t))), refaire = c => { if (c.corps) monde.retirer(c.corps); const d = defDe(c); c.corps = d ? monde.statique(d) : null; c.sale = false; };
    const cles = Object.entries(CHAMPS);

    /** Retranche du sol un polygone convexe (vu de dessus), entre deux hauteurs. */
    function retrancher(bord, cx, cz, R, bas, haut) {
      const n = bord.length, debut = fin;
      for (let a = floor((cx - R - X0) / DALLAGE) - 1; a <= (cx + R - X0) / DALLAGE + 1; a++) for (let b = floor((cz - R - Z0) / DALLAGE) - 1; b <= (cz + R - Z0) / DALLAGE + 1; b++) {
        const c = carreaux.get(b * LC + a); if (!c) continue;
        for (let q = 0, m = c.t.length; q < m; q++) {
          const t = c.t[q], i = t * 9, x = [pos[i], pos[i + 3], pos[i + 6]], z = [pos[i + 2], pos[i + 5], pos[i + 8]];
          if (min(...x) > cx + R || max(...x) < cx - R || min(...z) > cz + R || max(...z) < cz - R || estNul(t)) continue;
          if (max(pos[i + 1], pos[i + 4], pos[i + 7]) < bas || min(pos[i + 1], pos[i + 4], pos[i + 7]) > haut) continue;
          let loin = false; for (let e = 0; e < n && !loin; e++) { const [ax, az] = bord[e], [bx, bz] = bord[(e + 1) % n]; loin = true; for (let k = 0; k < 3; k++) if ((bx - ax) * (z[k] - az) - (bz - az) * (x[k] - ax) > 0) { loin = false; break; } }
          if (loin) continue;
          let dedans = [0, 1, 2].map(k => cles.flatMap(([nom, w]) => Array.from(A[nom].subarray((t * 3 + k) * w, (t * 3 + k + 1) * w)))); const dehors = [];
          for (let e = 0; e < n && dedans.length > 2; e++) {
            const [ax, az] = bord[e], [bx, bz] = bord[(e + 1) % n], f = s => (bx - ax) * (s[2] - az) - (bz - az) * (s[0] - ax), I = [], O = [];
            dedans.forEach((s, k) => { const u = dedans[(k + 1) % dedans.length], fs = f(s), fu = f(u); (fs >= 0 ? I : O).push(s); if (fs >= 0 !== fu >= 0) { const g = fs / (fs - fu), m = s.map((v, h) => v + (u[h] - v) * g); I.push(m); O.push(m); } });
            if (O.length > 2) dehors.push(O); dedans = I;
          }
          if (dedans.length < 3) continue; // ne touche pas vraiment le trou
          vide(t); c.sale = true;
          for (const O of dehors) for (let k = 2; k < O.length && fin < G.capacite; k++) { [O[0], O[k - 1], O[k]].forEach((s, h) => { let d = 0; for (const [nom, w] of cles) { for (let y = 0; y < w; y++) A[nom][(fin * 3 + h) * w + y] = s[d + y]; d += w; } }); c.t.push(fin++); }
        }
        if (c.sale && monde && !sales.includes(c)) sales.push(c);
      }
      if (fin > debut) { for (const [nom, w] of cles) touche(geo.attributes[nom], debut * 3 * w, (fin - debut) * 3 * w); geoE.setDrawRange(base * 3, (fin - base) * 3); eclats.visible = true; }
    }

    /** Une place par cratère dans le second maillage : la cuvette d'abord, puis les lambeaux, redessinés pendant qu'ils s'ouvrent. */
    function lambeaux(c) {
      K.n = c.place * TRI + c.cuvette; const o = c.ouvert;
      for (const l of c.lambeaux) {
        if (l.mort) continue; const cs = cos(l.a), sn = sin(l.a), N = 3, long = l.long / N, rangs = [];
        let x = l.r, y = l.y, ang = PI + (l.angle - PI) * o * (1 + 0.16 * sin(o * PI)); // à plat sur le trou, puis retroussé
        for (let k = 0; k <= N; k++) {
          const w = l.large * [1, 0.94, 0.66, 0.12][k] / 2; rangs.push([-1, 1].map(s => { const t = s * w + l.biais[k * 2 + (s > 0)] * (k ? 1 : 0), q = x + l.biais[k * 2 + (s > 0)] * 0.5 * (k > 1); return { x: c.x + cs * q - sn * t, y: y + (k ? 0 : 0.01), z: c.z + sn * q + cs * t, u: t, v: k * long }; }));
          x += cos(ang) * long; y += sin(ang) * long; ang += l.courbe * o;
        }
        const e = 0.05, bas = rangs.map((R, k) => { const S = rangs[min(N, k + 1)], I = rangs[max(0, k - 1)], dx = (S[0].x - I[0].x) * cs + (S[0].z - I[0].z) * sn, dy = S[0].y - I[0].y, d = hypot(dx, dy) || 1; return R.map(p => ({ ...p, x: p.x + cs * dy / d * e, y: p.y - dx / d * e, z: p.z + sn * dy / d * e })); });
        // face d'origine d'un côté, kraft arraché de l'autre, et le bord clair entre les deux
        const quad = (a, b, d, f, t, q, u) => { K.triangle(a, b, d, t, q, u); K.triangle(a, d, f, t, q, [u[0], u[2], u[3] ?? u[2]]); };
        for (let k = 0; k < N; k++) { const d = [0.1, 0.25, 0.5, 0.9], [a, b] = rangs[k], [f, g] = rangs[k + 1], [A2, B2] = bas[k], [F2, G2] = bas[k + 1];
          quad(a, f, g, b, l.teinte, FACE.papier, [d[k], d[k + 1], d[k + 1], d[k]]); quad(A2, B2, G2, F2, C.kraft, FACE.nu, [0, 0, 0, 0]);
          for (const [p, q, P2, Q2] of [[a, f, A2, F2], [g, b, G2, B2]]) quad({ ...p, v: 0 }, { ...P2, v: 1 }, { ...Q2, v: 1 }, { ...q, v: 0 }, C.creme, FACE.dechiree, [1, 1, 1, 1]); }
      }
      const f = (c.place + 1) * TRI; for (let t = K.n; t < f; t++) K.A.position.fill(0, t * 9, t * 9 + 9);
      for (const [nom, w] of cles) touche(geoK.attributes[nom], c.place * TRI * 3 * w, TRI * 3 * w);
    }
    function creuser({ p, rayon = 2, profondeur, dir } = {}) {
      if (!p || trous.length >= CRATERES || V.terre(p[0], p[2]) < 0.6) return false;
      const [x, , z] = p, R = min(6, max(0.7, rayon)); if (trous.some(t => hypot(t.x - x, t.z - z) < max(t.R * 0.6, t.R - R * 0.5))) return false;
      const y = V.hauteur(x, z), prof = min(1.6, max(0.25, profondeur ?? R * 0.32)), h = hasard(Math.round(x * 97) * 131 + Math.round(z * 89)), n = 14;
      const bord = Array.from({ length: n }, (_, i) => { const a = i / n * 2 * PI; return [x + cos(a) * R * 0.97, z + sin(a) * R * 0.97]; });
      const local = (a, q) => { const X = x + cos(a) * q, Z = z + sin(a) * q; return V.terre(X, Z) > 0 ? min(y + 1.2, max(y - 1.2, V.hauteur(X, Z))) : y; };
      retrancher(bord, x, z, R, y - prof - 0.6, y + 1.6);
      const c = { x, z, R, y, prof, place: trous.length, ouvert: 0, t: 0, lambeaux: [], corps: null }; K.n = c.place * TRI;
      // la cuvette : des feuilles de dessous, déchirées de plus en plus loin
      const m = 26, etages = R > 1.6 ? 4 : 3, bords = Array.from({ length: m }, (_, i) => local(i / m * 2 * PI, R * 1.02)), rang = (k, dy, lisse) => Array.from({ length: m }, (_, i) => { const a = i / m * 2 * PI, q = R * (lisse ?? 1.02 - k * 0.8 / etages + h.entre(-0.07, 0.06)), g = bords[i], t = k / etages; return { x: x + cos(a) * q, y: g * (1 - t) + y * t - prof * dy / etages - 0.03, z: z + sin(a) * q, u: cos(a) * q, v: sin(a) * q }; });
      const ruban = (A1, B1, t, q, d) => { for (let i = 0; i < m; i++) { const k = (i + 1) % m; K.triangle(A1[i], B1[i], B1[k], t, q, [d[0], d[1], d[1]]); K.triangle(A1[i], B1[k], A1[k], t, q, [d[0], d[1], d[0]]); } };
      const teintes = [C.kraftClair, C.creme, C.kraft, C.kraftClair, C.kraft]; let haut = rang(0, 0, 1.12);
      for (let k = 0; k < etages; k++) {
        const levre = rang(k + 0.25, k), pied = levre.map((s, i) => ({ ...s, y: s.y - prof / etages, v: 1, u: i * R * 0.24 })), L1 = levre.map((s, i) => ({ ...s, v: 0, u: i * R * 0.24 }));
        ruban(haut, levre, teintes[k], k % 2 ? FACE.nu : FACE.kraft, [0.1, 0.95]); ruban(L1, pied, C.creme, FACE.dechiree, [0, 0]); haut = pied.map((s, i) => ({ ...s, u: levre[i].u, v: levre[i].v }));
      }
      const fond = { x, y: y - prof * 1.05 - 0.03, z, u: 0, v: 0 }; for (let i = 0; i < m; i++) K.triangle(haut[(i + 1) % m], haut[i], fond, C.kraft, FACE.nu);
      c.cuvette = K.n - c.place * TRI; if (monde) { const t = Array.from({ length: c.cuvette }, (_, i) => c.place * TRI + i), d = coque(K.A.position, t); c.corps = d && monde.statique(d); }
      // deux rangs de lambeaux : ceux du trou, retroussés ; ceux d'à côté, décollés du sol. Le choc oblique en lève plus devant lui.
      const vers = dir && hypot(dir[0], dir[2]) > 0.2 ? Math.atan2(dir[2], dir[0]) : null;
      for (const [nb, r0, l0, l1, a0, a1, courbe] of [[h.entier(9, 11), 1, 0.32, 0.6, 0.5, 1.5, -0.3], [h.entier(6, 8), 1.48, 0.36, 0.5, 2.55, 2.85, -0.22]]) for (let i = 0; i < nb; i++) {
        const a = (i + h.entre(-0.2, 0.2)) / nb * 2 * PI + r0, X = x + cos(a) * R * r0, Z = z + sin(a) * R * r0; if (V.terre(X, Z) < 0.2) continue; const face = vers === null ? 1 : 1 + 0.35 * cos(a - vers);
        c.lambeaux.push({ a, r: R * r0, y: local(a, R * r0) + 0.02, long: R * h.entre(l0, l1) * face, large: 2 * PI * R * r0 / nb * h.entre(0.78, 1.05), angle: h.entre(a0, a1), courbe, biais: Array.from({ length: 8 }, () => h.entre(-0.12, 0.12) * R * 0.6), teinte: couleurSol(X, Z), X, Z, retard: h() * 0.08 });
      }
      for (const t of trous) { let n = 0; for (const l of t.lambeaux) if (!l.mort && hypot(l.X - x, l.Z - z) < R * 1.05) l.mort = ++n; if (n) lambeaux(t); }
      trous.push(c); restes.visible = true; geoK.setDrawRange(0, trous.length * TRI * 3); lambeaux(c); return true;
    }
    function remettre() {
      for (const t of trous) if (t.corps) monde?.retirer(t.corps); const creuse = trous.length || fin > base; trous.length = 0; sales.length = 0; restes.visible = false; geoK.setDrawRange(0, 0);
      if (creuse) { pos.set(intact); fin = base; geoE.setDrawRange(base * 3, 0); eclats.visible = false; touche(geo.attributes.position, 0, base * 9); }
      for (const c of carreaux.values()) { const change = c.sale || c.t.length > c.n; c.t.length = c.n; if (monde && (change || c.touche || !tient(c.corps))) refaire(c); c.sale = c.touche = false; }
    }
    const tient = b => { try { return !!b?.isValid(); } catch { return false; } };
    if (monde) for (const c of carreaux.values()) refaire(c); bus?.sur('remise', remettre);
    return {
      objet, creuser, remettre, collisions: monde ? [] : [...carreaux.values()].map(defDe).filter(Boolean), chiffres: () => ({ dessin: base, soleil: dos, dessus: hauts, triangles: fin + trous.length * TRI, crateres: trous.length, carreaux: carreaux.size }),
      hauteur(x, z) { let y = V.hauteur(x, z); for (const t of trous) { const d = hypot(t.x - x, t.z - z) / t.R; if (d < 1) y = min(y, t.y - t.prof * min(1, (1 - d) * 1.25)); } return y; },
      avancer(dt) {
        const c = sales.shift(); if (c) { refaire(c); c.touche = true; } // une coque par image, pas de gel à l'impact
        for (const t of trous) if (t.ouvert < 1) { t.t += dt; const a = min(1, t.t / 0.34); t.ouvert = 1 - (1 - a) ** 3; lambeaux(t); }
      },
    };
  }
}
