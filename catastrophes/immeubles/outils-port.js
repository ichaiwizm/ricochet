/* Établi des bâtiments publics et du port : poser des pièces, les coller là où elles se touchent, tailler les contours. */
import { EPAISSEUR, hasard } from '../socle/commun.js';

const TAU = Math.PI * 2, r3 = x => Math.round(x * 1e4) / 1e4;
/** Newtons tenus par un lien de force 1, selon son genre. Les bâtiments ne donnent qu'un multiple.
   Une colle de 3 ou plus est `tenace` : le bloc doit rester entier en roulant. */
export const TENUE = { colle: 1800, pli: 500, languette: 250 };
/* Quaternions */
export const mul = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
export const tourne = (q, v) => { const [x, y, z, w] = q, t = [2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])]; return [v[0] + w * t[0] + y * t[2] - z * t[1], v[1] + w * t[1] + z * t[0] - x * t[2], v[2] + w * t[2] + x * t[1] - y * t[0]]; };
const inverse = q => [-q[0], -q[1], -q[2], q[3]], ajoute = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]], ote = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
export const autour = (axe, angle) => { const s = Math.sin(angle / 2); return [axe[0] * s, axe[1] * s, axe[2] * s, Math.cos(angle / 2)]; };
export const DROIT = [0, 0, 0, 1], COTE = autour([0, 1, 0], Math.PI / 2), COUCHE = autour([1, 0, 0], -Math.PI / 2), AXE_Z = autour([1, 0, 0], Math.PI / 2), AXE_X = autour([0, 0, 1], -Math.PI / 2);
/** Quaternion qui amène les axes x, y, z sur trois vecteurs orthonormés. */
export function base(x, y, z) {
  const t = x[0] + y[1] + z[2]; let q;
  if (t > 0) { const s = Math.sqrt(t + 1) * 2; q = [(y[2] - z[1]) / s, (z[0] - x[2]) / s, (x[1] - y[0]) / s, s / 4]; }
  else if (x[0] > y[1] && x[0] > z[2]) { const s = Math.sqrt(1 + x[0] - y[1] - z[2]) * 2; q = [s / 4, (y[0] + x[1]) / s, (z[0] + x[2]) / s, (y[2] - z[1]) / s]; }
  else if (y[1] > z[2]) { const s = Math.sqrt(1 + y[1] - x[0] - z[2]) * 2; q = [(y[0] + x[1]) / s, s / 4, (z[1] + y[2]) / s, (z[0] - x[2]) / s]; }
  else { const s = Math.sqrt(1 + z[2] - x[0] - y[1]) * 2; q = [(z[0] + x[2]) / s, (z[1] + y[2]) / s, s / 4, (x[1] - y[0]) / s]; }
  return q;
}
/* Contours */
export const rect = (l, h, x = 0, y = 0) => [[x - l / 2, y - h / 2], [x + l / 2, y - h / 2], [x + l / 2, y + h / 2], [x - l / 2, y + h / 2]];
export const arc = (r, a0, a1, n, x = 0, y = 0) => Array.from({ length: n + 1 }, (_, i) => { const a = a0 + (a1 - a0) * i / n; return [x + r * Math.cos(a), y + r * Math.sin(a)]; });
export const rond = (r, n = 24, x = 0, y = 0) => arc(r, Math.PI / n, TAU + Math.PI / n, n, x, y).slice(0, n);
export const secteur = (r0, r1, a0, a1, n = 6, x = 0, y = 0) => [...arc(r1, a0, a1, n, x, y), ...arc(r0, a1, a0, n, x, y)];
/** Porte ou fenêtre à tête ronde, posée sur y. */
export const arche = (l, h, x, y) => [[x - l / 2, y], [x + l / 2, y], ...arc(l / 2, 0, Math.PI, 8, x, y + h - l / 2)];
/** Rayures verticales : l'ondulation du carton vue de loin. */
export const rayures = (l, h, pas, couleur, marge = 0.06, faces = [1, -1]) => { const n = Math.max(1, Math.round((l - 2 * marge) / pas)), d = (l - 2 * marge) / n; return faces.flatMap(face => Array.from({ length: n }, (_, i) => ({ contour: rect(d * 0.45, h - 2 * marge, -l / 2 + marge + d * (i + 0.5), 0), couleur, face }))); };

