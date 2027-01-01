/* Immeubles de rue, 8 à 13 m : huit métiers, une mairie, une école, chacun sa façade, son toit et son dos.
   construire({ graine, variante, largeur, profondeur, etages }) → Plan. `variante` : nom, numéro, ou rien (un métier tiré au sort).
   `etages` règle la ligne des toits ; un immeuble monte toujours à 8 m au moins. */
import * as O from './outils-rue.js';
const { K, ETAGE, AV, AR, DR, GA, E, d, rect, ovale, etoile, corolle, festons } = O, { PI, max, min, round, floor, cos, sin } = Math;
const RDC = 1.9, VIFS = [K.rouge, K.jaune, K.turquoise, K.violet, K.orange, K.bleuFonce, K.rose, K.vert];

/* ---------- ce qu'on voit en vitrine : deux rayons, et la marchandise posée dessus ---------- */
const MARCHANDISE = {
  pains: (c, x, y, k) => k % 3 === 0 ? [d(ovale(x, y + 0.1, 0.36, 0.2, 12), K.kraft), ...[-0.08, 0, 0.08].map(a => d(rect(x + a, y + 0.11, 0.025, 0.11), K.creme))] : k % 3 === 1 ? [d(O.lune(x, y + 0.14, 0.28), K.orange)] : [d(rect(x, y + 0.07, 0.24, 0.14), K.rose), d(ovale(x, y + 0.17, 0.26, 0.13, 10), K.blanc), d(ovale(x, y + 0.25, 0.08, 0.08, 7), K.rouge)],
  fleurs: (c, x, y, k) => [d([[x - 0.09, y + 0.16], [x - 0.06, y], [x + 0.06, y], [x + 0.09, y + 0.16]], K.corail), d(ovale(x, y + 0.24, 0.24, 0.22, 8), K.vertFonce), d(corolle(x, y + 0.33, 0.22, 5 + k % 2), [K.rose, K.jaune, K.blanc, K.violet][k % 4]), d(ovale(x, y + 0.33, 0.07, 0.07, 7), K.orange)],
  livres: (c, x, y) => [-0.1, -0.01, 0.08].map(a => { const h = c.r.entre(0.2, 0.34); return d(c.main(rect(x + a, y + h / 2, 0.08, h), 0.008), c.r.parmi(VIFS)); }),
  tissus: (c, x, y, k) => k % 2 ? [d(O.bobine(x, y + 0.15, 0.26, 0.3), K.creme), d(rect(x, y + 0.15, 0.17, 0.17), VIFS[k % 8])] : [d([[x - 0.16, y + 0.05], [x + 0.16, y + 0.05], [x + 0.06, y + 0.24], [x + 0.11, y + 0.36], [x - 0.11, y + 0.36], [x - 0.06, y + 0.24]], VIFS[(k + 3) % 8]), d(rect(x, y + 0.02, 0.03, 0.07), K.bitume)],
  salon: (c, x, y, k) => k % 2 ? [d(rect(x, y + 0.08, 0.3, 0.16), K.rouge), d(rect(x, y + 0.2, 0.2, 0.2), K.corail)] : [d(rect(x, y + 0.1, 0.03, 0.2), K.bitume), d([[x - 0.15, y + 0.18], [x + 0.15, y + 0.18], [x + 0.08, y + 0.36], [x - 0.08, y + 0.36]], K.jaune)],
  musique: (c, x, y, k) => k % 2 ? [d(ovale(x, y + 0.17, 0.33, 0.33, 14), K.bitume), d(ovale(x, y + 0.17, 0.13, 0.13, 10), VIFS[k % 8]), d(ovale(x, y + 0.17, 0.03, 0.03, 6), K.creme)] : [d(ovale(x, y + 0.1, 0.24, 0.2, 10), K.orange), d(ovale(x, y + 0.2, 0.17, 0.15, 10), K.orange), d(rect(x, y + 0.31, 0.04, 0.2), K.kraft), d(ovale(x, y + 0.12, 0.08, 0.08, 8), K.bitume)],
  tableaux: (c, x, y, k) => [d(c.main(rect(x, y + 0.18, 0.32, 0.34)), K.kraftClair), d(rect(x, y + 0.18, 0.24, 0.26), VIFS[k % 8]), d(k % 2 ? ovale(x, y + 0.2, 0.13, 0.13, 9) : [[x - 0.12, y + 0.06], [x + 0.12, y + 0.06], [x + 0.02, y + 0.24]], VIFS[(k + 3) % 8])],
  poissons: (c, x, y, k) => [d(rect(x, y + 0.04, 0.36, 0.08), K.blanc), d(O.poisson(x, y + 0.17, 0.33, 0.24), [K.orange, K.gris, K.corail][k % 3]), d(ovale(x - 0.1, y + 0.19, 0.035, 0.035, 6), K.bitume)],
};
const etalage = (c, b, sorte) => { const o = [], n = max(2, round(b.l / 0.44)), h = b.h / 2; for (let j = 0; j < 2; j++) { const y = b.y - b.h / 2 + 0.05 + j * h; o.push(d(rect(b.x, y, b.l + 0.06, 0.06), K.kraftClair)); for (let i = 0; i < n; i++) o.push(...MARCHANDISE[sorte](c, b.x - b.l / 2 + b.l * (i + 0.5) / n, y + 0.03, i + j * 3)); } return o; };

