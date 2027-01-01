/* Le toit d'où l'on joue : dalle 9 × 7, parapet, quelques affaires rangées sur les bords. Rien n'y casse.
   Origine : centre du dessus de la dalle, regard vers −z. Le dessous descend de `hauteur` jusqu'à la rue. */
import * as O from './outils-rue.js';
const { K, AV, AR, DR, GA, E, d, rect, ovale, etoile } = O, { PI } = Math;
export const DALLE = [9, 7], PARAPET = 0.24; // muret bas : à 1,6 m au-dessus de la dalle, l'œil doit voir la rue par-dessus
export function construire({ graine = 1, hauteur = 11 } = {}) {
  const c = O.chantier('toit-joueur', `toit-${graine}`, 120), [L, P] = DALLE, ep = 0.3, fixe = { ancre: true };
  // on marche sur de grandes feuilles claires, collées bord à bord
  const joints = []; for (const x of [-1.5, 1.5]) joints.push(d(rect(x, 0, 0.05, P - 0.7), K.gris)); for (const y of [-1.1, 1.1]) joints.push(d(rect(0, y, L - 0.7, 0.05), K.gris));
  c.dalle('dalle', L, P, [0, -0.3, 0], { e: 0.3, couleur: K.creme, matiere: 'ondule', decor: [d(c.main(rect(0, 0, L - 0.64, P - 0.64), 0.03), K.blanc), ...joints, d(c.main(rect(-2.9, -1.9, 1.3, 0.9), 0.04), K.kraftClair), ...[0, 1, 2].map(i => d(rect(-2.9, -1.6 - i * 0.3, 1.26, 0.03), K.kraft)), d(c.main(rect(3.1, 1.9, 0.9, 1.1), 0.04), K.ciel)], ...fixe });
  for (const cap of [AR, AV, DR, GA]) {
    const fa = cap === AV || cap === AR, w = fa ? L : P - 2 * ep, D = (fa ? P : L) / 2 - ep / 2;
    c.plaque('parapet', [w, PARAPET, ep], cap, [0, PARAPET / 2, D], { couleur: K.gris, matiere: 'ondule', decor: [d(c.main(rect(0, -PARAPET / 2 + 0.05, w - 0.05, 0.07)), K.kraftClair, -1)], ...fixe });
    c.boite('couronne', [fa ? L + 0.16 : P - 2 * ep - 0.16, 0.09, ep + 0.16], cap, [0, PARAPET + 0.045, D], { couleur: K.blanc, ...fixe });
    c.boite('corniche', [(fa ? L : P) + 0.3, 0.2, 0.16], cap, [0, -0.45, (fa ? P : L) / 2 + 0.08], { couleur: K.kraft, ...fixe });
  }
  // l'immeuble sous les pieds : quatre murs, des fenêtres, jusqu'à la rue
  const n = 6, h = (hauteur - 0.3) / n;
  for (let i = 0; i < n; i++) for (const cap of [AR, AV, DR, GA]) {
    const fa = cap === AV || cap === AR, w = fa ? L : P - 2 * E, D = (fa ? P : L) / 2 - E / 2, baies = O.rangee(w, { lf: 0.75, hf: 0.95, vide: 0.6 }), y = -0.3 - h * (i + 0.5);
    c.plaque('mur', [w, h, E], cap, [0, y, D], { couleur: i === n - 1 ? K.kraft : K.corail, dos: i === n - 1 ? K.kraft : K.corail, trous: baies.map(O.trou), decor: [d(rect(0, -h / 2 + 0.06, w - 0.02, 0.1), K.creme), ...baies.flatMap(b => O.habiller(c, b, { cadre: K.creme, appui: K.kraft }))], ...fixe });
    c.plaque('vitre', [w - 0.3, h - 0.04, 0.03], cap, [0, y, D - E / 2 - 0.02], { couleur: K.kraft, matiere: 'papier', decor: [...O.derriere(baies, K.bleu), ...baies.flatMap(b => O.carreaux(c, b, { rideau: K.jaune }))], ...fixe });
  }
  // derrière et sur les côtés, pour laisser la vue libre : la trappe, la chaise, le goûter, les plantes
  O.cabanon(c, null, [-3.2, 0, 2.3], { l: 1.5, p: 1.3, h: 1.7, couleur: K.turquoise, toit: [K.jaune, K.orange], cap: PI, decor: [d(c.main(rect(0, -0.25, 0.8, 1.45)), K.bleuFonce), d(ovale(0.28, -0.3, 0.09), K.jaune), d(etoile(0, 0.84, 0.3), K.jaune)] });
  O.parasol(c, null, [2.7, 0, 1.7], [K.blanc, K.rouge], true);
  c.boite('caisse', [0.8, 0.5, 0.6], 0.2, [0, 0, 0], { couleur: K.kraft, ...fixe }).p = [3.3, 0.25, 0.3];
  c.tube('tasse', 0.2, 0.22, [3.2, 0.61, 0.35], { couleur: K.rouge, ...fixe }); c.tube('the', 0.16, 0.02, [3.2, 0.725, 0.35], { couleur: K.kraft, ...fixe });
  c.boite('carnet', [0.34, 0.05, 0.26], -0.3, [0, 0, 0], { couleur: K.violet, ...fixe }).p = [3.5, 0.525, 0.2];
  c.boite('siege', [0.56, 0.1, 0.54], 0.3, [0, 0, 0], { couleur: K.vert, ...fixe }).p = [2.3, 0.45, 1.5];
  for (const [a, b] of [[-0.22, -0.2], [0.22, -0.2], [0.22, 0.2], [-0.22, 0.2]]) { const o = O.monde(0.3, [a, 0, b]); c.tube('pied', 0.07, 0.4, [2.3 + o[0], 0.2, 1.5 + o[2]], { couleur: K.kraft, ...fixe }); }
  { const o = O.monde(0.3, [0, 0, 0.26]); c.plaque('dossier', [0.56, 0.6, 0.06], 0.3, [0, 0, 0], { couleur: K.vert, decor: O.deuxFaces([d(O.coeur(0, 0.06, 0.26), K.creme)]), ...fixe }).p = [2.3 + o[0], 0.78, 1.5 + o[2]]; }
  [[-3.8, -2.6, K.corail, [K.jaune]], [-3.8, -1.8, K.bleu, undefined], [3.8, -2.6, K.jaune, [K.rose, K.blanc]]].forEach(([x, z, pot, fleurs]) => O.plante(c, null, [x, 0, z], { l: 0.5, h: 0.6, pot, fleurs, ancre: true }));
  const avion = c.plaque('avion-papier', [0.5, 0.62, 0.02], 0.5, [0, 0, 0], { rx: -PI / 2, couleur: K.blanc, matiere: 'papier', contour: [[0, 0.31], [0.25, -0.31], [0.04, -0.2], [0, -0.31], [-0.04, -0.2], [-0.25, -0.31]], ...fixe }); avion.p = [-1.1, 0.03, 1.4];
  const plan = c.plan({ emprise: DALLE, hauteur: PARAPET, indestructible: true });
  plan.ancres = plan.pieces.map(p => p.id); return plan;
}
