/* Le papier, les ciseaux et la colle des immeubles de rue et des maisons : dessins découpés, pièces, joints, toits.
   Un « côté » (cap) est un mur vu de dehors : [u, y, d] = écart de gauche à droite, hauteur, distance au centre. */
import { hasard, COULEURS as K, EPAISSEUR, ETAGE } from '../socle/commun.js';
export { K, ETAGE };
export const E = EPAISSEUR.carton, EO = EPAISSEUR.ondule, EP = EPAISSEUR.papier;
export const AV = 0, AR = Math.PI, DR = Math.PI / 2, GA = -Math.PI / 2;
/** Tenue des joints : newtons par mètre de contact, puis minimum et genre annoncé au moteur. */
export const TENUE = { mur: [2600, 600, 'colle'], plancher: [1400, 300, 'colle'], pli: [500, 200, 'pli'], languette: [300, 150, 'languette'] };
const { cos, sin, PI, max, min, abs, floor, round, hypot, atan2 } = Math;

/* ---------- découpes : des contours [[x,y],…] ---------- */
export const rect = (x, y, l, h) => [[x - l / 2, y - h / 2], [x + l / 2, y - h / 2], [x + l / 2, y + h / 2], [x - l / 2, y + h / 2]];
export const ovale = (x, y, l, h = l, n = 14, rot = 0) => Array.from({ length: n }, (_, i) => { const a = i / n * 2 * PI, p = cos(a) * l / 2, q = sin(a) * h / 2; return [x + p * cos(rot) - q * sin(rot), y + p * sin(rot) + q * cos(rot)]; });
export const arche = (x, y, l, h, n = 8) => [[x - l / 2, y - h / 2], [x + l / 2, y - h / 2], ...Array.from({ length: n + 1 }, (_, i) => [x + cos(i / n * PI) * l / 2, y + h / 2 - l / 2 + sin(i / n * PI) * l / 2])];
export const anneau = (x, y, di, de, a0, a1, n = 8) => [...Array.from({ length: n + 1 }, (_, i) => { const a = a0 + (a1 - a0) * i / n; return [x + cos(a) * de / 2, y + sin(a) * de / 2]; }), ...Array.from({ length: n + 1 }, (_, i) => { const a = a1 + (a0 - a1) * i / n; return [x + cos(a) * di / 2, y + sin(a) * di / 2]; })];
export const etoile = (x, y, d, n = 5, creux = 0.45, rot = PI / 2) => Array.from({ length: n * 2 }, (_, i) => { const a = rot + i / n * PI, q = d / 2 * (i % 2 ? creux : 1); return [x + cos(a) * q, y + sin(a) * q]; });
export const corolle = (x, y, d, n = 5, rot = 0) => Array.from({ length: n * 6 }, (_, i) => { const a = i / (n * 6) * 2 * PI, q = d / 2 * (0.76 + 0.24 * cos(n * a)); return [x + cos(a + rot) * q, y + sin(a + rot) * q]; });
export const lune = (x, y, d, n = 10) => [...Array.from({ length: n + 1 }, (_, i) => { const a = PI / 3 + i / n * 4 / 3 * PI; return [x + cos(a) * d / 2, y + sin(a) * d / 2]; }), ...Array.from({ length: n - 1 }, (_, i) => { const a = 1.48 * PI - (i + 1) / n * 0.96 * PI; return [x + d * 0.27 + cos(a) * d * 0.44, y + sin(a) * d * 0.44]; })];
const forme = pts => (x, y, l, h = l) => pts.map(([a, b]) => [x + a * l, y + b * h]);
export const poisson = forme([[-0.5, 0], [-0.38, -0.2], [-0.15, -0.32], [0.1, -0.24], [0.28, -0.06], [0.5, -0.3], [0.43, 0], [0.5, 0.3], [0.28, 0.06], [0.1, 0.24], [-0.02, 0.42], [-0.15, 0.32], [-0.38, 0.2]]);
export const livre = forme([[-0.5, -0.32], [-0.25, -0.38], [0, -0.28], [0.25, -0.38], [0.5, -0.32], [0.5, 0.34], [0.25, 0.28], [0, 0.38], [-0.25, 0.28], [-0.5, 0.34]]);
export const palette = forme([[-0.5, -0.02], [-0.42, -0.3], [-0.16, -0.46], [0.12, -0.44], [0.2, -0.26], [0.34, -0.2], [0.5, -0.1], [0.46, 0.2], [0.24, 0.42], [-0.06, 0.48], [-0.34, 0.34]]);
export const bobine = forme([[-0.4, -0.5], [0.4, -0.5], [0.4, -0.34], [0.26, -0.3], [0.26, 0.3], [0.4, 0.34], [0.4, 0.5], [-0.4, 0.5], [-0.4, 0.34], [-0.26, 0.3], [-0.26, -0.3], [-0.4, -0.34]]);
export const chat = forme([[-0.3, -0.5], [0.3, -0.5], [0.32, -0.2], [0.2, 0.06], [0.24, 0.24], [0.22, 0.5], [0.08, 0.38], [-0.08, 0.38], [-0.22, 0.5], [-0.24, 0.24], [-0.2, 0.06], [-0.32, -0.2]]);
export const oiseau = forme([[-0.5, 0.12], [-0.34, 0.06], [-0.2, -0.24], [0.04, -0.36], [0.24, -0.22], [0.5, -0.26], [0.34, 0], [0.1, 0.14], [-0.12, 0.2], [-0.2, 0.4], [-0.36, 0.38]]);
export const coeur = forme([[0, -0.5], [0.42, -0.04], [0.5, 0.2], [0.38, 0.42], [0.16, 0.44], [0, 0.26], [-0.16, 0.44], [-0.38, 0.42], [-0.5, 0.2], [-0.42, -0.04]]);
const LINGE = [forme([[-0.26, -0.5], [0.26, -0.5], [0.26, 0.16], [0.42, 0.06], [0.5, 0.28], [0.24, 0.5], [0.1, 0.42], [-0.1, 0.42], [-0.24, 0.5], [-0.5, 0.28], [-0.42, 0.06], [-0.26, 0.16]]),
  forme([[-0.4, -0.5], [-0.06, -0.5], [0, 0.1], [0.06, -0.5], [0.4, -0.5], [0.3, 0.5], [-0.3, 0.5]]), forme([[-0.5, -0.46], [0.1, -0.5], [0.5, -0.44], [0.48, 0.5], [-0.48, 0.5]]), forme([[-0.5, -0.5], [-0.1, -0.38], [0.2, -0.5], [0.5, -0.42], [0.2, 0.5], [-0.2, 0.5]])];