/* Contact entre deux pièces */
const bord = q => q.contour ?? rect(q.taille[0], q.taille[1]);
function echantillon(q) {
  const S = [], dans = p => S.push(ajoute(q.p, tourne(q.q, p)));
  if (q.forme === 'tube') { const [d, h] = q.taille, n = Math.max(2, Math.ceil(h / 0.4)); for (let i = 0; i <= n; i++) for (let k = 0; k < 16; k++) for (const f of i % n ? [1] : [1, 0.5, 0]) dans([d / 2 * f * Math.cos(k * TAU / 16), h * (i / n - 0.5), d / 2 * f * Math.sin(k * TAU / 16)]); return S; }
  const c = bord(q), e = q.taille[2], nz = Math.max(1, Math.ceil(e / 0.5));
  for (let i = 0; i < c.length; i++) { const a = c[i], b = c[(i + 1) % c.length], n = Math.max(1, Math.ceil(Math.hypot(b[0] - a[0], b[1] - a[1]) / 0.35)); for (let k = 0; k < n; k++) for (let j = 0; j <= nz; j++) dans([a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n, e * (j / nz - 0.5)]); }
  for (const x of [-0.35, 0, 0.35]) for (const y of [-0.35, 0, 0.35]) { const p = [x * q.taille[0], y * q.taille[1]]; if (!horsContour(c, p)) dans([...p, e / 2]), dans([...p, -e / 2]); }
  return S;
}
function horsContour(c, [x, y]) {
  let dedans = false, m = Infinity;
  for (let i = 0, j = c.length - 1; i < c.length; j = i++) { const [ax, ay] = c[j], [bx, by] = c[i], ux = bx - ax, uy = by - ay; if ((ay > y) !== (by > y) && x < ux * (y - ay) / uy + ax) dedans = !dedans; const t = Math.max(0, Math.min(1, ((x - ax) * ux + (y - ay) * uy) / (ux * ux + uy * uy || 1))); m = Math.min(m, Math.hypot(x - ax - ux * t, y - ay - uy * t)); }
  return dedans ? 0 : m;
}
/** Écart à une pièce d'un point donné dans son repère, 0 dedans. Les trous comptent comme pleins. */
function ecart(q, l) {
  if (q.forme === 'tube') return Math.hypot(Math.max(0, Math.hypot(l[0], l[2]) - q.taille[0] / 2), Math.max(0, Math.abs(l[1]) - q.taille[1] / 2));
  return Math.hypot(horsContour(bord(q), l), Math.max(0, Math.abs(l[2]) - q.taille[2] / 2));
}
const points = new WeakMap(), semis = q => points.get(q) ?? (points.set(q, echantillon(q)), points.get(q));
/** Minorant rapide de l'écart : la boîte de la pièce. */
function loin(q, l) { const t = q.taille, tube = q.forme === 'tube'; return Math.hypot(Math.max(0, Math.abs(l[0]) - t[0] / 2), Math.max(0, Math.abs(l[1]) - t[1] / 2), Math.max(0, Math.abs(l[2]) - (tube ? t[0] : t[2]) / 2)); }
/** Centre de la zone où deux pièces se touchent, et le jeu qui les sépare. */
export function contact(a, b) {
  const L = []; let m = Infinity;
  for (const [x, y] of [[a, b], [b, a]]) { const q = inverse(y.q); for (const p of semis(x)) { const l = tourne(q, ote(p, y.p)); if (loin(y, l) > m + 0.02) continue; const e = ecart(y, l); if (e > m + 0.02) continue; L.push([e, p]); if (e < m) m = e; } }
  const B = L.filter(x => x[0] <= m + 0.02), s = B.reduce((t, x) => ajoute(t, x[1]), [0, 0, 0]);
  return { p: s.map(x => x / B.length), jeu: m };
}

