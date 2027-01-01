/* Découper dans du papier pour l'affichage : feuilles, lettres, vignettes, dessinées une fois sur des toiles fixes. Même couleurs que la ville. */
import { COULEURS as C, hasard } from '../socle/commun.js';

/* Lettres taillées au cutter, dans une case de 10 sur 14 : contour, puis trous. Aucune police à charger. */
const P = s => s.split('|').map(c => c.trim().split(/\s+/).map(p => p.split(',').map(Number)));
const O = '2.8,0 7.2,0 10,2.8 10,11.2 7.2,14 2.8,14 0,11.2 0,2.8|4,3 6,3 6.8,4 6.8,10 6,11 4,11 3.2,10 3.2,4';
const LETTRES = Object.fromEntries(Object.entries({
  A: '0,14 3,0 7,0 10,14 6.8,14 6.3,11.2 3.7,11.2 3.2,14|4.2,8.4 5.8,8.4 5,3.6', B: '0,0 7,0 9.3,2 9.3,5 8,6.8 10,8.6 10,12 7.5,14 0,14|3.2,2.8 6.2,2.8 6.2,5.4 3.2,5.4|3.2,8.2 6.8,8.2 6.8,11.2 3.2,11.2',
  C: '3,0 8,0 10,2.6 10,5 6.8,5 6.8,3 3.3,3 3.3,11 6.8,11 6.8,9 10,9 10,11.6 8,14 2.5,14 0,11.5 0,2.8', D: '0,0 6.5,0 10,3.5 10,10.5 6.5,14 0,14|3.2,3 5.5,3 6.8,4.6 6.8,9.4 5.5,11 3.2,11',
  E: '0,0 9,0 9,3 3.2,3 3.2,5.5 8,5.5 8,8.4 3.2,8.4 3.2,11 9.2,11 9.2,14 0,14', F: '0,0 9,0 9,3 3.2,3 3.2,5.8 8,5.8 8,8.7 3.2,8.7 3.2,14 0,14',
  G: '2.6,0 8,0 10,2.4 10,4.4 6.8,4.4 6.8,3 3.3,3 3.3,11 6.8,11 6.8,9.4 5.2,9.4 5.2,6.8 10,6.8 10,14 2.5,14 0,11.5 0,2.6', H: '0,0 3.2,0 3.2,5.4 6.8,5.4 6.8,0 10,0 10,14 6.8,14 6.8,8.4 3.2,8.4 3.2,14 0,14',
  I: '0,0 3.4,0 3.3,14 0.1,14', J: '4.8,0 8,0 8,11.6 5.8,14 1.8,14 0,12 0,9.4 3,9.4 3,11 4.8,11', K: '0,0 3.2,0 3.2,5 6.4,0 10,0 5.9,6.7 10,14 6.3,14 3.2,8.8 3.2,14 0,14', L: '0,0 3.2,0 3.2,11 8.6,11 8.6,14 0,14',
  M: '0,0 3.4,0 6,5.4 8.6,0 12,0 12,14 8.9,14 8.9,6.2 6,11 3.1,6.2 3.1,14 0,14', N: '0,0 3.2,0 6.9,7.6 6.9,0 10,0 10,14 6.9,14 3.1,6.4 3.1,14 0,14', O, Q: O.replace('10,11.2 7.2,14', '10,10.8 9,12 10.8,14 6.6,14'),
  P: '0,0 7.2,0 10,2.6 10,6.6 7.2,9.2 3.2,9.2 3.2,14 0,14|3.2,3 6.3,3 6.8,3.6 6.8,5.8 6.3,6.4 3.2,6.4', R: '0,0 7.2,0 10,2.6 10,6 8,8.2 10.2,14 6.8,14 5,8.9 3.2,8.9 3.2,14 0,14|3.2,3 6.3,3 6.8,3.6 6.8,5.6 6.3,6.2 3.2,6.2',
  S: '2.6,0 9.4,0 9.4,3 3.4,3 3.2,5.3 7.4,5.3 10,7.6 10,11.6 7.4,14 0.4,14 0.4,11 6.6,11 6.8,8.4 2.6,8.4 0,6 0,2.6', T: '0,0 10,0 10,3 6.6,3 6.6,14 3.4,14 3.4,3 0,3', U: '0,0 3.2,0 3.2,10.4 4,11 6,11 6.8,10.4 6.8,0 10,0 10,11.4 7.2,14 2.8,14 0,11.4',
  V: '0,0 3.3,0 5,9 6.7,0 10,0 6.8,14 3.2,14', W: '0,0 3.1,0 4.1,8.4 5.5,3 7.5,3 8.9,8.4 9.9,0 13,0 10.8,14 7.8,14 6.5,8.6 5.2,14 2.2,14', X: '0,0 3.6,0 5,3.8 6.4,0 10,0 6.9,7 10,14 6.4,14 5,10.2 3.6,14 0,14 3.1,7', Y: '0,0 3.4,0 5,4.6 6.6,0 10,0 6.6,8.2 6.6,14 3.4,14 3.4,8.2', Z: '0,0 9.6,0 9.6,3 4,11 9.8,11 9.8,14 0,14 0,11 5.6,3 0,3',
  0: O, 1: '1.4,0 5.4,0 5.4,14 2.2,14 2.2,3.4 0,3.8 0,1.2', 2: '0.4,0 7.4,0 9.8,2.4 9.8,6 4,11 10,11 10,14 0,14 0,10.6 6.6,5 6.6,3 0.4,3', 3: '0.2,0 7.4,0 9.6,2.2 9.6,5.4 8.2,6.9 10,8.6 10,11.8 7.6,14 0.2,14 0.2,11 6.6,11 6.6,8.4 2.4,8.4 2.4,5.6 6.4,5.6 6.4,3 0.2,3',
  4: '4,0 7.2,0 3.7,8 6,8 6,5 9,5 9,8 10.4,8 10.4,10.8 9,10.8 9,14 6,14 6,10.8 0,10.8 0,8.4', 5: '0.4,0 9.4,0 9.4,3 3.4,3 3.4,5 7.4,5 10,7.4 10,11.4 7.4,14 0.2,14 0.2,11 6.6,11 6.8,8 0.4,8', 6: '3,0 8.6,0 8.6,3 3.6,3 3.3,5.2 7.4,5.2 10,7.6 10,11.4 7.4,14 2.6,14 0,11.4 0,2.8|3.2,8 6.4,8 6.8,8.6 6.8,10.8 6.4,11.2 3.2,11.2',
  7: '0,0 10,0 10,3 5.4,14 2,14 6.4,3 0,3', 8: '2.6,0 7.4,0 9.6,2 9.6,5.4 8.3,6.9 10,8.6 10,12 7.6,14 2.4,14 0,12 0,8.6 1.7,6.9 0.4,5.4 0.4,2|3.5,2.8 6.5,2.8 6.5,5.4 3.5,5.4|3.2,8.2 6.8,8.2 6.8,11.2 3.2,11.2', 9: '2.6,0 7.4,0 10,2.6 10,11.2 7,14 1.4,14 1.4,11 6.4,11 6.7,8.8 2.6,8.8 0,6.4 0,2.6|3.2,3.2 6.8,3.2 6.8,6 3.2,6',
  '×': '0.4,5 2.4,3 5,5.8 7.6,3 9.6,5 6.9,7.7 9.6,10.4 7.6,12.4 5,9.6 2.4,12.4 0.4,10.4 3.1,7.7', '!': '0.2,0 3.6,0 3,9 0.8,9|0.4,10.8 3.4,10.8 3.4,14 0.4,14', '’': '0.4,0 3.4,0 2.4,4.6 0.2,4.6', '-': '0,5.8 5.6,5.8 5.6,8.6 0,8.6',
}).map(([k, v]) => [k, P(v)]));
const ACCENTS = { '\u0301': [[[3.8, -1.2], [5.2, -4.4], [8.4, -4], [6.2, -1.1]]], '\u0300': [[[6.2, -1.2], [4.8, -4.4], [1.6, -4], [3.8, -1.1]]], '\u0302': [[[1.8, -1.1], [3.8, -4.4], [6.2, -4.4], [8.2, -1.1], [6, -1.1], [5, -2.6], [4, -1.1]]], '\u0327': [[[4, 14.6], [6.4, 14.6], [5.6, 17.4], [3.2, 17]]] };