/** Bande au bas festonné, pour les lambrequins et les rangs de tuiles. */
export const festons = (x, y, l, h, n, creux = min(h * 0.6, l / n / 2)) => { const t = [[x + l / 2, y + h / 2], [x - l / 2, y + h / 2]], q = l / n; for (let i = 0; i < n; i++) for (let k = 0; k <= 4; k++) { if (i && !k) continue; t.push([x - l / 2 + q * (i + k / 4), y - h / 2 + creux - sin(k / 4 * PI) * creux]); } return t; };
export const decale = (decor, dx, dy) => decor.map(d => ({ ...d, contour: d.contour.map(([x, y]) => [x + dx, y + dy]) }));
export const d = (contour, couleur, face = 1) => ({ contour, couleur, face });
export const deuxFaces = l => l.flatMap(x => [x, { ...x, face: -1 }]);

/* ---------- repères ---------- */
const mul = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
export const quat = (ry, rx = 0, rz = 0) => mul(mul([0, sin(ry / 2), 0, cos(ry / 2)], [sin(rx / 2), 0, 0, cos(rx / 2)]), [0, 0, sin(rz / 2), cos(rz / 2)]);
export const tourner = (q, v) => { const r = mul(mul(q, [...v, 0]), [-q[0], -q[1], -q[2], q[3]]); return [r[0], r[1], r[2]]; };
export const monde = (cap, [u, y, e]) => [u * cos(cap) + e * sin(cap), y, -u * sin(cap) + e * cos(cap)];
const boiteDe = p => p.forme === 'tube' ? [p.taille[0], p.taille[1], p.taille[0]] : p.taille;
/** Point d'une pièce le plus proche de x (pièce prise comme sa boîte). */
export const projeter = (p, x) => { const q = p.q ?? [0, 0, 0, 1], t = boiteDe(p), l = tourner([-q[0], -q[1], -q[2], q[3]], x.map((v, i) => v - p.p[i])).map((v, i) => max(-t[i] / 2, min(t[i] / 2, v))); return tourner(q, l).map((v, i) => v + p.p[i]); };

/* ---------- le chantier ---------- */
export function chantier(id, graine, plafond) {
  const r = hasard(graine), pieces = [], liens = [], ancres = [], par = new Map();
  const trouver = x => typeof x === 'string' ? par.get(x) : x;
  const poser = (nom, formePiece, taille, cap, lieu, o = {}) => {
    const { rx = 0, rz = 0, ancre, couleur = K.kraft, matiere = 'carton', ...reste } = o; let n = nom, k = 1; while (par.has(n)) n = `${nom}-${++k}`;
    const p = { id: n, forme: formePiece, taille, p: monde(cap, lieu), q: quat(cap, rx, rz), couleur, matiere, ...reste };
    if (p.decor && !p.decor.length) delete p.decor; if (p.trous && !p.trous.length) delete p.trous;
    pieces.push(p); par.set(n, p); if (ancre) ancres.push(n); return p;
  };
  const c = {
    r, pieces, trouver,
    /** Léger tremblé des ciseaux sur une découpe. */
    main: (contour, jeu = 0.014) => contour.map(([x, y]) => [x + r.entre(-jeu, jeu), y + r.entre(-jeu, jeu)]),
    reste: () => plafond - pieces.length,
    plaque: (nom, taille, cap, lieu, o) => poser(nom, 'plaque', taille, cap, lieu, o),
    boite: (nom, taille, cap, lieu, o) => poser(nom, 'boite', taille, cap, lieu, o),
    tube: (nom, diam, h, lieu, o) => poser(nom, 'tube', [diam, h], 0, lieu, o),
    /** Feuille à plat, dessus vers le ciel ; `y` est le dessous. */
    dalle: (nom, l, p, [x, y, z], o = {}) => poser(nom, 'plaque', [l, p, o.e ?? E], 0, [x, y + (o.e ?? E) / 2, z], { rx: -PI / 2, ...o, e: undefined }),
    /** Feuille en pente : de (y0, d0) en bas à (y1, d1) en haut, posée sur cette ligne. */
    pan(nom, cap, { y0, d0, y1, d1, u = 0, l, e = EO, ...o }) { const t = atan2(d1 - d0, y1 - y0), h = hypot(d1 - d0, y1 - y0); return poser(nom, 'plaque', [l, h, e], cap, [u, (y0 + y1) / 2 - sin(t) * e / 2, (d0 + d1) / 2 + cos(t) * e / 2], { rx: t, ...o }); },
    /** Colle deux pièces à leur contact. `n` points le long de la plus petite, ou `p` donné. */
    lier(a, b, sorte = 'plancher', { n = 1, p } = {}) {
      a = trouver(a); b = trouver(b); if (!a || !b) throw Error(`joint sans pièce dans ${id}`);
      const [parMetre, mini, genre] = TENUE[sorte], ta = boiteDe(a), tb = boiteDe(b), petit = max(...ta) <= max(...tb) ? a : b, t = boiteDe(petit), long = max(...t), axe = t.indexOf(long), force = round(max(mini, parMetre * long / n));
      for (let i = 0; i < n; i++) {
        const v = [0, 0, 0]; v[axe] = n > 1 ? (i / (n - 1) - 0.5) * long * 0.76 : 0; let x = p ?? tourner(petit.q, v).map((w, k) => w + petit.p[k]), y = x;
        if (!p) for (let k = 0; k < 24; k++) { const z = y; x = projeter(a, y); y = projeter(b, x); if (abs(y[0] - z[0]) + abs(y[1] - z[1]) + abs(y[2] - z[2]) < 1e-4) break; }
        liens.push({ a: a.id, b: b.id, p: x.map((w, k) => (w + y[k]) / 2), force, genre });
      }
      return a;
    },
    plan: extra => { for (const p of pieces) delete p.e; return { id, pieces, liens, ancres, ...extra }; },
  };
  return c;
}