const portee = q => Math.hypot(...q.taille, q.forme === 'tube' ? q.taille[0] : 0) / 2;
/** Ouvre un Plan. Chaque geste rend l'identifiant de la pièce posée. */
export function etabli(nom, graine) {
  const pieces = [], liens = [], ancres = [], par = new Map(), vus = new Set(), h = hasard(graine); let R = { p: [0, 0, 0], q: DROIT, n: '' };
  const monde = p => ajoute(R.p, tourne(R.q, p));
  const E = {
    h,
    piece(id, forme, taille, p, q, couleur, matiere, plus = {}) { id = R.n + id; if (par.has(id)) throw new Error(`pièce en double : ${nom} ${id}`); const x = { id, forme, taille, p: monde(p), q: mul(R.q, q ?? DROIT), couleur, matiere, ...plus }; pieces.push(x); par.set(id, x); return id; },
    feuille: (id, l, ht, p, q, couleur, matiere = 'carton', plus) => E.piece(id, 'plaque', [l, ht, EPAISSEUR[matiere] ?? 0.02], p, q, couleur, matiere, plus),
    /** Feuille dont le contour est donné sans se soucier de son centre : `p` est l'origine du dessin. */
    decoupe(id, contour, p, q, couleur, matiere = 'carton', { trous, decor, ...plus } = {}) {
      const X = contour.map(c => c[0]), Y = contour.map(c => c[1]), x0 = Math.min(...X), x1 = Math.max(...X), y0 = Math.min(...Y), y1 = Math.max(...Y), cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, t = c => c.map(([x, y]) => [r3(x - cx), r3(y - cy)]);
      return E.feuille(id, x1 - x0, y1 - y0, ajoute(p, tourne(q ?? DROIT, [cx, cy, 0])), q, couleur, matiere, { contour: t(contour), ...(trous && { trous: trous.map(t) }), ...(decor && { decor: decor.map(d => ({ ...d, contour: t(d.contour) })) }), ...plus });
    },
    boite: (id, taille, p, couleur, matiere = 'carton', q, plus) => E.piece(id, 'boite', taille, p, q, couleur, matiere, plus),
    tube: (id, d, ht, p, couleur, matiere = 'carton', q, plus) => E.piece(id, 'tube', [d, ht], p, q, couleur, matiere, plus),
    /** Latte ou ficelle tendue d'un point à l'autre. `ep` en nombre : ficelle ronde ; `[l, e]` : latte plate. */
    tendre(id, a, b, ep, couleur, matiere = 'carton', plus) {
      const d = ote(b, a), l = Math.hypot(...d), y = d.map(x => x / l), z0 = Math.abs(y[2]) > 0.95 ? [1, 0, 0] : [0, 0, 1], k = z0[0] * y[0] + z0[1] * y[1] + z0[2] * y[2]; let z = z0.map((x, i) => x - k * y[i]); const m = Math.hypot(...z); z = z.map(x => x / m);
      const q = base([y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0]], y, z), c = a.map((x, i) => (x + b[i]) / 2);
      return Array.isArray(ep) ? E.boite(id, [ep[0], l, ep[1]], c, couleur, matiere, q, plus) : E.tube(id, ep, l, c, couleur, matiere, q, plus);
    },
    /** Tour de pans pliés : fût, cuve, cône. r0 et r1 : du centre au milieu d'un pan, en bas et en haut. */
    couronne(id, n, r0, r1, y0, y1, couleur, matiere = 'carton', { force = 1, genre = 'colle', pan, tour = 0 } = {}) {
      const H = y1 - y0, s = Math.hypot(H, r1 - r0), k = Math.tan(Math.PI / n), w0 = r0 * k, w1 = r1 * k, L = [];
      for (let i = 0; i < n; i++) {
        const a = (i + tour) * TAU / n, o = [Math.sin(a), 0, Math.cos(a)], x = [Math.cos(a), 0, -Math.sin(a)], y = [o[0] * (r1 - r0) / s, H / s, o[2] * (r1 - r0) / s], z = [x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]], m = (r0 + r1) / 2;
        L.push(E.feuille(`${id}${i}`, 2 * Math.max(w0, w1), s, [o[0] * m, (y0 + y1) / 2, o[2] * m], base(x, y, z), typeof couleur === 'function' ? couleur(i) : couleur, matiere, { contour: [[-w0, -s / 2], [w0, -s / 2], [w1, s / 2], [-w1, s / 2]].filter((c, j, t) => j === 0 || Math.hypot(c[0] - t[j - 1][0], c[1] - t[j - 1][1]) > 0.01), ...pan?.(i, w0, w1, s) }));
      }
      if (n > 2) E.chaine(L, force, genre, true);
      return L;
    },
    /** Dalle en quatre carreaux ancrés : un coup au pied n'arrache que son coin. S'emploie comme une pièce dans les liens. */
    dalle([L, H, P], [x, z], couleur, matiere = 'ondule') { const c = [[-1, -1], [1, -1], [-1, 1], [1, 1]].map(([i, j], k) => E.boite(`sol${k}`, [L / 2, H, P / 2], [x + i * L / 4, H / 2, z + j * P / 4], couleur, matiere)); ancres.push(...c); return { carreaux: c }; },
    /** Colle deux pièces au milieu de leur zone de contact. */
    joindre(a, b, force = 1, genre = 'colle', p) {
      if (b.carreaux) { const C = b.carreaux.map(c => [contact(par.get(a), par.get(c)).jeu, c]), m = Math.min(...C.map(c => c[0])); for (const [j, c] of C) if (j <= m + 0.03) E.joindre(a, c, force, genre, p); return; }
      const k = a < b ? `${a}|${b}` : `${b}|${a}`; if (a === b || vus.has(k)) return; const x = par.get(a), y = par.get(b); if (!x || !y) throw new Error(`lien sans pièce : ${nom} ${a} ${b}`); vus.add(k); liens.push({ a, b, p: p ? monde(p) : contact(x, y).p, force, genre, ...(force >= 3 && genre === 'colle' && { tenace: true }) }); },
    chaine(L, force, genre, ferme) { L.forEach((x, i) => { const y = L[i + 1] ?? (ferme ? L[0] : null); if (y) E.joindre(x, y, force, genre); }); },
    tous(A, B, force, genre) { for (const a of [A].flat()) for (const b of [B].flat()) E.joindre(a, b, force, genre); },
    /** Colle A à toutes les pièces de B qui la touchent vraiment. */
    proches(A, B, force, genre, jeu = 0.08) { for (const a of [A].flat()) for (const b of [B].flat().flatMap(x => x.carreaux ?? x)) if (a !== b && Math.hypot(...ote(par.get(a).p, par.get(b).p)) <= portee(par.get(a)) + portee(par.get(b)) + jeu && contact(par.get(a), par.get(b)).jeu <= jeu) E.joindre(a, b, force, genre); },
    /** Dessine dans un repère déplacé, sous un préfixe. */
    dans(n, p, q, f) { const av = R; R = { p: monde(p), q: mul(R.q, q ?? DROIT), n: av.n + n }; try { return f(E); } finally { R = av; } },
    ancrer(...L) { ancres.push(...L.flat()); },
    plan() {
      for (const x of pieces) { x.p = x.p.map(r3); x.q = x.q.map(v => Math.round(v * 1e6) / 1e6); x.taille = x.taille.map(r3); }
      for (const l of liens) { l.p = l.p.map(r3); l.force = Math.round(l.force * TENUE[l.genre]); }
      return { id: `${nom}-${graine}`, pieces, liens, ancres };
    },
  };
  return E;
}
/** Choisit la variante demandée (nom ou rang), sinon selon la graine. */
export function choisir(V, graine, variante) { const n = Object.keys(V), k = variante == null ? hasard(graine).parmi(n) : typeof variante === 'number' ? n[((variante % n.length) + n.length) % n.length] : variante; if (!V[k]) throw new Error(`variante inconnue : ${k} (${n.join(', ')})`); return k; }
