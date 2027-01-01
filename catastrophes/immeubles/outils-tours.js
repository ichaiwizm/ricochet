/* L'établi des tours : feuilles posées dans l'espace, pièces d'habitation, puis liens trouvés par contact.
   Une façade se pose par son cap (0 = +z, un quart de tour = +x) et la distance de sa face intérieure à l'axe. */
import { EPAISSEUR, ETAGE, GRAVITE, hasard } from '../socle/commun.js';

export const E = EPAISSEUR.carton, EP = EPAISSEUR.papier, QUART = Math.PI / 2;
/** Milieu du plancher k. Le rez-de-chaussée repose au sol. */
export const niveau = k => E / 2 + k * ETAGE;

/* ---------- Petite géométrie ---------- */
const plus = (a, b, k = 1) => [a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k];
const croix = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const tourne = (q, v) => { const u = [q[0], q[1], q[2]], t = croix(u, v).map(x => 2 * x); return plus(plus(v, t, q[3]), croix(u, t)); };
function quaternion([a, d, g], [b, e, h], [c, f, i]) { // colonnes X, Y, Z
  const t = a + e + i; let q;
  if (t > 0) { const s = 2 * Math.sqrt(1 + t); q = [(h - f) / s, (c - g) / s, (d - b) / s, s / 4]; }
  else if (a > e && a > i) { const s = 2 * Math.sqrt(1 + a - e - i); q = [s / 4, (b + d) / s, (c + g) / s, (h - f) / s]; }
  else if (e > i) { const s = 2 * Math.sqrt(1 + e - a - i); q = [(b + d) / s, s / 4, (f + h) / s, (c - g) / s]; }
  else { const s = 2 * Math.sqrt(1 + i - a - e); q = [(c + g) / s, (f + h) / s, s / 4, (d - b) / s]; }
  return q;
}
export const rect = (x, y, l, h) => [[x - l / 2, y], [x + l / 2, y], [x + l / 2, y + h], [x - l / 2, y + h]];
export const rond = (x, y, r, n = 20, a = 0) => Array.from({ length: n }, (_, i) => [x + r * Math.cos(a + i * 2 * Math.PI / n), y + r * Math.sin(a + i * 2 * Math.PI / n)]);
export const arche = (x, y, l, h, n = 7) => [[x - l / 2, y], [x + l / 2, y], ...Array.from({ length: n + 1 }, (_, i) => [x + l / 2 * Math.cos(Math.PI * i / n), y + h - l / 2 + l / 2 * Math.sin(Math.PI * i / n)])];
/** Polygone régulier vu de dessus, une face tournée vers +z. `r` = du centre au milieu d'une face. */
export const ronde = (n, r) => Array.from({ length: n }, (_, i) => { const a = (i + 0.5) * 2 * Math.PI / n, d = r / Math.cos(Math.PI / n); return [d * Math.sin(a), d * Math.cos(a)]; });
const aire = c => Math.abs(c.reduce((s, p, i) => { const q = c[(i + 1) % c.length]; return s + p[0] * q[1] - q[0] * p[1]; }, 0)) / 2;
/** Distance au bord, positive dedans. */
function profondeur(c, x, y) {
  let d = Infinity, dans = false;
  for (let i = 0, j = c.length - 1; i < c.length; j = i++) {
    const [ax, ay] = c[j], [bx, by] = c[i], ux = bx - ax, uy = by - ay, t = Math.max(0, Math.min(1, ((x - ax) * ux + (y - ay) * uy) / (ux * ux + uy * uy || 1)));
    d = Math.min(d, Math.hypot(x - ax - t * ux, y - ay - t * uy));
    if (ay > y !== by > y && x < ax + (y - ay) * ux / uy) dans = !dans;
  }
  return dans ? d : -d;
}
const contourDe = q => q.contour ?? rect(0, -q.taille[1] / 2, q.taille[0], q.taille[1]);
/** Le point du Plan est-il dans la pièce, à `m` mètres près ? `m` négatif : bien au cœur de la matière. */
export function dedans(q, P, m = 0) {
  const t = q.taille, g = Math.hypot(t[0], t[1], t[2] ?? t[0]) / 2 + Math.abs(m), a = P[0] - q.p[0], b = P[1] - q.p[1], c = P[2] - q.p[2];
  if (a * a + b * b + c * c > g * g || b > g || -b > g) return false;
  const o = q.q ?? [0, 0, 0, 1], [x, y, z] = tourne([-o[0], -o[1], -o[2], o[3]], [a, b, c]);
  if (q.forme === 'tube') return Math.hypot(x, z) <= t[0] / 2 + m && Math.abs(y) <= t[1] / 2 + m;
  if (Math.abs(z) > t[2] / 2 + m || Math.abs(x) > t[0] / 2 + m || Math.abs(y) > t[1] / 2 + m) return false;
  return q.forme === 'boite' || (profondeur(contourDe(q), x, y) >= -m && (q.trous ?? []).every(h => profondeur(h, x, y) <= m));
}
/** Points de la peau de la pièce, rentrés de `m`, espacés de `pas`. */
export function points(q, pas = 0.5, m = 0) {
  const L = [], t = q.taille, monde = v => plus(q.p, q.q ? tourne(q.q, v) : v), e = t[2] / 2 - m;
  if (q.forme === 'tube') {
    for (let j = 0, n = Math.max(2, Math.ceil(t[1] / pas)); j <= n; j++) for (let i = 0; i < 8; i++) L.push(monde([(t[0] / 2 - m) * Math.cos(i * QUART / 2), (t[1] / 2 - m) * (2 * j / n - 1), (t[0] / 2 - m) * Math.sin(i * QUART / 2)]));
    return L;
  }
  const c = contourDe(q), zs = t[2] > 2 * pas ? [-e, 0, e] : [-e, e], poser = (x, y) => { for (const z of zs) L.push(monde([x, y, z])); };
  const bord = f => f.forEach((a, i) => { const b = f[(i + 1) % f.length], n = Math.ceil(Math.hypot(b[0] - a[0], b[1] - a[1]) / pas); for (let k = 0; k < n; k++) { const x = a[0] + (b[0] - a[0]) * k / n, y = a[1] + (b[1] - a[1]) * k / n; if (!m) poser(x, y); else for (const s of [[m, m], [m, -m], [-m, m], [-m, -m]]) if (profondeur(c, x + s[0], y + s[1]) >= m * 0.99) poser(x + s[0], y + s[1]); } });
  bord(c); for (const h of q.trous ?? []) bord(h);
  const nx = Math.ceil(t[0] / pas), ny = Math.ceil(t[1] / pas);
  for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) { const x = t[0] * ((i + 0.5) / nx - 0.5), y = t[1] * ((j + 0.5) / ny - 0.5); if (profondeur(c, x, y) > m && (q.trous ?? []).every(h => profondeur(h, x, y) < -m)) poser(x, y); }
  return L;
}
/** Coins bas et haut de la boîte droite qui entoure la pièce. */
export function boite(q) {
  const t = q.forme === 'tube' ? [q.taille[0], q.taille[1], q.taille[0]] : q.taille, r = [0, 0, 0];
  for (let i = 0; i < 3; i++) { const v = [0, 0, 0]; v[i] = t[i] / 2; const w = q.q ? tourne(q.q, v) : v; for (let k = 0; k < 3; k++) r[k] += Math.abs(w[k]); }
  return [plus(q.p, r, -1), plus(q.p, r)];
}
/** Paires de pièces dont les boîtes se touchent à `m` près. */
export function voisines(pieces, m = 0.035) {
  const B = pieces.map(boite), L = [];
  for (let i = 0; i < pieces.length; i++) for (let j = i + 1; j < pieces.length; j++) if ([0, 1, 2].every(k => B[i][0][k] <= B[j][1][k] + m && B[j][0][k] <= B[i][1][k] + m)) L.push([i, j]);
  return L;
}