/* ---------- fenêtres ---------- */
/** Rangée de fenêtres égales, le reste de largeur va au mur. */
export function rangee(l, { lf = 0.62, hf = 0.9, y = 0, marge = 0.35, vide = 0.38, forme: f = 'rect', n } = {}) {
  const u = l - 2 * marge, k = max(1, min(n ?? 99, floor((u + vide) / (lf + vide)))), pas = u / k;
  return Array.from({ length: k }, (_, i) => ({ x: -u / 2 + pas * (i + 0.5), y, l: min(lf, u), h: hf, forme: f, libre: pas - lf }));
}
export const trou = b => b.forme === 'rond' ? ovale(b.x, b.y, b.l, b.l, 16) : b.forme === 'arc' ? arche(b.x, b.y, b.l, b.h) : rect(b.x, b.y, b.l, b.h);
/** Papiers collés autour d'une baie : cadre, appui, linteau, volets, fleurs. */
export function habiller(c, b, { cadre, appui, linteau, volet, fleurs, t = 0.075 } = {}) {
  const o = [], { x, y, l, h } = b, m = k => c.main(k, 0.01);
  if (volet && b.forme !== 'rond') { const v = min(l * 0.48, b.libre / 2 - 0.04); if (v > 0.1) for (const s of [-1, 1]) { const X = x + s * (l / 2 + v / 2 + 0.01), H = h - (b.forme === 'arc' ? l * 0.3 : 0); o.push(d(m(rect(X, y - (h - H) / 2, v, H)), volet)); for (const k of [-0.25, 0.2]) o.push(d(rect(X, y - (h - H) / 2 + k * H, v * 0.6, 0.05), K.creme)); } }
  if (cadre) {
    if (b.forme === 'rond') o.push(d(anneau(x, y, l, l + 2.4 * t, 0, PI), cadre), d(anneau(x, y, l, l + 2.4 * t, PI, 2 * PI), cadre));
    else { const H = b.forme === 'arc' ? h - l / 2 : h, Y = y - (h - H) / 2; if (!volet) for (const s of [-1, 1]) o.push(d(m(rect(x + s * (l / 2 + t / 2), Y, t, H)), cadre)); o.push(b.forme === 'arc' ? d(anneau(x, y + h / 2 - l / 2, l, l + 2 * t, 0, PI), cadre) : d(m(rect(x, y + h / 2 + t / 2, l + 2 * t, t)), cadre)); }
  }
  if (linteau && b.forme === 'rect') o.push(d(m(rect(x, y + h / 2 + 0.07, l + 0.24, 0.13)), linteau));
  if (appui && b.forme !== 'rond') o.push(d(m(rect(x, y - h / 2 - 0.05, l + 0.2, 0.1)), appui));
  if (fleurs && b.forme !== 'rond') { o.push(d(m(rect(x, y - h / 2 - 0.1, l + 0.08, 0.17)), K.kraft)); const n = max(3, round(l / 0.17)); for (let i = 0; i < n; i++) { const X = x - l / 2 + l * (i + 0.5) / n, Y = y - h / 2 + c.r.entre(0, 0.07); o.push(d(ovale(X, Y - 0.02, 0.19, 0.15, 7), i % 2 ? K.vertFonce : K.vert), d(corolle(X, Y + 0.04, 0.14), fleurs[i % fleurs.length])); } }
  return o;
}
/** Ce qu'on voit derrière : carreaux, rideaux, lumière, chat. Collé sur le papier bleu. */
export function carreaux(c, b, { croix = K.creme, rideau, lumiere = 0.16, habitant } = {}) {
  const o = [], { x, y, l, h } = b, H = b.forme === 'rond' ? l : h;
  if (c.r() < lumiere) o.push(d(rect(x, y, l + 0.06, H + 0.06), K.jaune));
  if (rideau && c.r() < 0.75) for (const s of [-1, 1]) o.push(d([[x + s * (l / 2 + 0.04), y + H / 2 + 0.03], [x + s * l * 0.06, y + H / 2 + 0.03], [x + s * l * c.r.entre(0.26, 0.36), y - H * 0.12], [x + s * (l / 2 + 0.04), y - H / 2 - 0.02]], rideau));
  if (habitant) o.push(...habitant(x, y - H / 2, l, H));
  else if (croix) { o.push(d(rect(x, y, 0.045, H + 0.06), croix), d(rect(x, y + (H > l * 1.2 ? H * 0.14 : 0), l + 0.06, 0.045), croix)); }
  return o;
}
export const chatAssis = couleur => (x, y, l, h) => { const t = min(l * 0.7, h * 0.62); return [d(chat(x, y + t / 2, t, t), couleur), d(ovale(x - t * 0.09, y + t * 0.7, t * 0.07, t * 0.09, 6), K.jaune), d(ovale(x + t * 0.09, y + t * 0.7, t * 0.07, t * 0.09, 6), K.jaune)]; };

/* ---------- gros œuvre ---------- */
/** La couleur d'une vitre : un papier 5 cm plus grand que chaque ouverture, collé sur une feuille de kraft.
    Debout on ne voit que lui ; cassée, la feuille redevient du carton. */