/* ---------- les dix immeubles ---------- */
const R = {
  boulangerie: {
    teintes: [[K.jaune, K.orange, K.creme, K.rouge], [K.creme, K.kraftClair, K.jaune, K.corail], [K.orange, K.corail, K.jaune, K.blanc]],
    vitrine: 'pains', fen: { forme: 'arc', lf: 0.84, hf: 1.1, vide: 0.62 }, style: t => ({ cadre: K.blanc, appui: t[3], fleurs: [K.rouge, K.blanc] }), rideau: K.blanc,
    enseigne: { contour: O.lune(0, 0, 1.05), l: 1.05, h: 1.05, couleur: K.orange, decor: [-0.5, 0, 0.5].map(a => d(O.anneau(0, 0, 0.66, 0.98, PI + a - 0.07, PI + a + 0.07, 2), K.creme)) },
    bandeau: (c, l) => Array.from({ length: round(l / 0.5) }, (_, i, t = round(l / 0.5)) => d(ovale((i + 0.5) / t * l - l / 2, 0, 0.3, 0.15, 10), K.creme)),
    toit: 'plat', dessus(c, b, t, T) { // le four, sa grosse cheminée, les sacs de farine
      O.cheminee(c, T.sur, [-b.L * 0.22, T.y, -b.P * 0.2], { h: 1.3, l: 0.8, couleur: K.corail, pots: 2 });
      O.cabanon(c, T.sur, [b.L * 0.22, T.y, -b.P * 0.18], { couleur: K.creme, toit: [K.rouge, K.corail], decor: [d(rect(0, -0.25, 0.5, 0.75), K.bleuFonce)] });
      for (let i = 0; i < 4; i++) { const s = c.boite('sac', [0.5, 0.34, 0.36], c.r.entre(-0.4, 0.4), [0, 0, 0], { couleur: i % 2 ? K.blanc : K.kraftClair }); s.p = [-b.L * 0.2 + (i % 3) * 0.56 + (i === 3 ? 0.28 : 0), T.y + 0.17 + (i === 3 ? 0.34 : 0), b.P * 0.2]; c.lier(s, i === 3 ? 'sac' : T.sur, 'languette'); } },
  },
  fleuriste: {
    teintes: [[K.vert, K.vertFonce, K.creme, K.rose], [K.rose, K.corail, K.creme, K.vertFonce], [K.turquoise, K.vertFonce, K.jaune, K.rose]],
    vitrine: 'fleurs', fen: { lf: 0.82, hf: 0.96, vide: 0.66 }, style: () => ({ cadre: K.creme, fleurs: [K.rose, K.jaune, K.blanc] }), balcons: [0, 1], fleurs: [K.rose, K.jaune, K.blanc],
    enseigne: { contour: corolle(0, 0, 1.1, 6), l: 1.1, h: 1.1, couleur: K.rose, decor: [d(corolle(0, 0, 0.66, 6, PI / 6), K.blanc), d(ovale(0, 0, 0.3), K.jaune)] },
    bandeau: (c, l) => Array.from({ length: round(l / 0.4) }, (_, i, t = round(l / 0.4)) => d(corolle((i + 0.5) / t * l - l / 2, 0, 0.26), [K.rose, K.jaune, K.blanc][i % 3])),
    toit: 'plat', dessus(c, b, t, T) { // une serre de papier calque et des rangs de légumes
      const l = min(2.6, b.L * 0.45), x = -b.L / 2 + 0.5 + l / 2, z = -b.P * 0.12, p = min(2.4, b.P * 0.42), v = { couleur: K.ciel, matiere: 'soie' }, barres = (w, h) => [-0.25, 0, 0.25].map(a => d(rect(a * w * 1.3, 0, 0.05, h), K.blanc)), murs = {};
      for (const cap of [AV, AR, DR, GA]) { const fa = cap === AV || cap === AR, w = fa ? l : p, H = fa ? 1.5 : 0.95, q = murs[cap] = c.plaque('serre', [w, H, 0.05], cap, [0, 0, 0], { ...v, contour: fa ? [[-w / 2, -H / 2], [w / 2, -H / 2], [w / 2, H / 2 - 0.55], [0, H / 2], [-w / 2, H / 2 - 0.55]] : undefined, decor: [...barres(w, 0.95 - (fa ? 0.02 : 0)).map(k => fa ? d(k.contour.map(([a, e]) => [a, e - 0.275]), k.couleur) : k), d(rect(0, -H / 2 + 0.06, w - 0.02, 0.1), K.blanc)] }), o = O.monde(cap, [0, H / 2, (fa ? p : l) / 2]); q.p = [x + o[0], T.y + o[1], z + o[2]]; c.lier(q, T.sur, 'plancher', { n: 2 }); }
      for (const s of [1, -1]) { const q = c.pan('serre-toit', s * PI / 2, { y0: 0.93, d0: l / 2 + 0.06, y1: 1.5, d1: 0, l: p + 0.1, e: 0.05, ...v, decor: [-0.3, 0, 0.3].map(a => d(rect(a * p, 0, 0.05, l * 0.56), K.blanc)) }); q.p = [q.p[0] + x, q.p[1] + T.y, q.p[2] + z]; c.lier(q, murs[s > 0 ? DR : GA], 'pli', { n: 2 }); }
      for (let i = 0; i < 3; i++) O.plante(c, T.sur, [b.L / 2 - 0.75, T.y, -b.P * 0.3 + i * b.P * 0.27], { l: 0.7, h: 0.75, pot: K.kraft, fleurs: [[K.rose], [K.jaune, K.orange], [K.violet]][i] }); },
  },
  librairie: {
    teintes: [[K.bleuFonce, K.bleu, K.creme, K.jaune], [K.rouge, K.corail, K.creme, K.turquoise], [K.violet, K.bleuFonce, K.creme, K.orange]],
    vitrine: 'livres', fen: { lf: 0.72, hf: 1.08, vide: 0.66 }, style: () => ({ cadre: K.creme, appui: K.kraft }), rideau: K.jaune,
    enseigne: { contour: O.livre(0, 0, 1.2, 1), l: 1.2, h: 1, couleur: K.blanc, decor: [d(rect(0, 0, 0.05, 0.6), K.rouge), ...[-1, 1].flatMap(s => [0.16, 0.02, -0.12].map(y => d(rect(s * 0.3, y, 0.36, 0.045), K.gris)))] },
    bandeau: (c, l) => { const o = []; for (let x = -l / 2 + 0.1; x < l / 2 - 0.1;) { const w = c.r.entre(0.07, 0.15); o.push(d(rect(x + w / 2, -0.02, w - 0.015, c.r.entre(0.17, 0.27)), c.r.parmi(VIFS))); x += w; } return o; },
    // des dos de livres debout entre les fenêtres
    surFacade: (c, i, l, h, baies) => baies.slice(1).flatMap((b, k) => { const x = (b.x + baies[k].x) / 2, H = h * c.r.entre(0.7, 0.9), t = VIFS[(i * 3 + k * 2) % 8]; return [d(c.main(rect(x, -h / 2 + 0.1 + H / 2, 0.3, H)), t), d(rect(x, -h / 2 + 0.3, 0.3, 0.06), K.creme), d(rect(x, H - h / 2 - 0.1, 0.3, 0.06), K.creme), d(etoile(x, 0, 0.17), K.creme)]; }),
    toit: 'livre', // le toit est un livre posé à l'envers
  },
  tailleur: {
    teintes: [[K.corail, K.rouge, K.rose, K.bleuFonce], [K.turquoise, K.bleu, K.creme, K.rouge], [K.rose, K.violet, K.creme, K.bleuFonce]],
    vitrine: 'tissus', fen: { lf: 0.72, hf: 0.96, vide: 0.84 }, style: t => ({ volet: t[3], appui: K.creme, linteau: K.creme }), balcons: [1],
    enseigne: { contour: ovale(0, 0, 1.05, 1.05, 18), l: 1.05, h: 1.05, couleur: K.jaune, decor: [d(O.anneau(0, 0, 0.8, 0.9, 0, PI), K.orange), d(O.anneau(0, 0, 0.8, 0.9, PI, 2 * PI), K.orange), ...[[-1, -1], [1, -1], [1, 1], [-1, 1]].map(([a, b]) => d(ovale(a * 0.16, b * 0.16, 0.14), K.bitume))] },
    bandeau: (c, l) => Array.from({ length: round(l / 0.5) }, (_, i, t = round(l / 0.5)) => d(ovale((i + 0.5) / t * l - l / 2, 0, 0.22), VIFS[i % 8])),
    surFacade: (c, i, l, h) => [-1, 1].flatMap(s => Array.from({ length: 6 }, (_, k) => d(c.main(rect(s * (l / 2 - 0.1), -h / 2 + h * (k + 0.5) / 6, 0.05, h / 9), 0.008), K.blanc))), // cousu au fil blanc
    toit: 'mansarde', dessus(c, b, t, T) { // la bobine géante et son aiguille
      const x = -0.5, z = 0, y = T.y, a = c.tube('bobine', 1.25, 0.14, [x, y + 0.07, z], { couleur: K.kraftClair }), f = c.tube('bobine-fil', 0.86, 0.85, [x, y + 0.565, z], { couleur: t[3], matiere: 'ondule' }), h = c.tube('bobine', 1.25, 0.14, [x, y + 1.06, z], { couleur: K.kraftClair });
      c.lier(a, T.sur, 'plancher'); c.lier(f, a, 'plancher'); c.lier(h, f, 'plancher'); c.lier(c.tube('bobine-trou', 0.36, 0.04, [x, y + 1.15, z], { couleur: K.bitume }), h, 'languette');
      const g = c.plaque('aiguille', [0.16, 1.9, 0.06], AV, [x + 1.15, y + 0.85, z], { couleur: K.gris, contour: [[0, -0.95], [0.08, -0.5], [0.08, 0.86], [0, 0.95], [-0.08, 0.86], [-0.08, -0.5]], trous: [ovale(0, 0.72, 0.07, 0.22, 8)], rz: -0.22 }); c.lier(g, T.sur, 'languette'); },
  },
  hotel: {
    teintes: [[K.rose, K.violet, K.creme, K.turquoise], [K.turquoise, K.bleu, K.creme, K.corail], [K.creme, K.rose, K.blanc, K.rouge]],
    vitrine: 'salon', fen: { lf: 0.56, hf: 1.02, vide: 0.46 }, style: () => ({ cadre: K.blanc, appui: K.blanc }), rideau: K.corail, lumiere: 0.4, haut: 1, balcons: [1, 2],
    vertical: true, bandeau: (c, l) => Array.from({ length: 5 }, (_, i) => d(etoile((i - 2) * 0.42, 0, 0.3), K.jaune)),
    toit: 'plat', dessus(c, b, t, T) { // la citerne, la terrasse et son parasol
      O.citerne(c, T.sur, [-b.L * 0.24, T.y, -b.P * 0.2], { couleur: K.kraft, toit: t[3] });
      O.parasol(c, T.sur, [b.L * 0.2, T.y, b.P * 0.12], [K.blanc, t[3]]);
      for (const s of [-1, 1]) { const x = b.L * 0.2 + s * 0.55, q = c.boite('transat', [0.5, 0.2, 0.9], AV, [x, T.y + 0.1, b.P * 0.12], { couleur: K.jaune }); c.lier(q, T.sur, 'languette'); const e = c.plaque('transat-dos', [0.5, 0.62, 0.06], AV, [x, T.y + 0.42, b.P * 0.12 - 0.5], { rx: -0.45, couleur: K.orange, decor: [d(rect(0, 0, 0.12, 0.6), K.blanc)] }); c.lier(e, q, 'pli'); } },
  },
  musique: {
    teintes: [[K.violet, K.bleuFonce, K.rose, K.jaune], [K.orange, K.rouge, K.jaune, K.bleuFonce], [K.bleu, K.violet, K.ciel, K.orange]],
    vitrine: 'musique', fen: { forme: 'arc', lf: 0.9, hf: 1.12, vide: 0.62 }, style: t => ({ cadre: t[3], appui: K.creme }), rideau: K.rose, balcons: [1],
    enseigne: { contour: ovale(0, 0, 1.15, 1.15, 20), l: 1.15, h: 1.15, couleur: K.bitume, decor: [d(ovale(0, 0, 0.44), K.jaune), d(ovale(0, 0, 0.08, 0.08, 8), K.bitume), d(O.anneau(0, 0, 0.84, 0.88, 0.3, 1.3), K.gris), d(O.anneau(0, 0, 0.84, 0.88, 3.4, 4.4), K.gris)] },
    bandeau: (c, l) => { const n = round(l / 0.17), q = l / n, o = [d(rect(0, 0, l - 0.04, 0.33), K.blanc)]; for (let i = 1; i < n; i++) { o.push(d(rect(-l / 2 + q * i, 0, 0.016, 0.33), K.gris)); if (![0, 3].includes(i % 7)) o.push(d(rect(-l / 2 + q * i, 0.06, q * 0.56, 0.2), K.bitume)); } return o; },
    toit: 'rond',
  },
  peintre: {
    teintes: [[K.blanc, K.creme, K.jaune, K.rouge], [K.creme, K.turquoise, K.blanc, K.orange], [K.ciel, K.blanc, K.creme, K.violet]],
    vitrine: 'tableaux', fen: { lf: 1.15, hf: 1.02, vide: 0.46, marge: 0.3 }, style: (t, k) => ({ cadre: VIFS[k % 8] }), lumiere: 0.3, haut: -1,
    enseigne: { contour: O.palette(0, 0, 1.25, 1.05), l: 1.25, h: 1.05, couleur: K.kraftClair, decor: [[-0.38, -0.02, K.rouge], [-0.24, 0.26, K.jaune], [0.04, 0.34, K.bleu], [0.3, 0.2, K.vert], [-0.2, -0.28, K.violet]].map(([x, y, k]) => d(ovale(x, y, 0.2, 0.18, 9), k)) },
    bandeau: (c, l) => Array.from({ length: round(l / 0.55) }, (_, i, t = round(l / 0.55)) => d(c.main(rect((i + 0.5) / t * l - l / 2, 0, 0.44, 0.2), 0.03), VIFS[i % 8])),
    // des coulures de couleur sous les fenêtres, chacune née d'un appui
    surFacade: (c, i, l, h, baies) => baies.flatMap((b, k) => c.r() < 0.55 ? [-0.25, 0, 0.22].map(a => { const H = c.r.entre(0.05, 0.12); return d(ovale(b.x + a * b.l, b.y - b.h / 2 - 0.07 - H / 2, 0.13, H + 0.1, 8), VIFS[(k + i) % 8]); }) : []),
    toit: 'sheds', dessus(c, b, t, T) { const p = T.pans[1], q = c.tube('crayon', 0.34, 2.3, [0, 0, 0], { couleur: K.jaune }), m = c.tube('crayon-gomme', 0.35, 0.3, [0, 0, 0], { couleur: K.rose }); // un crayon planté dans le toit
      const x = b.L * 0.26; q.p = [x, p.p[1] + 1, p.p[2]]; m.p = [x, p.p[1] + 2.3, p.p[2]]; c.lier(q, p, 'plancher'); c.lier(m, q, 'languette'); },
  },
  poissonnerie: {
    teintes: [[K.bleu, K.bleuFonce, K.ciel, K.orange], [K.turquoise, K.vertFonce, K.ciel, K.corail], [K.ciel, K.bleu, K.blanc, K.rouge]],
    vitrine: 'poissons', fen: { lf: 0.84, hf: 0.9, vide: 0.72 }, hublots: true, style: () => ({ cadre: K.blanc, appui: K.blanc }), rideau: K.blanc,
    enseigne: { contour: O.poisson(0, 0, 1.45, 1.1), l: 1.45, h: 1.1, couleur: K.orange, decor: [d(ovale(-0.44, 0.06, 0.13), K.blanc), d(ovale(-0.44, 0.06, 0.06, 0.06, 7), K.bitume), ...[-0.16, 0.02, 0.18].map(x => d(O.anneau(x - 0.12, 0, 0.3, 0.37, -1, 1, 5), K.rouge))] },
    bandeau: (c, l) => [d(festons(0, 0, l - 0.04, 0.26, round(l / 0.3)), K.blanc), d(festons(0, 0.07, l - 0.04, 0.2, round(l / 0.3)), K.turquoise)],
    toit: 'gradins',
  },
  mairie: {
    public: true, teintes: [[K.creme, K.kraftClair, K.blanc, K.bleuFonce], [K.jaune, K.creme, K.blanc, K.rouge]],
    vitrine: 'livres', fen: { forme: 'arc', lf: 0.78, hf: 1.12, vide: 0.66 }, style: () => ({ cadre: K.blanc, appui: K.kraft }), rideau: K.rouge, balcons: [0],
    enseigne: { contour: O.coeur(0, 0, 1.05), l: 1.05, h: 1.05, couleur: K.rouge, decor: [d(O.coeur(0, 0.02, 0.62), K.blanc)] },
    bandeau: (c, l) => Array.from({ length: round(l / 0.6) }, (_, i, t = round(l / 0.6)) => d(i % 2 ? O.coeur((i + 0.5) / t * l - l / 2, 0, 0.24) : etoile((i + 0.5) / t * l - l / 2, 0, 0.3), i % 2 ? K.rouge : K.jaune)),
    surFacade: (c, i, l, h) => [-1, 1].map(s => d(c.main(rect(s * (l / 2 - 0.13), 0.04, 0.16, h - 0.14)), K.blanc)),
    toit: 'mansarde', lucarnes: 1, dessus(c, b, t, T) { // le campanile et son horloge, un fanion à la pointe
      O.cabanon(c, T.sur, [0, T.y, 0], { l: 1.5, p: 1.5, h: 1.25, m: 0.6, couleur: K.blanc, toit: [t[3], t[3]], nom: 'campanile', decor: [d(ovale(0, 0.06, 1.02, 1.02, 20), t[3]), d(ovale(0, 0.06, 0.84, 0.84, 20), K.creme), d(rect(0, 0.2, 0.06, 0.3), K.bitume), d(rect(0.11, 0.06, 0.24, 0.06), K.bitume), ...[0, 1, 2, 3].map(i => d(ovale(cos(i * PI / 2) * 0.34, 0.06 + sin(i * PI / 2) * 0.34, 0.07), t[3]))] });
      const m = c.tube('mat', 0.07, 1.3, [0, T.y + 2.45, -0.1], { couleur: K.kraft }); c.lier(m, 'campanile-toit', 'languette'); const q = c.plaque('fanion', [0.95, 0.5, 0.03], 0.25, [0, 0, 0], { couleur: K.jaune, matiere: 'papier', contour: [[-0.475, -0.25], [0.475, -0.1], [0.3, 0.04], [0.475, 0.2], [-0.475, 0.25]], decor: O.deuxFaces([d(O.coeur(-0.16, 0, 0.26), K.rouge)]) }); q.p = [0.48, T.y + 2.82, -0.2]; c.lier(q, m, 'languette'); },
  },
  ecole: {
    public: true, teintes: [[K.orange, K.jaune, K.creme, K.bleu], [K.corail, K.creme, K.jaune, K.vertFonce]],
    vitrine: 'tableaux', fen: { lf: 1.05, hf: 0.96, vide: 0.3, marge: 0.3 }, style: () => ({ cadre: K.blanc, appui: K.blanc }), lumiere: 0.35,
    enseigne: { contour: ovale(0, 0, 1, 1.05, 16), l: 1, h: 1.05, couleur: K.rouge, decor: [d(ovale(0.1, 0.34, 0.34, 0.18, 8, 0.5), K.vert), d(ovale(-0.22, 0.1, 0.14, 0.26, 8, -0.4), K.corail)] }, // une pomme
    bandeau: (c, l) => Array.from({ length: round(l / 0.42) }, (_, i, t = round(l / 0.42)) => { const x = (i + 0.5) / t * l - l / 2; return d(i % 3 === 0 ? ovale(x, 0, 0.25) : i % 3 === 1 ? rect(x, 0, 0.23, 0.23) : [[x - 0.15, -0.12], [x + 0.15, -0.12], [x, 0.15]], [K.rouge, K.blanc, K.vert][i % 3]); }),
    // des crayons debout entre les fenêtres
    surFacade: (c, i, l, h, baies) => baies.slice(1).flatMap((b, k) => { const x = (b.x + baies[k].x) / 2; return [d(rect(x, -0.12, 0.17, h * 0.58), VIFS[(k * 2 + i) % 8]), d([[x - 0.085, h * 0.29 - 0.12], [x + 0.085, h * 0.29 - 0.12], [x, h * 0.29 + 0.1]], K.creme)]; }),
    toit: 'plat', cour: true, dessus(c, b, t, T) { // la cour est sur le toit : marelle, préau, cloche
      O.cabanon(c, T.sur, [-b.L * 0.24, T.y, -b.P * 0.2], { l: 1.5, p: 1.3, h: 1.3, couleur: K.turquoise, toit: [K.rouge, K.jaune], nom: 'preau', decor: [d(rect(-0.3, -0.32, 0.55, 1), K.bleuFonce), d(ovale(0.34, -0.1, 0.42), K.ciel)] });
      const z = -b.P * 0.24, x = b.L * 0.26, p = [-1, 1].map(s => c.tube('portique', 0.1, 1.5, [x + s * 0.5, T.y + 0.75, z], { couleur: K.rouge })), q = c.boite('portique-barre', [1.25, 0.1, 0.1], AV, [x, T.y + 1.5, z], { couleur: K.rouge }), k = c.tube('cloche', 0.5, 0.46, [x, T.y + 1.18, z], { couleur: K.jaune }), a = c.tube('cloche-bord', 0.66, 0.1, [x, T.y + 0.92, z], { couleur: K.orange }); for (const u of p) { c.lier(u, T.sur, 'languette'); c.lier(q, u, 'languette'); } c.lier(k, q, 'languette'); c.lier(a, k, 'languette'); },
  },
};
export const VARIANTES = Object.keys(R), METIERS = VARIANTES.filter(k => !R[k].public);