/* ---------- Poids et liens ---------- */
const DENSITE = { carton: 50, ondule: 42, papier: 22, soie: 12 };
const masse = q => DENSITE[q.matiere] * (q.forme === 'tube' ? Math.PI * q.taille[0] ** 2 / 4 * q.taille[1] * 0.4 : q.forme === 'boite' ? q.taille[0] * q.taille[1] * q.taille[2]
  : (aire(contourDe(q)) - (q.trous ?? []).reduce((s, h) => s + aire(h), 0)) * (q.taille[2] > 0.25 ? 0.25 : q.taille[2]));
/** Un lien par contact. Ce qui porte tient six fois le poids du dessus ; le reste est collé ou glissé, et cède d'abord. */
function relier(pieces, roles) {
  const peau = pieces.map(q => points(q)), B = pieces.map(boite), liens = [], porte = [];
  for (const [i, j] of voisines(pieces)) {
    const a = pieces[i], b = pieces[j], C = [], prend = (q, o) => { const [u, v] = B[q], m = 0.035; for (const P of peau[o]) if (P[0] >= u[0] - m && P[0] <= v[0] + m && P[1] >= u[1] - m && P[1] <= v[1] + m && P[2] >= u[2] - m && P[2] <= v[2] + m && dedans(pieces[q], P, 0.034)) C.push(P); };
    prend(j, i); prend(i, j); if (!C.length) continue;
    const min = [0, 1, 2].map(k => Math.min(...C.map(P => P[k]))), max = [0, 1, 2].map(k => Math.max(...C.map(P => P[k]))), p = C.reduce((s, P) => plus(s, P), [0, 0, 0]).map(x => +(x / C.length).toFixed(3));
    const long = Math.max(0.2, Math.hypot(...plus(max, min, -1))), R = [roles[i], roles[j]], plat = max[1] - min[1] < 0.2, dur = a.porteur && b.porteur;
    const l = { a: a.id, b: b.id, p, force: 0, genre: 'colle' };
    if (R[0] === 'mur' && R[1] === 'mur') { l.genre = plat ? 'colle' : 'pli'; l.force = 250 * long; }
    else if (R.includes('rabat')) { l.genre = R.includes('dalle') ? 'pli' : 'colle'; l.force = 60; }
    else if (R.includes('dalle') && dur) { l.genre = 'languette'; l.force = 200 * long; }
    else if (dur) l.force = 250 * long;
    else l.force = R.includes('meuble') ? 20 : Math.min(60, 20 + 15 * long);
    if (dur && plat && Math.min(B[i][1][1], B[j][1][1]) < p[1] + 0.2 && Math.max(B[i][0][1], B[j][0][1]) > p[1] - 0.2) porte.push(l);
    liens.push(l);
  }
  for (const l of porte) { const n = porte.filter(o => Math.abs(o.p[1] - l.p[1]) < 0.15).length, W = pieces.reduce((s, q) => s + (q.p[1] > l.p[1] ? masse(q) : 0), 0) * GRAVITE; l.force = Math.max(400, l.force, 6 * W / n); }
  for (const l of liens) l.force = Math.round(l.force);
  return liens;
}