export const derriere = (baies, couleur, j = 0.05) => baies.map(b => ({ ...d(rect(b.x, b.y, b.l + 2 * j, (b.forme === 'rond' ? b.l : b.h) + 2 * j), couleur), plat: true }));
/** Murs, vitres, planchers, cloisons. `avant`, `arriere`, `cote` rendent { baies, decor, vitre } pour l'étage i. */
export function corps(c, { L, P, niveaux, couleur, avant, arriere, cote = () => ({}), vitre = K.bleu }) {
  const li = L - 2 * E, pi = P - 2 * E, n = niveaux.length, noms = { [AV]: 'face', [AR]: 'dos', [DR]: 'droite', [GA]: 'gauche' }; let y = 0, attente = null;
  const id = (cap, i) => `${noms[cap]}${i}`;
  c.dalle('sol', li, pi, [0, 0, 0], { couleur: K.kraftClair, ancre: true });
  niveaux.forEach((h, i) => {
    const Y = y + h / 2;
    for (const cap of [AV, AR, DR, GA]) {
      const fa = cap === AV || cap === AR, larg = fa ? L : pi, q = (cap === AV ? avant : cap === AR ? arriere : cote)(i, larg, h, cap) ?? {}, decor = [...(q.decor ?? [])];
      c.plaque(id(cap, i), [larg, h, E], cap, [0, Y, (fa ? P : L) / 2 - E / 2], { couleur: couleur(i, cap), dos: couleur(i, cap), trous: (q.baies ?? []).map(b => b.trou ?? trou(b)), decor, porteur: true, ancre: i === 0 });
      if (i) c.lier(id(cap, i), id(cap, i - 1), 'mur', { n: 2 });
      if (!fa) { c.lier(id(cap, i), id(AV, i), 'mur'); c.lier(id(cap, i), id(AR, i), 'mur'); }
      if (!fa || !q.baies?.length) continue;
      // une feuille de kraft par étage devant, une pour deux étages derrière, et du bleu seulement au droit des ouvertures
      const feuille = { bas: y, h, murs: [id(cap, i)], decor: [...derriere(q.baies, vitre), ...(q.vitre ?? [])] };
      const coller = f => { const v = c.plaque(`vitre-${f.murs[0]}`, [li, f.h - 0.04, EP], cap, [0, f.bas + f.h / 2, P / 2 - E - EP / 2], { couleur: K.kraft, matiere: 'papier', decor: f.decor }); for (const m of f.murs) c.lier(v, m, 'languette', { n: 2 }); };
      if (cap === AV || i === 0) coller(feuille);
      else if (attente) { const a = attente; attente = null; coller({ bas: a.bas, h: a.h + h, murs: [...a.murs, ...feuille.murs], decor: [...decale(a.decor, 0, -h / 2), ...decale(feuille.decor, 0, a.h / 2)] }); }
      else if (i === n - 1) coller(feuille); else attente = feuille;
    }
    const s = c.dalle(`plancher${i}`, li - 0.01, pi - 2 * EP - 0.01, [0, y + h - E, 0], { couleur: i % 2 ? K.kraft : K.kraftClair, porteur: true });
    for (const cap of [AV, AR, DR, GA]) c.lier(s, id(cap, i), 'plancher', { n: cap === AV || cap === AR ? 1 : 2 });
    // cloison percée d'une porte, tantôt en long, tantôt en large
    const long = (i + (L > P ? 1 : 0)) % 2 === 0, w = (long ? li : pi - 2 * EP) - 0.04, hc = h - E - (i ? 0 : E), px = c.r.entre(-0.22, 0.22) * w, ou = c.r.entre(-0.16, 0.16) * (long ? pi : li);
    const cl = c.plaque(`cloison${i}`, [w, hc, 0.08], long ? AV : DR, [0, y + (i ? 0 : E) + hc / 2, ou], { couleur: i % 2 ? couleur(i, AV) : K.kraftClair, trous: [rect(px, -0.1, 0.6, hc - 0.34)], decor: deuxFaces([d(rect(0, hc / 2 - 0.08, w - 0.05, 0.1), K.creme)]) });
    c.lier(cl, s, 'plancher'); c.lier(cl, i ? `plancher${i - 1}` : 'sol', 'plancher');
    // un meuble par pièce : il ne se voit qu'une fois le mur arraché
    const m = c.r.parmi([[1.1, 0.34, 0.6], [0.5, 0.9, 0.36], [0.7, 0.45, 0.7], [0.9, 0.62, 0.34]]), sol = y + (i ? 0 : E);
    c.lier(c.boite(`meuble${i}`, m, AV, [c.r.parmi([-1, 1]) * (li / 2 - 0.8), sol + m[1] / 2, c.r.parmi([-1, 1]) * (pi / 2 - 0.55)], { couleur: c.r.parmi([K.rouge, K.turquoise, K.orange, K.violet, K.vert, K.creme]) }), i ? `plancher${i - 1}` : 'sol', 'languette');
    y += h;
  });
  return { L, P, haut: y, mur: cap => id(cap, n - 1), etage: id, bas: i => niveaux.slice(0, i).reduce((a, b) => a + b, 0), h: niveaux };
}
/** Porte posée dans son trou, entrouverte vers la rue. */
export function porte(c, mur, cap, dist, { x, l = 0.75, h = 1.3, couleur, decor = [], ouverte = c.r.entre(0.12, 0.5), bas = 0.07, arc }) {
  const s = c.r() < 0.5 ? -1 : 1, lp = l - 0.05, a = -s * ouverte, hp = h - 0.04, cx = x - s * lp / 2 + s * cos(a) * lp / 2, cz = dist - E / 2 + abs(sin(a)) * lp / 2;
  const p = c.plaque('porte', [lp, hp, 0.07], cap, [0, bas + h / 2, 0], { couleur, contour: arc ? arche(0, 0, lp, hp) : undefined, decor: [d(c.main(rect(0, hp * 0.2, lp * 0.6, hp * 0.34)), K.ciel), d(rect(0, hp * 0.2, 0.04, hp * 0.34), couleur), d(c.main(rect(0, -hp * 0.24, lp * 0.6, hp * 0.3)), K.creme), d(ovale(s * lp * 0.38, -0.02, 0.07, 0.07, 8), K.jaune), ...decor] });
  p.p = monde(cap, [cx, bas + h / 2, cz]); p.q = quat(cap + a); c.lier(p, mur, 'pli', { p: monde(cap, [x - s * l / 2, bas + h / 2, dist - E / 2]) }); return p;
}
export const baiePorte = (x, H, { l = 0.75, h = 1.3, arc } = {}) => ({ x, y: -H / 2 + 0.07 + h / 2, l, h, forme: arc ? 'arc' : 'rect', libre: 0 });