let grain = null;
function motif(c) {                                                    // fibres du papier, une fois pour toutes
  if (!grain) {
    grain = document.createElement('canvas'); grain.width = grain.height = 220; const g = grain.getContext('2d'), h = hasard(5);
    for (let i = 0; i < 5200; i++) { g.fillStyle = h() < 0.5 ? `rgba(255,255,255,${h.entre(0.02, 0.1)})` : `rgba(70,45,25,${h.entre(0.02, 0.085)})`; g.fillRect(h() * 220, h() * 220, h.entre(0.6, 2), h.entre(0.6, 2)); }
    g.lineWidth = 0.6; for (let i = 0; i < 170; i++) { const x = h() * 220, y = h() * 220, a = h() * 6.3; g.strokeStyle = h() < 0.6 ? 'rgba(255,255,255,.16)' : 'rgba(80,50,30,.1)'; g.beginPath(); g.moveTo(x, y); g.quadraticCurveTo(x + Math.cos(a) * 5, y + Math.sin(a) * 5, x + Math.cos(a + 0.5) * 11, y + Math.sin(a + 0.5) * 11); g.stroke(); }
  }
  return c.createPattern(grain, 'repeat');
}
const tracer = (c, contours) => { c.beginPath(); for (const k of contours) { k.forEach(([x, y], i) => i ? c.lineTo(x, y) : c.moveTo(x, y)); c.closePath(); } };