/* ---------- L'établi ---------- */
export function etabli(id, graine) {
  const r = hasard(`${id} ${graine}`), pieces = [], roles = [], noms = new Map();
  const ajouter = (nom, role, q) => { const n = (noms.get(nom) ?? 0) + 1; noms.set(nom, n); q = { id: n > 1 ? `${nom}-${n}` : nom, ...q }; pieces.push(q); roles.push(role); return q; };
  const T = {
    r, pieces, ajouter,
    /** Feuille découpée : `O` l'origine du dessin à mi-épaisseur, X et Y ses axes. Le contour est recentré ici. */
    feuille(nom, role, O, X, Y, contour, { e = E, couleur, matiere = 'carton', trous = [], decor = [], porteur = false, dos }) {
      const xs = contour.map(c => c[0]), ys = contour.map(c => c[1]), x0 = Math.min(...xs), x1 = Math.max(...xs), y0 = Math.min(...ys), y1 = Math.max(...ys), mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
      const c = f => f.map(([x, y]) => [+(x - mx).toFixed(4), +(y - my).toFixed(4)]), q = { forme: 'plaque', taille: [x1 - x0, y1 - y0, e], p: plus(plus(O, X, mx), Y, my), q: quaternion(X, Y, croix(X, Y)), couleur, matiere, porteur };
      if (contour.length !== 4 || aire(contour) < (x1 - x0) * (y1 - y0) * 0.999) q.contour = c(contour);
      if (dos) q.dos = dos; // couleur de la face arrière, quand elle diffère de l'avant ou du kraft nu
      if (trous.length) q.trous = trous.map(c);
      if (decor.length) q.decor = decor.map(d => ({ face: 1, ...d, contour: c(d.contour) }));
      return ajouter(nom, role, q);
    },
    /** Panneau debout, dessiné avec y = 0 en bas. `d` : distance de l'axe (cx, cz) à sa face intérieure. */
    mur(nom, cap, d, y, contour, o = {}) {
      const e = o.e ?? E, [cx, cz] = o.axe ?? [0, 0], k = d + e / 2, s = Math.sin(cap), c = Math.cos(cap);
      return T.feuille(nom, o.role ?? 'mur', [cx + s * k, y, cz + c * k], [c, 0, -s], [0, 1, 0], contour, { porteur: true, ...o });
    },
    /** Panneau penché, de (d0, y0) à (d1, y1). `dessin(L)` rend le contour, y le long de la pente. L'épaisseur part vers dehors. */
    pan(nom, cap, [d0, y0], [d1, y1], dessin, o = {}) {
      const e = o.e ?? E, L = Math.hypot(d1 - d0, y1 - y0), m = (d1 - d0) / L, h = (y1 - y0) / L, [cx, cz] = o.axe ?? [0, 0], s = Math.sin(cap), c = Math.cos(cap);
      const leve = m > 0 ? e * m : 0, k = d0 + h * e / 2; // la normale sortante est (h, -m)
      return T.feuille(nom, o.role ?? 'pan', [cx + s * k, y0 + leve - m * e / 2, cz + c * k], [c, 0, -s], [s * m, h, c * m], dessin(L), o);
    },
    /** Plancher : contour vu de dessus, en (x, z). */
    dalle(nom, k, contour, o = {}) {
      const plat = f => f.map(([x, z]) => [x, -z]);
      return T.feuille(nom, 'dalle', [0, o.y ?? niveau(k), 0], [1, 0, 0], [0, 0, -1], plat(contour), { porteur: true, dos: '#b98a5e', ...o, trous: (o.trous ?? []).map(plat), decor: (o.decor ?? []).map(d => ({ ...d, contour: plat(d.contour) })) });
    },
    boite: (nom, role, p, taille, couleur, matiere = 'carton', porteur = false, cap = 0) => ajouter(nom, role, { forme: 'boite', taille, p, q: [0, Math.sin(cap / 2), 0, Math.cos(cap / 2)], couleur, matiere, porteur }),
    tube: (nom, role, p, d, h, couleur, porteur = false, q = [0, 0, 0, 1]) => ajouter(nom, role, { forme: 'tube', taille: [d, h], p, q, couleur, matiere: 'carton', porteur }),
    /** Fenêtres coupées à la main : chaque coin bouge de deux centimètres. */
    main: trous => trous.map(t => t.map(([x, y]) => [x + r.entre(-0.02, 0.02), y + r.entre(-0.02, 0.02)])),
    /** Feuille de kraft collée derrière la façade. La couleur de la vitre n'est qu'un papier un peu plus grand que chaque ouverture :
        debout on ne voit qu'elle, cassée la feuille redevient du carton. Avec croisillons, rideaux et quelques fenêtres laissées ouvertes sur la pièce. */
    vitre(nom, cap, d, y, l, h, trous, o = {}) {
      const decor = [], ouverts = [], couleur = o.couleur ?? '#3b8fd0', J = 0.05, borne = (v, a, b) => Math.max(a, Math.min(b, v));
      for (const t of trous) {
        const x0 = Math.min(...t.map(p => p[0])), x1 = Math.max(...t.map(p => p[0])), y0 = Math.min(...t.map(p => p[1])), y1 = Math.max(...t.map(p => p[1])), x = (x0 + x1) / 2, hasardeux = r();
        if (hasardeux < (o.ouvertes ?? 0.16) && x0 > -l / 2 + 0.1 && x1 < l / 2 - 0.1) { ouverts.push(t); continue; }
        const g = borne(x0 - J, -l / 2 + 0.01, l / 2), d = borne(x1 + J, -l / 2, l / 2 - 0.01), b = borne(y0 - J, 0.015, h), c = borne(y1 + J, 0, h - 0.015);
        decor.push({ contour: [[g, b], [d, b], [d, c], [g, c]], couleur, plat: true });
        if (hasardeux > 0.86) decor.push({ contour: rect(x, y1 - (y1 - y0) * 0.45, x1 - x0, (y1 - y0) * 0.45), couleur: o.rideau ?? '#f3e2bd' });
        else if (hasardeux > 0.8 && x1 - x0 > 0.4) decor.push({ contour: CHAT.map(p => [x + p[0], y0 + p[1]]), couleur: '#55535a' });
        decor.push({ contour: rect(x, y0, 0.05, y1 - y0), couleur: '#f4efe6' });
        if (y1 - y0 > 0.6) decor.push({ contour: rect(x, y0 + (y1 - y0) * 0.55, x1 - x0, 0.05), couleur: '#f4efe6' });
      }
      decor.push(...(o.plus ?? []));
      return T.mur(nom, cap, d - EP, y, rect(0, 0.01, l, h - 0.02), { role: 'vitre', porteur: false, e: EP, couleur: '#b98a5e', matiere: 'papier', trous: ouverts, decor, axe: o.axe });
    },
    meuble(genre, x, y, z, cap, couleur) {
      const m = MEUBLES[genre], s = Math.sin(cap), c = Math.cos(cap);
      return T.feuille(genre, 'meuble', [x, y, z], [c, 0, -s], [0, 1, 0], m.contour, { e: m.e, couleur, decor: m.decor?.(r) ?? [] });
    },
    /** Deux feuilles fendues l'une dans l'autre : arbre, pinacle. `demi(t)` = demi-largeur à la hauteur t·h. */
    croise(nom, role, x, y, z, h, profil, couleur, { e = 0.08, cap = 0.5, porteur = false } = {}) {
      const g = e / 2 + 0.012, droite = profil.map(([a, b]) => [a, b * h]), haut = droite.at(-1), m = h * 0.5;
      const corps = droite.slice(0, -1), miroir = corps.map(([a, b]) => [-a, b]).reverse(), bout = [Math.max(haut[0], g + 0.02), haut[1]];
      const A = [...corps, bout, [g, haut[1]], [g, m], [-g, m], [-g, haut[1]], [-bout[0], haut[1]], ...miroir];
      const B = [[g, 0], ...corps.filter(p => p[0] > g || p[1] > 0), bout, [-bout[0], bout[1]], ...miroir.filter(p => p[0] < -g || p[1] > 0), [-g, 0], [-g, m], [g, m]];
      [A, B].forEach((f, i) => { const a = cap + i * QUART, s = Math.sin(a), c = Math.cos(a); T.feuille(nom, role, [x, y, z], [c, 0, -s], [0, 1, 0], f, { e, couleur, porteur }); });
    },
    /** Un étage habité : noyau porteur, cloisons, escalier plié derrière, meubles devant. Rend le trou à faire dans le plancher du dessus. */
    etage(k, { axe: [cx, cz] = [0, 0], hx, hz, noyau: [nx, nz, dz] = [1.1, 0.9, -0.6], haut = 1, papiers, portee = [hx, hz], meubles = 4, escalier = k % 2 === 0, pleins = false }) {
      const y = niveau(k) + E / 2, h = haut * ETAGE - E, zf = cz + dz + nz, zb = cz + dz - nz, axe = [cx, cz + dz], teinte = papiers[k % papiers.length], autre = papiers[(k + 1) % papiers.length];
      const porte = (x, l) => [[-l / 2, 0], [x - 0.3, 0], [x - 0.3, 1.08], [x + 0.3, 1.08], [x + 0.3, 0], [l / 2, 0], [l / 2, h], [-l / 2, h]];
      const N = { couleur: '#d2a77c', role: 'noyau', axe };
      T.mur(`noyau-${k}`, 0, nz - E, y, rect(0, 0, 2 * nx, h), { ...N, couleur: teinte, dos: '#b98a5e' });
      T.mur(`noyau-${k}`, 2 * QUART, nz - E, y, rect(0, 0, 2 * nx, h), N);
      T.mur(`noyau-${k}`, QUART, nx - E, y, porte(0, 2 * nz - 2 * E), N);
      T.mur(`noyau-${k}`, 3 * QUART, nx - E, y, rect(0, 0, 2 * nz - 2 * E, h), N);
      if (pleins) return null;
      const lf = cz + portee[1] - zf, lc = portee[0] - nx, C = { role: 'cloison', porteur: false };
      T.feuille(`cloison-${k}`, 'cloison', [cx, y, zf + lf / 2], [0, 0, -1], [0, 1, 0], porte(-lf / 2 + 0.55, lf), { ...C, couleur: autre });
      for (const s of [1, -1]) T.feuille(`cloison-${k}`, 'cloison', [cx + s * (nx + lc / 2), y, cz + dz], [1, 0, 0], [0, 1, 0], lc > 1.1 ? porte(0, lc) : rect(0, 0, lc, h), { ...C, couleur: s > 0 ? teinte : autre });
      const c = () => r.parmi(['#ee7657', '#f3cb4e', '#3fb3b5', '#9b6fc0', '#74b04c', '#ee9fb8', '#f4efe6']);
      for (const s of (k % 2 ? [1, -1] : [-1, 1])) {
        if (meubles-- > 0) T.meuble(r.parmi(['bibliotheque', 'buffet', 'lampe', 'cuisine', 'plante']), cx + s * (nx > 1 ? 0.62 : 0.57), y, zf + 0.25, 0, c());
        if (meubles-- > 0) { const g = r.parmi(['table', 'lit', 'canape', 'piano', 'baignoire', 'bureau']); T.meuble(g, cx + s * (hx - 0.72), y, cz + hz - 0.62, g === 'canape' ? (s > 0 ? Math.PI : 0) : r.entre(-0.08, 0.08), c()); if (meubles > 2 && hx > 2.7) T.meuble('chaise', cx + s * (hx - 1.75), y, cz + hz - 0.7, s > 0 ? 0 : Math.PI, c()); }
      }
      if (meubles > 0) T.meuble(r.parmi(['plante', 'lampe', 'chaise']), cx + (k % 2 ? 1 : -1) * (hx - 0.45), y, cz - hz + 0.45, 0, c());
      if (!escalier) return null;
      const n = 6, sens = k % 4 ? 1 : -1, z = Math.max(zb - 0.5, cz - hz + 0.36), m = [], l = 2 / n, H = ETAGE - E;
      for (let i = 0; i < n; i++) m.push([sens * (i * l - 1), i * H / n], [sens * (i * l - 1), (i + 1) * H / n]);
      m.push([sens, H]); for (let i = n; i > 1; i--) m.push([sens * ((i - 0.02) * l - 1), (i - 1) * H / n - 0.1], [sens * ((i - 1) * l - 1), (i - 1) * H / n - 0.1]); m.push([sens * (0.9 * l - 1), 0]);
      T.feuille(`escalier-${k}`, 'meuble', [cx, y, z], [1, 0, 0], [0, 1, 0], sens > 0 ? m.reverse() : m, { e: 0.6, couleur: '#d2a77c' });
      return [[-0.95, -0.34], [0.8, -0.34], [0.8, 0.34], [-0.95, 0.34]].map(([x, w]) => [cx + sens * x, z + w]);
    },
    /** Rabat plié sous le bord du plancher et collé au mur : la charnière de papier qu'on découvre quand la façade part. */
    rabat: (k, cap, d, l, axe) => T.mur(`rabat-${k}`, cap, d - EP, niveau(k) - 0.36, [[-l / 2 + 0.1, 0], [l / 2 - 0.1, 0], [l / 2, 0.42], [-l / 2, 0.42]], { role: 'rabat', porteur: false, e: EP, couleur: '#d2a77c', matiere: 'papier', axe }),
    finir(ancres) { return { id: `tour-${id}-${graine}`, pieces, liens: relier(pieces, roles), ancres }; },
  };
  return T;
}