/* ---------- ce qui s'accroche aux murs ---------- */
export function auvent(c, mur, cap, dist, { x = 0, y, l, sortie = 0.85, chute = 0.38, couleurs: [a, b], n = max(4, round(l / 0.42)), nom = 'auvent' }) {
  const q = l / n, haut = hypot(sortie, chute), bandes = [], dents = [];
  for (let i = 1; i < n; i += 2) { const X = -l / 2 + q * (i + 0.5); bandes.push(d(rect(X, 0, q, haut - 0.01), b)); dents.push(d(festons(X, 0, q, 0.3, 1), b)); }
  const t = c.pan(nom, cap, { y0: y - chute, d0: dist + sortie, y1: y, d1: dist, u: x, l, e: 0.05, couleur: a, decor: bandes });
  c.lier(t, mur, 'pli', { n: 2 });
  const f = c.plaque(`${nom}-festons`, [l, 0.3, 0.04], cap, [x, y - chute - 0.13, dist + sortie], { couleur: a, matiere: 'papier', contour: festons(0, 0, l, 0.3, n), decor: dents });
  c.lier(f, t, 'pli', { n: 2 }); return t;
}
export function balcon(c, mur, cap, dist, { x = 0, y, l, sortie = 0.62, couleur, motif = K.creme, style = 0, fleurs }) {
  const sol = c.plaque('balcon', [l, sortie, 0.08], cap, [x, y - 0.04, dist + sortie / 2], { rx: -PI / 2, couleur: K.kraftClair }); c.lier(sol, mur, 'plancher', { n: 2 });
  const H = 0.52, dec = [], m = max(3, round(l / 0.26)); for (let i = 0; i < m; i++) { const X = -l / 2 + l * (i + 0.5) / m; dec.push(style === 0 ? d(c.main(rect(X, -0.02, 0.07, H - 0.16), 0.008), motif) : style === 1 ? d(ovale(X, 0, 0.16, 0.16, 8), motif) : d(etoile(X, 0, 0.24, 4, 0.5), motif)); }
  if (fleurs) for (let i = 0; i < m * 1.3; i++) { const X = c.r.entre(-l / 2 + 0.1, l / 2 - 0.1), Y = H / 2 - c.r.entre(0.03, 0.12); dec.push(d(ovale(X, Y - 0.03, 0.26, 0.2, 7), i % 2 ? K.vert : K.vertFonce)); dec.push(d(corolle(X, Y, 0.16), fleurs[i % fleurs.length])); }
  const g = c.plaque('balcon-garde', [l, H, 0.06], cap, [x, y + H / 2 - 0.08, dist + sortie + 0.03], { couleur, decor: dec, contour: style === 2 ? rect(0, 0, l, H) : c.main(rect(0, 0, l - 0.02, H - 0.02), 0.01) }); c.lier(g, sol, 'pli', { n: 2 });
  for (const s of [-1, 1]) { const j = c.plaque('balcon-joue', [sortie, H, 0.05], cap + PI / 2, [0, y + H / 2 - 0.08, 0], { couleur }); j.p = monde(cap, [x + s * (l / 2 - 0.025), y + H / 2 - 0.08, dist + sortie / 2]); c.lier(j, sol, 'pli'); c.lier(j, mur, 'languette'); }
  return sol;
}
/** Enseigne découpée, perpendiculaire à la rue, lisible des deux côtés. */
export function drapeau(c, mur, cap, dist, { x, y, contour, l, h, couleur, decor = [] }) {
  const b = c.boite('bras', [0.07, 0.07, l + 0.25], cap, [x, y + h / 2 + 0.06, dist + (l + 0.25) / 2], { couleur: K.bitume }); c.lier(b, mur, 'languette');
  const p = c.plaque('enseigne', [l, h, 0.1], cap + PI / 2, [0, 0, 0], { couleur, contour, decor: deuxFaces(decor), rz: c.r.entre(-0.05, 0.05) }); p.p = monde(cap, [x, y, dist + 0.2 + l / 2]); c.lier(p, b, 'languette', { p: monde(cap, [x, y + h / 2 + 0.01, dist + 0.2 + l / 2]) }); return p;
}
export function marches(c, mur, cap, dist, { x, l = 1, n = 1, couleur = K.gris }) { let a = null; for (let i = 0; i < n; i++) { const h = 0.11 * (n - i), b = c.boite('marche', [l + i * 0.2, h, 0.3], cap, [x, h / 2, dist + 0.15 + i * 0.3], { couleur, ancre: true }); c.lier(b, a ?? mur, 'languette'); a = b; } return a; }
/** Une plante en papier : bac et feuillage plié en deux. */
export function plante(c, sur, [x, y, z], { l = 0.45, h = 0.7, pot = K.corail, feuille = K.vertFonce, fleurs, ancre } = {}) {
  const b = c.boite('pot', [l, 0.3, 0.34], AV, [x, y + 0.15, z], { couleur: pot, ancre }); if (sur) c.lier(b, sur, 'languette');
  const n = 14, t = Array.from({ length: n }, (_, i) => { const a = i / n * 2 * PI, q = (i % 2 ? 0.36 : 0.5) * c.r.entre(0.88, 1); return [cos(a) * q * l * 1.5, sin(a) * q * h]; });
  const f = c.plaque('feuillage', [l * 1.5, h, 0.05], c.r.entre(-0.4, 0.4), [0, 0, 0], { couleur: feuille, matiere: 'papier', contour: t, decor: deuxFaces((fleurs ?? [K.vert]).flatMap((k, i) => Array.from({ length: 3 }, (_, j) => { const a = (i * 3 + j) * 2.4, q = 0.09 + 0.045 * j; return d(fleurs ? corolle(cos(a) * q * l * 2, sin(a) * q * h * 2, 0.17) : ovale(cos(a) * q * l * 2, sin(a) * q * h * 2, 0.14, 0.22, 7, a), k); }))) });
  f.p = [x, y + 0.24 + h / 2, z]; c.lier(f, b, 'languette'); return b;
}
/** Corde à linge entre deux piquets, selon x ou z. */
export function linge(c, sur, [x, y, z], { long = 2.4, h = 1.05, cap = AV, ancre } = {}) {
  const ps = [-1, 1].map(s => { const o = monde(cap, [s * long / 2, 0, 0]), t = c.tube('piquet', 0.09, h, [x + o[0], y + h / 2, z + o[2]], { couleur: K.kraft, ancre }); if (sur) c.lier(t, sur, 'languette'); return t; });
  const f = c.boite('corde', [long, 0.035, 0.035], cap, [0, 0, 0], { couleur: K.blanc, matiere: 'papier' }); f.p = [x, y + h - 0.08, z]; for (const p of ps) c.lier(f, p, 'languette');
  const n = max(2, floor(long / 0.75)), teintes = [K.corail, K.blanc, K.turquoise, K.jaune, K.violet, K.rose]; let k0 = c.r.entier(0, 5);
  for (let i = 0; i < n; i++) { const g = c.r.parmi(LINGE), t = c.r.entre(0.52, 0.66), k = teintes[k0++ % 6], v = c.plaque('linge', [t, t, EP], cap, [0, 0, 0], { couleur: k, matiere: 'papier', contour: g(0, 0, t, t), rz: c.r.entre(-0.06, 0.06), decor: k === K.blanc ? deuxFaces([d(rect(0, 0.02, t * 0.4, 0.07), K.bleu)]) : undefined }), o = monde(cap, [(i + 0.5) / n * long - long / 2, 0, 0]); v.p = [x + o[0], y + h - 0.08 - t / 2, z + o[2]]; c.lier(v, f, 'languette'); }
}
export function cheminee(c, sur, [x, y, z], { h = 0.9, l = 0.5, couleur = K.corail, pots = 1 } = {}) {
  const b = c.boite('cheminee', [l * (pots > 1 ? 1.5 : 1), h, l], AV, [x, y + h / 2, z], { couleur, rz: c.r.entre(-0.03, 0.03) }); c.lier(b, sur, 'plancher');
  const t = c.dalle('chapeau', l * (pots > 1 ? 1.5 : 1) + 0.16, l + 0.16, [x, y + h, z], { couleur: K.kraftClair, e: 0.08 }); c.lier(t, b, 'plancher');
  for (let i = 0; i < pots; i++) c.lier(c.tube('mitron', 0.2, 0.3, [x + (i - (pots - 1) / 2) * 0.34, y + h + 0.23, z], { couleur: K.bitume }), t, 'languette');
}
export function citerne(c, sur, [x, y, z], { diam = 1.35, couleur = K.kraft, toit = K.corail, pieds = 0.75 } = {}) {
  const s = c.dalle('citerne-socle', diam + 0.1, diam + 0.1, [x, y + pieds, z], { couleur: K.kraftClair });
  for (const [a, b] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) { const t = c.tube('citerne-pied', 0.11, pieds, [x + a * diam * 0.4, y + pieds / 2, z + b * diam * 0.4], { couleur: K.bitume, porteur: true }); c.lier(t, sur, 'plancher'); c.lier(t, s, 'plancher'); }
  const cu = c.tube('citerne', diam, diam * 0.95, [x, y + pieds + E + diam * 0.475, z], { couleur, matiere: 'ondule' }); c.lier(cu, s, 'plancher', { n: 2 }); let bas = cu, h = y + pieds + E + diam * 0.95;
  for (const [k, e] of [[1.16, 0.1], [0.78, 0.13], [0.36, 0.14]]) { const t = c.tube('citerne-toit', diam * k, e, [x, h + e / 2, z], { couleur: toit }); c.lier(t, bas, 'plancher'); bas = t; h += e; }
}
export function parasol(c, sur, [x, y, z], [a, b], ancre) {
  const m = c.tube('mat', 0.08, 1.35, [x, y + 0.675, z], { couleur: K.blanc, ancre }); if (sur) c.lier(m, sur, 'languette');
  const n = 8, R = 0.85, quartiers = []; for (let i = 0; i < n; i += 2) quartiers.push(d([[0, 0], [cos(i / n * 2 * PI) * R, sin(i / n * 2 * PI) * R], [cos((i + 1) / n * 2 * PI) * R, sin((i + 1) / n * 2 * PI) * R]], b));
  const t = c.dalle('parasol', R * 2, R * 2, [x, y + 1.35, z], { couleur: a, e: 0.05, contour: ovale(0, 0, R * 2, R * 2, n), decor: deuxFaces(quartiers), matiere: 'papier' }); c.lier(t, m, 'languette');
}
/** Petit édifice à toit plié : pigeonnier, cabanon d'escalier, lucarne pleine. */
export function cabanon(c, sur, [x, y, z], { l = 1, p = 0.9, h = 1, couleur, toit: [a, b] = [K.corail, K.rouge], decor = [], cap = AV, nom = 'cabanon', m = l * 0.32 }) {
  const pos = (u, Y, e) => { const o = monde(cap, [u, Y, e]); return [x + o[0], y + o[1], z + o[2]]; }, H = h + m, mettre = (q, w) => { q.p = w; return q; };
  const bo = mettre(c.boite(nom, [l - 0.1, h, p - 0.1], cap, [0, 0, 0], { couleur }), pos(0, h / 2, -0.03)); if (sur) c.lier(bo, sur, 'plancher', { n: 2 });
  const f = mettre(c.plaque(`${nom}-face`, [l, H, 0.08], cap, [0, 0, 0], { couleur, contour: [[-l / 2, -H / 2], [l / 2, -H / 2], [l / 2, H / 2 - m], [0, H / 2], [-l / 2, H / 2 - m]], decor }), pos(0, H / 2, p / 2 - 0.04)); c.lier(f, bo, 'plancher', { n: 2 });
  const g = []; for (const s of [1, -1]) { const t = c.pan(`${nom}-toit`, cap + s * PI / 2, { y0: h - 0.1, d0: l / 2 + 0.1 * l / 2 / m, y1: H, d1: 0, l: p + 0.24, e: 0.08, couleur: s > 0 ? a : b }); t.p = t.p.map((v, i) => v + [x, y, z][i]); c.lier(t, f, 'pli', { p: pos(s * l / 4, h + m / 2, p / 2 - 0.04) }); g.push(t); } c.lier(g[0], g[1], 'pli'); return f;
}