/** Pose une feuille : ombre, épaisseur kraft, couleur, fibres, arête claire du côté du soleil. */
export function feuille(c, contours, couleur, { epais = 2, ombre = 5, tranche = C.kraft, lumiere = 1 } = {}) {
  if (typeof contours[0][0] === 'number') contours = [contours];
  c.save(); c.shadowColor = 'rgba(52,34,20,.42)'; c.shadowBlur = ombre * 1.5 * (devicePixelRatio || 1); c.shadowOffsetX = ombre * 0.5 * (devicePixelRatio || 1); c.shadowOffsetY = ombre * 0.8 * (devicePixelRatio || 1);
  c.fillStyle = tranche; c.translate(0, epais); tracer(c, contours); c.fill('evenodd'); c.restore();
  if (epais > 1) { c.save(); c.fillStyle = tranche; for (let e = epais - 1; e > 0; e--) { c.translate(0, 1); tracer(c, contours); c.fill('evenodd'); } c.restore(); }
  c.save(); tracer(c, contours); c.fillStyle = couleur; c.fill('evenodd'); c.clip('evenodd'); c.fillStyle = motif(c); c.fill('evenodd');
  const y = contours[0].map(p => p[1]), g = c.createLinearGradient(0, Math.min(...y), 0, Math.max(...y)); g.addColorStop(0, `rgba(255,250,235,${0.16 * lumiere})`); g.addColorStop(1, `rgba(60,35,20,${0.1 * lumiere})`); c.fillStyle = g; c.fill('evenodd');
  c.strokeStyle = 'rgba(255,255,255,.55)'; c.lineWidth = 1.6; c.translate(0.5, 0.9); tracer(c, contours); c.stroke(); c.restore();
}
/** Rectangle coupé à la main : coins qui ne tombent pas juste, côtés faits de quelques coups de ciseaux. */
export function coupe(x, y, l, h, r, ecart = 3) {
  const pts = [], cote = (ax, ay, bx, by, n) => { for (let i = 0; i < n; i++) { const t = (i + (i ? r.entre(-0.2, 0.2) : 0)) / n; pts.push([ax + (bx - ax) * t + r.entre(-ecart, ecart) * (by !== ay || !i ? 1 : 0.4), ay + (by - ay) * t + r.entre(-ecart, ecart) * (bx !== ax || !i ? 1 : 0.4)]); } };
  const nx = Math.max(1, Math.round(l / 150)), ny = Math.max(1, Math.round(h / 150)); cote(x, y, x + l, y, nx); cote(x + l, y, x + l, y + h, ny); cote(x + l, y + h, x, y + h, nx); cote(x, y + h, x, y, ny); return pts;
}
/** Bande dont le bas est déchiré : la déchirure montre le cœur clair du papier. */
export function dechire(c, x, y, l, h, couleur, r) {
  const bas = [], coeur = []; for (let i = 0, n = Math.ceil(l / 7); i <= n; i++) { const k = x + l * (1 - i / n), d = r.entre(-3, 3) + Math.sin(i * 0.7) * 2; bas.push([k, y + h - 7 + d]); coeur.push([k + r.entre(-1.5, 1.5), y + h + d + r.entre(-2, 2)]); }
  const haut = [[x, y + r.entre(-2, 2)], [x + l, y + r.entre(-2, 2)]]; feuille(c, [...haut, ...coeur], '#fbf6ec', { epais: 1, tranche: '#d9cdb8' }); feuille(c, [...haut, ...bas], couleur, { epais: 0, ombre: 0 });
}
/** Chant de carton ondulé : deux peaux et la vague entre les deux. */
export function ondule(c, x, y, l, h = 7) { c.save(); c.fillStyle = '#8f6540'; c.fillRect(x, y, l, h); c.strokeStyle = C.kraftClair; c.lineWidth = 1.5; c.beginPath(); for (let i = 0; i <= l; i += 1.5) c.lineTo(x + i, y + h / 2 + Math.sin(i * 0.75) * (h / 2 - 1.3)); c.stroke(); c.strokeStyle = '#dcb78d'; c.lineWidth = 1.4; c.strokeRect(x, y, l, h); c.restore(); }