/* ---------- toits propres à la rue ---------- */
const TOITS = {
  plat: { m: () => 0.5, faire: (c, b, t, v) => O.toitPlat(c, b, { couleur: t[2], parapet: t[1], corniche: t[3], decor: [d(c.main(rect(0, 0, b.L - 0.7, b.P - 0.7), 0.05), c.r.parmi([K.kraftClair, K.gris, K.corail])), d(c.main(rect(b.L * 0.2, b.P * -0.12, b.L * 0.42, b.P * 0.5), 0.04), t[2]), ...(v.cour ? [0, 1, 2, 3, 4, 5].map(i => d(c.main(i === 5 ? O.arche(-b.L * 0.06, -b.P * 0.34 + i * 0.5, 0.9, 0.5) : rect(-b.L * 0.06 + (i % 2 ? 0 : 0), -b.P * 0.34 + i * 0.5, i % 2 ? 0.92 : 0.46, 0.46), 0.02), [K.jaune, K.rose, K.blanc, K.turquoise, K.orange, K.rouge][i])) : [])] }) },
  livre: { m: b => min(2.1, b.L * 0.3), faire: (c, b, t, v, m) => { const T = O.toitPignon(c, b, { m, couleurs: [t[3], t[3]], lignes: K.creme, faitage: t[0], mur: t[2], decor: (cap, W, H) => [...[0.62, 0.42, 0.22].map(q => d(rect(0, -H / 2 + H * (0.62 - q) * 1.2 + 0.1, W * q * 1.15, 0.05), K.gris)), d(ovale(0, -H * 0.02, 0.5), K.bleu), d(rect(0, -H * 0.02, 0.05, 0.5), K.creme)] });
    const r = c.plaque('signet', [0.34, 1.5, 0.05], AV, [b.L * 0.12, b.haut + m - 1, b.P / 2 + 0.34], { couleur: K.rouge, matiere: 'papier', contour: [[-0.17, -0.75], [0, -0.58], [0.17, -0.75], [0.17, 0.75], [-0.17, 0.75]] }); c.lier(r, T.sur(1, 1), 'languette'); O.cheminee(c, T.sur(-1, 0), [-b.L * 0.24, T.a(b.L * 0.24) - 0.25, -b.P * 0.2], { h: 1.1, couleur: K.corail }); return T; } },
  gradins: { m: b => min(2.1, b.L * 0.32), faire: (c, b, t, v, m) => { const T = O.toitPignon(c, b, { m, couleurs: [t[1], t[1]], ecailles: [t[0], t[2]], faitage: t[3], mur: t[0], gradins: true, matiere: 'carton', decor: (cap, W, H) => [d(ovale(0, -H * 0.12, 0.66, 0.66, 16), K.bleuFonce), d(O.anneau(0, -H * 0.12, 0.62, 0.82, 0, PI), K.blanc), d(O.anneau(0, -H * 0.12, 0.62, 0.82, PI, 2 * PI), K.blanc), d(rect(0, -H * 0.12, 0.05, 0.62), K.blanc), d(rect(0, -H / 2 + 0.09, W - 0.05, 0.1), K.blanc)] });
    const x = 0, y = T.y + 0.2, z = -b.P * 0.25, p = c.tube('girouette', 0.07, 0.9, [x, y + 0.45, z], { couleur: K.bitume }), q = c.plaque('girouette-poisson', [0.9, 0.62, 0.06], c.r.entre(-0.6, 0.6), [0, 0, 0], { couleur: t[3], contour: O.poisson(0, 0, 0.9, 0.62) }); q.p = [x, y + 1.05, z]; c.lier(p, 'faitage', 'languette'); c.lier(q, p, 'languette'); O.cheminee(c, T.sur(1, 0), [b.L * 0.24, T.a(b.L * 0.24) - 0.25, -b.P * 0.12], { h: 1, couleur: K.creme }); return T; } },
  rond: { m: b => min(2.3, b.L * 0.36), faire: (c, b, t, v, m) => { const T = O.toitRond(c, b, { m, couleurs: [t[1], t[3], t[1], t[3], t[1], t[3]], mur: t[0], decor: (cap, W, H) => [d(O.anneau(0, -H / 2 + 0.06, W * 0.34, W * 0.44, 0.08, PI - 0.08, 10), t[3]), d(O.anneau(0, -H / 2 + 0.06, 0.02, W * 0.33, 0.08, PI - 0.08, 10), K.bleuFonce), ...[1, 2, 3].map(i => { const a = i / 4 * PI; return d([[cos(a) * 0.05 - sin(a) * 0.03, -H / 2 + 0.08], [cos(a) * 0.05 + sin(a) * 0.03, -H / 2 + 0.08], [cos(a) * W * 0.16 + sin(a) * 0.03, -H / 2 + 0.08 + sin(a) * W * 0.16], [cos(a) * W * 0.16 - sin(a) * 0.03, -H / 2 + 0.08 + sin(a) * W * 0.16]], K.creme); })] });
    const y = T.y + 0.05, n = c.tube('note-tige', 0.12, 1.5, [0.3, y + 0.75, 0.6], { couleur: K.bitume }), q = c.plaque('note', [1, 1, 0.16], AV, [0, y + 1.05, 0.6], { couleur: K.bitume, contour: [[-0.5, -0.4], [-0.32, -0.5], [-0.16, -0.38], [-0.14, 0.18], [0.22, 0.28], [0.22, -0.12], [0.08, -0.2], [0.14, -0.34], [0.36, -0.32], [0.42, -0.1], [0.42, 0.5], [-0.34, 0.3], [-0.34, -0.2], [-0.5, -0.24]] }); c.lier(n, 'pan-3', 'plancher'); c.lier(q, n, 'languette'); return T; } },
  mansarde: { m: () => 1.45, faire: (c, b, t, v) => O.mansarde(c, b, { couleur: t[3], ecailles: [t[3], t[3] === K.rouge ? K.corail : K.bleu], dessus: K.kraftClair, mur: t[2], toit: [t[0], t[1]], lucarnes: v.lucarnes ?? (b.L > 6.4 ? 2 : 1) }) },
  sheds: { m: () => 1.15, faire: (c, b, t) => O.sheds(c, b, { n: b.P > 7.2 ? 3 : 2, couleurs: [K.rouge, K.jaune, K.bleu].map((_, i) => [t[3], t[1] === K.blanc ? K.turquoise : K.corail, K.jaune][i]), verre: [K.bleu, K.turquoise], mur: t[2] }) },
};