/* ---------- toits ---------- */
/** Toit plat : couverture, parapets, corniche. Rend la hauteur du dessus. */
export function toitPlat(c, b, { couleur = K.creme, parapet, corniche = K.kraft, h = 0.42, decor = [], creneaux }) {
  const { L, P, haut: y } = b, s = c.dalle('couverture', L, P, [0, y, 0], { couleur, dos: K.kraft, decor, porteur: true }), Y = y + E;
  for (const cap of [AV, AR, DR, GA]) c.lier(s, b.mur(cap), 'plancher', { n: 2 });
  for (const cap of [AV, AR, DR, GA]) {
    const fa = cap === AV || cap === AR, w = fa ? L : P - 2 * E, H = cap === AV && creneaux ? h + 0.35 : h;
    const q = c.plaque('parapet', [w, H, E], cap, [0, Y + H / 2, (fa ? P : L) / 2 - E / 2], { couleur: parapet, contour: cap === AV && creneaux ? creneaux(w, H) : undefined, decor: [d(rect(0, H / 2 - 0.05, cap === AV && creneaux ? 0.01 : w - 0.02, 0.08), K.creme)] }); c.lier(q, s, 'plancher', { n: 2 });
    if (fa || cap === DR || cap === GA) { const k = c.boite('corniche', [w + (fa ? 0.26 : 0.24), 0.14, 0.15], cap, [0, y + 0.05, (fa ? P : L) / 2 + 0.075], { couleur: corniche }); c.lier(k, s, 'plancher', { n: 2 }); }
  }
  return { y: Y, sur: s };
}
/** Toit à deux pans. `axe` : côté du pignon. `gradins` ou `contour` donnent un pignon de façade qui dépasse. */
export function toitPignon(c, b, { axe = AV, m, deb = axe === AV ? 0.2 : 0.34, av = axe === AV ? 0.28 : 0.2, couleurs: [c1, c2], faitage = K.kraft, mur, decor = () => [], ecailles, lignes, gradins, coupes = 2, matiere = 'ondule' }) {
  const [W, D] = axe === AV ? [b.L, b.P] : [b.P, b.L], y = b.haut, pente = m / (W / 2), pans = {}, pig = {};
  for (const cap of [axe, axe === AV ? AR : GA]) {
    const gr = gradins && cap === AV, G = m + (gr ? 0.55 : 0), ct = gr ? marchesDe(W, G, 5) : [[-W / 2, -m / 2], [W / 2, -m / 2], [0.02, m / 2], [-0.02, m / 2]];
    const g = pig[cap === axe ? 1 : -1] = c.plaque('pignon', [W, G, E], cap, [0, y + G / 2, D / 2 - E / 2], { couleur: mur, dos: mur, contour: ct, decor: decor(cap, W, G, m), porteur: true }); c.lier(g, b.mur(cap), 'mur', { n: 2, p: undefined });
  }
  const f0 = -D / 2 - av, f1 = gradins ? D / 2 - E - 0.01 : D / 2 + av, lp = (f1 - f0) / coupes;
  for (const s of [1, -1]) {
    const cap = axe + s * PI / 2, liste = pans[s] = [];
    for (let k = 0; k < coupes; k++) {
      const u = -s * (f0 + lp * (k + 0.5)), long = hypot(W / 2 + deb, m + pente * deb), dec = [];
      if (ecailles) { const R = floor(long / 0.42), q = long / R; for (let i = 0; i < R; i++) dec.push(d(festons(0, -long / 2 + q * (i + 0.5) + 0.03, lp - 0.06, q * 1.02, max(3, round(lp / 0.34))), ecailles[(i + k) % ecailles.length])); }
      if (lignes) for (let i = 1; i < 7; i++) dec.push(d(rect(c.r.entre(-0.06, 0.06), -long / 2 + long * i / 7, lp * c.r.entre(0.66, 0.84), 0.06), lignes));
      const p = c.pan('pan', cap, { y0: y - pente * deb, d0: W / 2 + deb, y1: y + m, d1: 0, u, l: lp - 0.015, couleur: s > 0 ? c1 : c2, matiere, decor: dec, e: matiere === 'ondule' ? EO : E });
      for (const [q, f] of [[1, D / 2 - E / 2], [-1, -D / 2 + E / 2]]) if (f > f0 + lp * k && f < f0 + lp * (k + 1) + (gradins ? E : 0)) for (const t of [0.3, 0.75]) c.lier(p, pig[q], 'plancher', { p: monde(cap, [-s * f, y + m * t, W / 2 * (1 - t)]) });
      const cote = b.mur(axe === AV ? (s > 0 ? DR : GA) : (s > 0 ? AR : AV)); c.lier(p, cote, 'plancher', { p: monde(cap, [u * 0.9, y, W / 2 - 0.03]) });
      if (k) c.lier(p, liste[k - 1], 'languette'); liste.push(p);
    }
  }
  const ep = (matiere === 'ondule' ? EO : E) * hypot(1, pente), fa = [1, -1].map(s => c.pan('faitage', axe + s * PI / 2, { y0: y + m + ep - pente * 0.24, d0: 0.24, y1: y + m + ep, d1: 0, u: -s * (f0 + f1) / 2, l: f1 - f0 - 0.04, e: 0.06, couleur: faitage }));
  c.lier(fa[0], fa[1], 'pli', { n: 2 }); fa.forEach((f, i) => pans[i ? -1 : 1].forEach(p => c.lier(f, p, 'languette')));
  return { y: y + m, pans, pente, axe, W, /** hauteur de la couverture à l'écart `e` du faîtage */ a: e => y + m - pente * abs(e) + ep * 0.9, sur: (s, k = 0) => pans[s][k], pignons: pig };
}
function marchesDe(W, H, n) { const g = [], q = W / 2 / (n + 0.4), h = H / n; for (let i = 0; i < n; i++) g.push([W / 2 - q * i, -H / 2 + h * i + (i ? 0 : 0)], [W / 2 - q * i, -H / 2 + h * (i + 1)]); return [...g, ...g.slice().reverse().map(([x, y]) => [-x, y])]; }
/** Toit en berceau : facettes pliées sur deux pignons ronds. */
export function toitRond(c, b, { m, couleurs, mur, decor = () => [], n = 6, av = 0.22 }) {
  const { L, P, haut: y } = b, R = L / 2, arc = Array.from({ length: n + 1 }, (_, i) => { const a = i / n * PI; return [cos(a) * R, sin(a) * m]; }), pig = {};
  for (const cap of [AV, AR]) { const g = pig[cap] = c.plaque('pignon', [L, m, E], cap, [0, y + m / 2, P / 2 - E / 2], { couleur: mur, dos: mur, contour: arc.map(([u, v]) => [u, v - m / 2]), decor: decor(cap, L, m), porteur: true }); c.lier(g, b.mur(cap), 'mur', { n: 2 }); }
  let avantP = null; const pans = [];
  for (let i = 0; i < n; i++) {
    const [d0, h0] = arc[i], [d1, h1] = arc[i + 1], p = c.pan('pan', DR, { y0: y + h0, d0, y1: y + h1, d1, l: P + 2 * av, e: E, couleur: couleurs[i % couleurs.length], matiere: 'carton' });
    for (const cap of [AV, AR]) c.lier(p, pig[cap], 'plancher', { p: [(d0 + d1) / 2, y + (h0 + h1) / 2, (cap === AV ? 1 : -1) * (P / 2 - E / 2)] });
    if (avantP) c.lier(p, avantP, 'pli', { n: 2 }); avantP = p; pans.push(p);
  }
  c.lier(pans[0], b.mur(DR), 'plancher'); c.lier(pans[n - 1], b.mur(GA), 'plancher'); return { y: y + m, pans };
}
/** Mansarde : quatre pans raides, un dessus plat, des lucarnes devant et derrière. */
export function mansarde(c, b, { m = 1.45, rentre = 0.62, couleur, dessus, mur, toit, lucarnes = 2, ecailles, fenetre = K.bleu }) {
  const { L, P, haut: y } = b, pans = {};
  const s = c.dalle('dessus', L - 2 * rentre + 0.3, P - 2 * rentre + 0.3, [0, y + m, 0], { couleur: dessus, decor: [d(c.main(rect(0, 0, L - 2 * rentre - 0.2, P - 2 * rentre - 0.2), 0.03), K.creme)] });
  for (const cap of [AV, AR, DR, GA]) {
    const fa = cap === AV || cap === AR, w = fa ? L : P, D = (fa ? P : L) / 2, H = hypot(m + 0.1, rentre + 0.04), dec = [];
    if (ecailles) for (let i = 0, n = 4; i < n; i++) { const t = (i + 0.5) / n, l = w - 2 * rentre * t - 0.1; dec.push(d(festons(0, -H / 2 + H * t, l, H / n * 1.02, max(4, round(l / 0.4))), ecailles[i % ecailles.length])); }
    const p = pans[cap] = c.pan('brisis', cap, { y0: y - 0.1, d0: D + 0.04, y1: y + m, d1: D - rentre, l: w + 0.2, e: E, couleur, contour: [[-w / 2 - 0.1, -H / 2], [w / 2 + 0.1, -H / 2], [w / 2 - rentre + 0.1, H / 2], [-w / 2 + rentre - 0.1, H / 2]], decor: dec, porteur: true });
    c.lier(p, b.mur(cap), 'mur', { n: 2, p: undefined }); c.lier(p, s, 'plancher', { n: 2 });
  }
  for (const cap of [DR, GA]) for (const f of [AV, AR]) { const o = [(cap === DR ? 1 : -1) * (L / 2 - rentre / 2), y + m / 2, (f === AV ? 1 : -1) * (P / 2 - rentre / 2)]; c.lier(pans[cap], pans[f], 'plancher', { p: o }); }
  for (const cap of [AV, AR]) for (let i = 0; i < lucarnes; i++) { const u = ((i + 0.5) / lucarnes - 0.5) * (L - 1.3), o = monde(cap, [u, 0, P / 2 - 0.42]); cabanon(c, pans[cap], [o[0], y + 0.12, o[2]], { l: 0.85, p: 0.95, h: 0.78, couleur: mur, toit, cap, nom: 'lucarne', decor: [d(c.main(rect(0, -0.14, 0.46, 0.58)), fenetre), d(rect(0, -0.14, 0.05, 0.58), K.creme), d(rect(0, -0.08, 0.46, 0.05), K.creme)] }); }
  return { y: y + m + E, sur: s, pans };
}
/** Toit d'atelier en dents de scie : verrière dressée, pan qui redescend derrière. */
export function sheds(c, b, { n = 3, m = 1.15, couleurs, verre, mur }) {
  const { L, P, haut: y } = b, q = P / n, s = c.dalle('couverture', L, P, [0, y, 0], { couleur: K.kraftClair, porteur: true }); for (const cap of [AV, AR, DR, GA]) c.lier(s, b.mur(cap), 'plancher', { n: 2 });
  const Y = y + E, pans = [];
  for (let i = 0; i < n; i++) {
    const z1 = P / 2 - q * i, z0 = z1 - q, baies = rangee(L, { lf: 0.7, hf: m - 0.34, y: 0.02, marge: 0.2, vide: 0.16 });
    const v = c.plaque('verriere', [L, m, E], AV, [0, Y + m / 2, z1 - E / 2], { couleur: mur, decor: baies.flatMap((a, k) => [d(c.main(rect(a.x, a.y, a.l, a.h)), verre[(k + i) % verre.length]), d(rect(a.x, a.y, 0.045, a.h), K.creme)]) }); c.lier(v, s, 'plancher', { n: 2 });
    const p = c.pan('pan', AR, { y0: Y, d0: -z0, y1: Y + m, d1: -z1 + 0.02, l: L + 0.2, couleur: couleurs[i % couleurs.length], matiere: 'ondule', e: EO * 0.7 }); c.lier(p, s, 'plancher', { n: 2 }); c.lier(p, v, 'pli', { n: 2, p: undefined }); pans.push(p);
    for (const cap of [DR, GA]) { const g = (cap === DR ? 1 : -1) * q / 2, t = c.plaque('dent', [q - E, m - 0.03, E], cap, [0, 0, 0], { couleur: mur, contour: [[-q / 2 + E / 2, -m / 2 + 0.02], [q / 2 - E / 2, -m / 2 + 0.02], [-Math.sign(g) * (q / 2 - E / 2), m / 2 - 0.06]] }); t.p = [(cap === DR ? 1 : -1) * (L / 2 - E / 2), Y + m / 2 - 0.02, (z0 + z1) / 2 - E / 2]; c.lier(t, s, 'plancher'); c.lier(t, v, 'plancher'); }
  }
  return { y: Y + m, pans, sur: s };
}
/** Façon d'un dos : gouttière en deux bouts, appentis ou rien. */
export function gouttiere(c, b, { x, couleur = K.gris }) { const k = b.h.length; for (let i = 0; i < k; i += 2) { const h = b.h[i] + (b.h[i + 1] ?? 0); c.lier(c.tube('descente', 0.13, h - 0.03, [x, b.bas(i) + h / 2, -b.P / 2 - 0.07], { couleur }), b.etage(AR, i), 'languette'); if (b.h[i + 1]) c.lier(`descente${i ? `-${i / 2 + 1}` : ''}`, b.etage(AR, i + 1), 'languette', { p: [x, b.bas(i + 1) + 0.6, -b.P / 2] }); } }
export function appentis(c, b, { x, l = 1.9, p = 1, h = 1.15, couleur, toit }) {
  const D = b.P / 2, mur = b.etage(AR, 0), f = c.plaque('appentis', [l, h, 0.1], AR, [-x, h / 2, D + p - 0.05], { couleur, ancre: true, decor: [d(c.main(rect(-l * 0.2, -0.06, 0.55, h - 0.16)), K.kraftClair), d(ovale(-l * 0.2 + 0.18, -0.08, 0.07, 0.07, 7), K.bitume), d(c.main(rect(l * 0.25, 0.12, 0.46, 0.4)), K.bleu), d(rect(l * 0.25, 0.12, 0.04, 0.4), K.creme)] });
  for (const s of [-1, 1]) { const j = c.plaque('appentis-joue', [p - 0.1, h + 0.3, 0.08], DR, [0, 0, 0], { couleur, ancre: true, contour: [[-(p - 0.1) / 2, -(h + 0.3) / 2], [(p - 0.1) / 2, -(h + 0.3) / 2], [(p - 0.1) / 2, h / 2 - 0.15], [-(p - 0.1) / 2, (h + 0.3) / 2]] }); j.p = [x + s * (l / 2 - 0.04), (h + 0.3) / 2, -D - (p - 0.1) / 2]; c.lier(j, f, 'plancher'); c.lier(j, mur, 'plancher'); }
  const t = c.pan('appentis-toit', AR, { y0: h - 0.05, d0: D + p + 0.16, y1: h + 0.36, d1: D, u: -x, l: l + 0.25, e: 0.14, couleur: toit, matiere: 'ondule' }); c.lier(t, mur, 'plancher'); c.lier(t, f, 'plancher');
}