const CHAT = [[-0.16, 0], [0.12, 0], [0.13, 0.2], [0.17, 0.26], [0.16, 0.42], [0.11, 0.36], [0.05, 0.36], [0, 0.42], [-0.01, 0.26], [-0.12, 0.16]];
const livres = r => [0.1, 0.42, 0.74].flatMap(y => { const L = [{ contour: rect(0, y, 0.78, 0.27), couleur: '#55535a' }]; for (let x = -0.36; x < 0.3; x += 0.09) L.push({ contour: rect(x + 0.04, y, 0.075, r.entre(0.15, 0.25)), couleur: r.parmi(['#c9402f', '#f3cb4e', '#3fb3b5', '#f4efe6', '#ee9fb8', '#3f8f5a']) }); return L; });
/** Profils découpés, épais de toute la profondeur du meuble. */
const MEUBLES = {
  table: { e: 0.6, contour: [[-0.5, 0], [-0.42, 0], [-0.42, 0.46], [0.42, 0.46], [0.42, 0], [0.5, 0], [0.5, 0.56], [-0.5, 0.56]] },
  chaise: { e: 0.34, contour: [[-0.2, 0], [-0.14, 0], [-0.14, 0.26], [0.14, 0.26], [0.14, 0], [0.2, 0], [0.2, 0.34], [-0.13, 0.34], [-0.15, 0.78], [-0.21, 0.78]] },
  lit: { e: 0.78, contour: [[-0.66, 0], [-0.58, 0], [-0.58, 0.12], [0.58, 0.12], [0.58, 0], [0.66, 0], [0.66, 0.42], [0.58, 0.42], [0.56, 0.32], [-0.26, 0.32], [-0.3, 0.42], [-0.54, 0.42], [-0.58, 0.72], [-0.66, 0.72]] },
  canape: { e: 1.1, contour: [[-0.34, 0], [0.34, 0], [0.34, 0.34], [-0.08, 0.34], [-0.16, 0.76], [-0.34, 0.76]] },
  piano: { e: 0.55, contour: [[-0.55, 0], [0.55, 0], [0.55, 0.95], [-0.55, 0.95]], decor: () => [{ contour: rect(0, 0.48, 0.96, 0.13), couleur: '#f4efe6' }, ...[-0.36, -0.24, -0.06, 0.06, 0.18, 0.36].map(x => ({ contour: rect(x, 0.53, 0.05, 0.08), couleur: '#55535a' }))] },
  baignoire: { e: 0.6, contour: [[-0.4, 0], [0.4, 0], [0.62, 0.5], [0.52, 0.5], [0.34, 0.14], [-0.34, 0.14], [-0.52, 0.5], [-0.62, 0.5]] },
  bureau: { e: 0.5, contour: [[-0.55, 0], [-0.47, 0], [-0.47, 0.46], [0.2, 0.46], [0.2, 0], [0.55, 0], [0.55, 0.54], [0.1, 0.54], [0.1, 0.62], [0.32, 0.62], [0.32, 0.98], [-0.26, 0.98], [-0.26, 0.62], [-0.04, 0.62], [-0.04, 0.54], [-0.55, 0.54]], decor: () => [{ contour: rect(0.03, 0.67, 0.48, 0.26), couleur: '#3fa2d6' }] },
  bibliotheque: { e: 0.3, contour: rect(0, 0, 0.9, 1.15), decor: livres },
  buffet: { e: 0.34, contour: [[-0.45, 0], [-0.37, 0], [-0.37, 0.1], [0.37, 0.1], [0.37, 0], [0.45, 0], [0.45, 0.68], [-0.45, 0.68]], decor: () => [-0.2, 0.2].flatMap(x => [{ contour: rect(x, 0.16, 0.34, 0.44), couleur: '#b98a5e' }, { contour: rond(x, 0.38, 0.03, 8), couleur: '#f4efe6' }]) },
  cuisine: { e: 0.42, contour: [[-0.48, 0], [0.48, 0], [0.48, 0.6], [-0.02, 0.6], [-0.02, 0.8], [-0.3, 0.8], [-0.3, 0.6], [-0.48, 0.6]], decor: () => [{ contour: rect(-0.22, 0.1, 0.38, 0.36), couleur: '#55535a' }, { contour: rect(-0.22, 0.16, 0.28, 0.18), couleur: '#f08a2c' }, { contour: rect(0.24, 0.1, 0.36, 0.4), couleur: '#f4efe6' }] },
  lampe: { e: 0.1, contour: [[-0.16, 0], [0.16, 0], [0.16, 0.05], [0.03, 0.05], [0.03, 0.8], [0.22, 0.8], [0.13, 1.15], [-0.13, 1.15], [-0.22, 0.8], [-0.03, 0.8], [-0.03, 0.05], [-0.16, 0.05]] },
  plante: { e: 0.1, contour: [[-0.13, 0], [0.13, 0], [0.18, 0.3], [0.05, 0.3], [0.3, 0.52], [0.34, 0.8], [0.12, 0.62], [0.14, 0.98], [0, 1.18], [-0.13, 0.92], [-0.1, 0.62], [-0.33, 0.74], [-0.27, 0.48], [-0.05, 0.3], [-0.18, 0.3]], decor: () => [{ contour: [[-0.13, 0], [0.13, 0], [0.18, 0.3], [-0.18, 0.3]], couleur: '#ee7657' }] },
};