/** Un immeuble de rue. `variante` : nom de VARIANTES ou numéro. Auvent, balcons et enseigne débordent de 1,6 m au plus devant. */
export function construire({ graine = 1, variante, largeur, profondeur, etages } = {}) {
  const c = O.chantier('rue', `rue-${graine}`, 120), r = c.r, tirage = r.parmi(METIERS), nom = typeof variante === 'number' ? VARIANTES[variante % VARIANTES.length] : R[variante] ? variante : tirage, v = R[nom];
  const L = max(4.6, min(10, largeur ?? r.entre(5.6, 7.8))), P = max(4.6, min(10, profondeur ?? r.entre(5.8, 7.4))), t = r.parmi(v.teintes), sens = r() < 0.5 ? -1 : 1, toit = TOITS[v.toit], m = toit.m({ L, P });
  const haut1 = k => RDC + (k - 1) * ETAGE + m, voulu = etages ? etages + 1 : r.entier(5, 6) + (v.haut ?? 0); let k0 = max(4, min(7, voulu)); while (haut1(k0) < 8) k0++; while (haut1(k0) > 12.9) k0--;
  const niveaux = [RDC, ...Array.from({ length: k0 - 1 }, () => ETAGE)], dernier = niveaux.length - 1;
  const lp = 0.8, xp = sens * (L / 2 - 0.3 - lp / 2), vx = -sens * (lp + 0.25) / 2, vl = L - lp - 0.85, double = vl > 4.2, V = (double ? [-1, 1] : [0]).map(k => ({ x: vx + k * vl / 4, y: -0.12, l: double ? vl / 2 - 0.16 : vl, h: 1.1, forme: 'rect', libre: 0 })), entree = O.baiePorte(xp, RDC, { l: lp, h: 1.36, arc: v.fen.forme === 'arc' });
  const colonneCote = r.entre(-0.24, 0.24), bande = r() < 0.6, murale = r.parmi([DR, GA]), balcons = v.balcons ?? (r() < 0.45 ? [r.entier(0, 2)] : []);
  const lignes = (i, l, y) => bande || i === 1 ? [d(c.main(rect(0, y, l - 0.02, 0.11)), i === 1 ? K.kraft : t[2])] : [];
  r(); r(); // deux tirages sans emploi, gardés pour que chaque graine rende toujours la même façade
  const b = O.corps(c, {
    L, P, niveaux, couleur: (i, cap) => i === 0 ? (cap === AR ? (t[2] === K.blanc ? K.creme : t[2]) : t[1]) : cap === AR ? (t[1] === K.blanc ? K.kraftClair : t[1]) : t[0],
    avant(i, l, h) {
      if (i === 0) return { baies: [...V, entree], decor: [...V.flatMap(a => O.habiller(c, a, { cadre: t[2], appui: K.kraft })), ...O.habiller(c, entree, { cadre: t[2] }), d(c.main(rect(vx, -h / 2 + 0.13, vl, 0.2)), t[3])], vitre: V.flatMap(a => etalage(c, a, v.vitrine)) };
      const rond = v.hublots && i === dernier, baies = O.rangee(l, rond ? { lf: 0.72, hf: 0.72, forme: 'rond', vide: 0.5 } : { ...v.fen, y: -0.02 });
      return { baies, decor: [...lignes(i, l, -h / 2 + 0.06), ...(v.surFacade?.(c, i, l, h, baies) ?? []), ...baies.flatMap((a, k) => O.habiller(c, a, { ...v.style(t, k + i), ...(balcons.includes(i - 1) ? { fleurs: undefined } : {}) }))], vitre: baies.flatMap(a => O.carreaux(c, a, { rideau: v.rideau, lumiere: v.lumiere, habitant: r() < 0.05 ? O.chatAssis(K.bitume) : undefined })) };
    },
    arriere(i, l, h) {
      if (i === 0) { const a = { x: -l * 0.18, y: 0.1, l: 0.8, h: 0.8, forme: 'rect', libre: 0 }; return { baies: [a], decor: [d(c.main(rect(0, -h / 2 + 0.16, l - 0.02, 0.28)), K.kraft), d(c.main(rect(0, h / 2 - 0.08, l - 0.02, 0.13)), t[3]), d(c.main(rect(l * 0.02 + 0.5, 0.12, 0.7, 0.5), 0.04), K.kraftClair), ...O.habiller(c, a, { cadre: t[3], appui: t[3] })], vitre: O.carreaux(c, a, { lumiere: 1 }) }; }
      const baies = O.rangee(l, { lf: 0.66, hf: 0.78, vide: 0.85, marge: 0.6 }); return { baies, decor: [...lignes(i, l, -h / 2 + 0.06), ...baies.flatMap((a, k) => O.habiller(c, a, (i + k) % 3 ? { cadre: K.creme, appui: K.kraft } : { volet: t[3], appui: K.creme }))], vitre: baies.flatMap(a => O.carreaux(c, a, { rideau: K.creme })) };
    },
    cote(i, l, h, cap) {
      if (i === 0) return { decor: [d(c.main(rect(0, -h / 2 + 0.16, l - 0.02, 0.28)), K.kraft)] };
      if (cap === murale && i === dernier && v.enseigne) { const e = v.enseigne; return { decor: [...lignes(i, l, -h / 2 + 0.06), d(e.contour, e.couleur), ...e.decor] }; }
      const a = { x: colonneCote * l, y: 0, l: 0.6, h: 0.82, forme: 'rect', libre: 1 }; return { decor: [...lignes(i, l, -h / 2 + 0.06), d(c.main(rect(a.x, 0, 0.6, 0.82)), K.bleu), ...O.carreaux(c, a, { rideau: v.rideau }), ...O.habiller(c, a, { cadre: K.creme, appui: K.kraft })] };
    },
  });
  const D = P / 2, face = i => b.etage(AV, i);
  O.porte(c, face(0), AV, D, { x: xp, l: lp, h: 1.36, couleur: t[3], arc: v.fen.forme === 'arc' }); O.marches(c, face(0), AV, D, { x: xp, l: lp + 0.3 });
  // l'enseigne, sans un mot, puis ce qui avance sur le trottoir
  const ban = c.plaque('bandeau', [L - 0.1, 0.4, 0.08], AV, [0, RDC - 0.04, D + 0.04], { couleur: v.toit === 'plat' ? t[3] : K.kraft, decor: v.bandeau(c, L - 0.3) }); c.lier(ban, face(0), 'plancher', { n: 2 });
  O.auvent(c, face(0), AV, D, { x: vx - sens * 0.05, y: RDC - 0.26, l: vl + 0.3, sortie: r.entre(0.75, 1), couleurs: nom === 'peintre' ? [K.jaune, K.rouge] : [K.blanc, t[3]] });
  const haut = b.bas(1);
  if (v.vertical) { const H = ETAGE * 2.1, e = c.plaque('enseigne', [0.8, H, 0.14], DR, [0, 0, 0], { couleur: t[3], contour: [[-0.4, -H / 2 + 0.3], [0, -H / 2], [0.4, -H / 2 + 0.3], [0.4, H / 2 - 0.3], [0, H / 2], [-0.4, H / 2 - 0.3]], decor: O.deuxFaces([d(O.lune(0.02, H / 2 - 0.72, 0.56), K.jaune), ...[0, 1, 2, 3].map(i => d(etoile(0, H / 2 - 1.3 - i * 0.46, 0.38), i % 2 ? K.jaune : K.blanc))]) }); e.p = [sens * (L / 2 - 0.2), haut + ETAGE * 1.3, D + 0.52]; for (const [i, y] of [[1, 0.75], [2, 0.75]]) { const q = c.boite('bras', [0.08, 0.08, 0.2], AV, [e.p[0], b.bas(i) + y, D + 0.08], { couleur: K.bitume }); c.lier(q, face(i), 'languette'); c.lier(q, e, 'languette'); } }
  else O.drapeau(c, face(1), AV, D, { x: sens * (L / 2 - 0.66), y: haut + 0.8, ...v.enseigne });
  for (const k of balcons) { const i = k + 1; if (i <= dernier && c.reste() > 36) { const l = v.vertical ? L * 0.5 : min(L * 0.55, 3.4); O.balcon(c, face(i), AV, D, { x: -sens * (L / 2 - 0.35 - l / 2), y: b.bas(i) + 0.08, l, couleur: k % 2 ? t[3] : t[2], motif: k % 2 ? K.creme : t[3], style: r.entier(0, 2), fleurs: v.fleurs }); } }
  const T = toit.faire(c, b, t, v, m); v.dessus?.(c, b, t, T);
  // le dos vit aussi
  const xa = -sens * (L / 2 - 1.35); O.gouttiere(c, b, { x: sens * (L / 2 - 0.25), couleur: r.parmi([K.gris, K.turquoise, K.creme]) });
  if (c.reste() >= 4) O.appentis(c, b, { x: xa, l: min(2.1, L * 0.4), couleur: t[2], toit: t[3] });
  if (c.reste() >= 4) O.balcon(c, b.etage(AR, 2), AR, D, { x: xa * 0.6, y: b.bas(2) + 0.08, l: min(2.6, L * 0.42), couleur: K.kraft, motif: t[3], style: r.entier(0, 2) });
  if (c.reste() >= 14) O.linge(c, null, [-xa * 0.9, 0, -D - 0.85], { long: min(2.4, L * 0.36), h: 1.3, ancre: true });
  if (nom === 'fleuriste' || r() < 0.4) for (let i = 0; i < 2 && c.reste() >= 2; i++) O.plante(c, null, [-sens * (L / 2 - 0.5 - i * 0.85), 0, D + 0.35], { pot: [K.corail, K.turquoise][i], fleurs: nom === 'fleuriste' ? [[K.rose, K.blanc], [K.jaune]][i] : undefined, ancre: true });
  if (v.toit === 'plat' && c.reste() >= 8 && nom !== 'hotel') O.linge(c, T.sur, [0, T.y, b.P * 0.34], { long: min(3, L * 0.45) });
  return c.plan({ variante: nom, emprise: [L, P], hauteur: T.y });
}