const decomposer = t => [...t.toUpperCase().replace(/'/g, '’').normalize('NFD')].reduce((l, x) => { if (ACCENTS[x]) l.at(-1)?.acc.push(x); else l.push({ x, acc: [] }); return l; }, []);
const chasse = x => x === ' ' ? 5 : Math.max(...(LETTRES[x] ?? LETTRES['-'])[0].map(p => p[0]));
export const largeur = (t, h, ecart = 1.7) => decomposer(t).reduce((l, g) => l + (chasse(g.x) + ecart) * h / 14, -ecart * h / 14);
/** Un mot en lettres découpées, chacune un peu de travers. `couleurs` tourne de lettre en lettre. */
export function lettres(c, texte, x, y, h, couleurs, { graine = texte, ecart = 1.7, travers = 1, ...o } = {}) {
  const r = hasard(graine), k = h / 14; let i = 0;
  for (const { x: l, acc } of decomposer(texte)) {
    const w = chasse(l); if (l !== ' ') {
      const a = r.entre(-0.055, 0.055) * travers, dy = r.entre(-0.5, 0.5) * travers, co = Math.cos(a), si = Math.sin(a), pose = ([u, v]) => { u += r.entre(-0.16, 0.16) - w / 2; v += r.entre(-0.16, 0.16) - 7; return [x + (w / 2 + u * co - v * si) * k, y + (7 + dy + u * si + v * co) * k]; };
      const coul = couleurs[i++ % couleurs.length], g = LETTRES[l] ?? LETTRES['-']; feuille(c, g.map(p => p.map(pose)), coul, o); for (const q of acc) feuille(c, ACCENTS[q].map(p => p.map(pose)), coul, o);
    } x += (w + ecart) * k;
  }
}

/* Vignettes des fléaux, dans un carré de 100. */
const V = {
  meteore(c, f) {
    for (const [p, k] of [[[[36, 44], [88, 2], [80, 22], [98, 20], [58, 66]], C.rouge], [[[34, 46], [72, 6], [68, 24], [90, 26], [52, 64]], C.orange], [[[38, 48], [66, 20], [64, 34], [78, 34], [50, 60]], C.jaune]]) f(p, k);
    const r = hasard(4), o = [], i = []; for (let n = 0; n < 11; n++) { const a = n / 11 * 6.283; o.push([36 + Math.cos(a) * r.entre(25, 29), 64 + Math.sin(a) * r.entre(25, 29)]); i.push([36 + Math.cos(a + 0.3) * r.entre(9, 17), 64 + Math.sin(a + 0.3) * r.entre(9, 17)]); }
    f(o, C.orange); o.forEach((p, n) => { const q = o[(n + 1) % 11]; c.fillStyle = ['#d9482fcc', '#f4a24788', '#ee7657bb', '#c9402fcc', '#ffc26a77'][n % 5]; c.beginPath(); c.moveTo(...p); c.lineTo(...q); c.lineTo(...i[n]); c.fill(); c.strokeStyle = 'rgba(255,225,180,.5)'; c.lineWidth = 0.7; c.stroke(); });
  },
  averse(c, f) {
    for (const [x, y, k] of [[62, 24, 0.62], [20, 40, 0.72], [56, 68, 1]]) { const q = l => l.map(([a, b]) => [x + a * k, y + b * k]); f(q([[-14, -6], [20, -36], [18, -22], [36, -24], [10, 12]]), C.rouge); f(q([[-8, -4], [18, -24], [17, -14], [27, -15], [8, 8]]), C.jaune); f(q([[-18, 2], [-10, -13], [4, -14], [14, -3], [12, 12], [-1, 18], [-14, 14]]), C.orange); f(q([[-14, 4], [-6, -4], [2, 6], [-5, 14]]), C.corail); }
  },
  tornade(c, f) { [[50, 14, 43, 9], [54, 30, 34, 8.5], [48, 45, 26, 8], [52, 59, 18, 7], [47, 72, 11.5, 6.5], [50, 84, 6, 6]].forEach(([x, y, l, h], i) => f([[x - l, y - h * 0.5], [x - l * 0.3, y - h], [x + l * 0.95, y - h * 0.7], [x + l, y + h * 0.3], [x + l * 0.2, y + h], [x - l * 0.9, y + h * 0.7]], [C.blanc, '#d8cfe0', C.violet, '#e9e2ec', C.violet, C.blanc][i])); f([[12, 60], [20, 56], [22, 64], [14, 68]], C.corail); f([[78, 66], [88, 70], [82, 77]], C.turquoise); f([[24, 82], [32, 80], [31, 88]], C.jaune); },
  seisme(c, f) { f([[20, 20], [44, 13], [52, 56], [28, 62]], C.corail); for (const [x, y] of [[26, 24], [36, 21], [29, 38], [39, 35]]) f([[x, y], [x + 6, y - 1.5], [x + 8, y + 7], [x + 2, y + 8.5]], C.bleu); f([[62, 30], [84, 36], [76, 66], [56, 60]], C.vert); f([[2, 62], [40, 52], [47, 64], [39, 74], [50, 84], [44, 98], [4, 96]], C.kraft); f([[55, 54], [98, 62], [97, 96], [56, 98], [63, 84], [52, 74], [61, 64]], C.kraftClair); },
  foudre(c, f) { f([[56, 30], [76, 30], [62, 54], [78, 54], [36, 98], [46, 66], [30, 66]], C.jaune); const r = hasard(8); for (const [x, y, q] of [[24, 30, 17], [74, 28, 18], [48, 22, 22]]) { const p = []; for (let n = 0; n < 16; n++) { const a = n / 16 * 6.283, s = q * r.entre(0.88, 1.08); p.push([x + Math.cos(a) * s * 1.15, y + Math.sin(a) * s * 0.85]); } f(p, x === 48 ? C.blanc : '#dfe3e6'); } },
  vague(c, f) { f([[2, 96], [2, 56], [16, 30], [40, 12], [66, 12], [86, 28], [88, 46], [76, 38], [62, 36], [54, 48], [60, 66], [78, 78], [98, 80], [98, 96]], C.bleuFonce); f([[2, 97], [2, 68], [18, 42], [38, 26], [56, 23], [44, 36], [42, 54], [50, 74], [70, 86], [98, 87], [98, 97]], C.mer); f([[2, 98], [4, 80], [20, 62], [30, 58], [32, 76], [46, 90], [98, 93], [98, 98]], C.turquoise); f([[60, 8], [74, 10], [90, 24], [94, 42], [87, 50], [84, 36], [74, 24], [60, 18]], C.blanc); },
  toit(c, f) { f([[10, 46], [84, 40], [92, 62], [14, 70]], '#dedbd5'); f([[10, 46], [84, 40], [84, 47], [11, 53]], C.blanc); f([[14, 70], [92, 62], [90, 96], [18, 97]], C.corail); f([[30, 76], [42, 75], [42, 88], [31, 89]], C.bleu); f([[58, 73], [70, 72], [70, 85], [59, 86]], C.bleu); },
  ciel(c, f) { f([[10, 58], [30, 48], [52, 60], [32, 72]], C.corail); f([[36, 78], [56, 64], [80, 76], [60, 92]], C.vert); f([[56, 50], [72, 42], [92, 54], [74, 64]], C.jaune); f([[50, 4], [70, 24], [58, 24], [58, 42], [42, 42], [42, 24], [30, 24]], C.blanc); },
  refaire(c, f) { f([[22, 50], [50, 24], [78, 48], [78, 92], [22, 92]], C.jaune); f([[12, 52], [50, 14], [88, 50], [80, 58], [50, 29], [20, 60]], C.rouge); f([[42, 92], [42, 66], [58, 66], [58, 92]], C.bleu); },
  pause(c, f) { f([[22, 16], [42, 15], [43, 84], [23, 85]], C.blanc); f([[58, 15], [78, 16], [77, 85], [58, 84]], C.blanc); },
};
export const VIGNETTES = Object.keys(V);
export function vignette(c, nom, x, y, t) { const k = t / 100; V[nom]?.(pinceau(c, x, y, k), (p, coul) => feuille(c, p.map(([u, v]) => [x + u * k, y + v * k]), coul, { epais: Math.max(1, Math.round(k * 1.6)), ombre: Math.max(1.5, k * 2.6) })); }
/* Le météore trace aussi à main levée : même repère de 100. */
const pinceau = (c, x, y, k) => ({ set fillStyle(v) { c.fillStyle = v; }, set strokeStyle(v) { c.strokeStyle = v; }, set lineWidth(v) { c.lineWidth = v * k; }, beginPath: () => c.beginPath(), moveTo: (a, b) => c.moveTo(x + a * k, y + b * k), lineTo: (a, b) => c.lineTo(x + a * k, y + b * k), fill: () => c.fill(), stroke: () => c.stroke() });
export function etoile(c, x, y, r, pleine, graine = 1) { const h = hasard(graine), p = []; for (let i = 0; i < 10; i++) { const a = -Math.PI / 2 + i * Math.PI / 5, q = r * (i % 2 ? 0.5 : 1) * h.entre(0.94, 1.06); p.push([x + Math.cos(a) * q, y + Math.sin(a) * q]); } feuille(c, p, pleine ? C.jaune : '#d8c8ae', pleine ? { epais: Math.max(1, Math.round(r / 12)), ombre: r / 6 } : { epais: 0, ombre: 0 }); }

/** Une balise habillée d'une toile. `dessiner(c, l, h)` travaille en pixels de page ; M pixels de marge laissent sortir ombres et coins. */
const M = 16;
export function decoupe(balise, classe, dessiner, attributs = {}) {
  const e = document.createElement(balise), t = document.createElement('canvas'); e.className = `dc ${classe}`; for (const k in attributs) e.setAttribute(k, attributs[k]); t.setAttribute('aria-hidden', 'true'); e.append(t); let l = 0, h = 0;
  e.redessiner = () => { if (!l || !h) return; const d = Math.min(3, devicePixelRatio || 1); t.width = Math.ceil((l + 2 * M) * d); t.height = Math.ceil((h + 2 * M) * d); t.style.width = `${l + 2 * M}px`; t.style.height = `${h + 2 * M}px`; const c = t.getContext('2d'); c.scale(d, d); c.translate(M, M); dessiner(c, l, h); };
  new ResizeObserver(() => { const a = e.offsetWidth, b = e.offsetHeight; if (a !== l || b !== h) { l = a; h = b; e.redessiner(); } }).observe(e); return e;
}
