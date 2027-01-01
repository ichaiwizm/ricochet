/* Les quatre grandes tours de la ville : rouge, gradins, ronde, horloge.
   Chacune s'empile plancher sur plancher. Le noyau et les façades portent, les ceintures séparent les volumes. */
import { COULEURS as C, ETAGE } from '../socle/commun.js';
import { E, EP, QUART, arche, etabli, niveau, rect, rond, ronde } from './outils-tours.js';

/* L'intérieur reprend les teintes de la façade : une tour tombée se reconnaît à la couleur de son tas. */
const DEDANS = {
  rouge: { papiers: [C.corail, C.creme, C.rouge, C.jaune, C.rouge], sols: [C.rouge, C.kraftClair, C.corail] },
  cage: { papiers: [C.violet, C.jaune, C.corail], sols: [C.jaune, C.kraftClair] },
  gradins: { papiers: [C.orange, C.creme, C.jaune, C.corail, C.jaune], sols: [C.jaune, C.kraftClair, C.orange] },
  ronde: { papiers: [C.turquoise, C.blanc, C.corail, C.turquoise, C.creme], sols: [C.turquoise, C.kraftClair, C.blanc] },
  horloge: { papiers: [C.creme, C.corail, C.creme, C.vertFonce, C.corail], sols: [C.creme, C.kraftClair, C.corail] },
};
const carre = (l, p = l, x = 0, z = 0) => rect(x, z - p / 2, l, p);
const grille = (xs, ys, forme) => ys.flatMap(y => xs.map(x => forme(x, y)));
/** Tapis collés au sol des deux pièces de devant, toujours en deçà des murs. */
const tapis = (r, hx, hz, x = 0, z = 0) => { const l = Math.min(1.5, hx - 0.4), g = Math.min(0.62, l / 2); return [{ contour: rond(x - hx / 2 - 0.1, z + hz - g - 0.1, g, 18), couleur: r.parmi([C.corail, C.violet, C.turquoise]) }, { contour: rect(x + hx / 2 + 0.05, z + hz - 1.1, l, 0.95), couleur: r.parmi([C.jaune, C.vertFonce, C.bleu]) }]; };

/** Volume carré du plancher k0 au plancher k1. `face(i, h, bloc)` rend le dessin d'une façade (0 devant, 1 à droite, 2 derrière, 3 à gauche). */
function volume(T, { nom, k0, k1, l, p, x = 0, z = 0, pas = 2, couleur, matiere, teintes, noyau, meubles = 6, face, habite = true }) {
  const { papiers, sols } = DEDANS[teintes], axe = [x, z], hx = l / 2 - E - EP, hz = p / 2 - E - EP, trouDe = {}, opaque = new Set();
  for (let k = k0, bloc = 0; k < k1; k += pas, bloc++) {
    const kf = Math.min(k1, k + pas), y = niveau(k) + (k === k0 ? E / 2 : 0), h = niveau(kf) - (kf === k1 ? E / 2 : 0) - y;
    for (let i = 0; i < 4; i++) {
      const L = i % 2 ? p - 2 * E : l, d = (i % 2 ? l : p) / 2 - E, f = face?.(i, h, bloc, L) ?? {}, trous = T.main(f.trous ?? []), { vitre, decor = [], ...reste } = f;
      T.mur(`${nom}-${'daag'[i]}`, i * QUART, d, y, rect(0, 0, L, h), { couleur, dos: couleur, matiere, axe, ...reste, trous, decor });
      if (trous.length) T.vitre('vitre', i * QUART, d, y, i % 2 ? p - 2 * E - 2 * EP : l - 2 * E, h, trous, { axe, ...vitre }); else opaque.add(`${k} ${i}`).add(`${k + 1} ${i}`);
    }
  }
  if (!habite) return;
  for (let k = k0; k < k1; k++) trouDe[k + 1] = T.etage(k, { axe, hx, hz, noyau, papiers, meubles, escalier: k % 2 === 0 && k + 1 < k1 });
  for (let k = k0 + 1; k < k1; k++) {
    T.dalle(`plancher-${k}`, k, carre(2 * hx, 2 * hz, x, z), { couleur: sols[k % sols.length], trous: trouDe[k] ? [trouDe[k]] : [], decor: tapis(T.r, hx, hz, x, z) });
    for (const i of [0, 1, 2, 3]) if (opaque.has(`${k} ${i}`) && opaque.has(`${k - 1} ${i}`)) T.rabat(k, i * QUART, (i % 2 ? l : p) / 2 - E, 1.6, axe);
  }
}
const ceinture = (T, k, l, p, x = 0, z = 0, o = {}) => T.dalle(`ceinture-${k}`, k, carre(l, p, x, z), { couleur: C.kraft, matiere: 'ondule', ...o });
/** Porte à deux battants dans son portique, et marche. */
function entree(T, d, y, couleur, l = 1.7, h = 2.2) {
  T.mur('portique', 0, d, y, rect(0, 0, l + 0.7, h + 0.45), { role: 'decor', porteur: false, couleur: C.kraftClair, trous: [arche(0, 0.02, l, h)], decor: [{ contour: rect(0, h + 0.1, l + 0.3, 0.22), couleur }] });
}
const battants = (l, h, couleur) => [-1, 1].flatMap(s => [{ contour: rect(s * l / 4, 0, l / 2 - 0.05, h - 0.25), couleur }, { contour: rect(s * l / 4, h * 0.42, l / 4, h * 0.3), couleur: C.ciel }, { contour: rond(s * 0.13, h * 0.34, 0.05, 8), couleur: C.jaune }]);

/* ---------- Rouge : fût à côtes en tuyaux d'orgue, cage jaune, couronne violette, antenne en bâton ---------- */
function rouge(T) {
  T.dalle('socle', 0, carre(7.9, 7.1), { couleur: C.kraft, matiere: 'ondule' });
  const baie = (x, l = 0.9) => arche(x, 0.5, l, 1.9);
  volume(T, { teintes: 'rouge', nom: 'base', k0: 0, k1: 2, l: 7.2, p: 6.4, couleur: C.kraft, matiere: 'ondule', meubles: 6,
    face: i => i === 0 ? { trous: [arche(0, 0.02, 1.7, 2.2), baie(-2.3), baie(2.3)], vitre: { plus: battants(1.7, 1.75, C.rouge) } } : { trous: [-1.9, 0, 1.9].map(x => baie(x)), decor: [{ contour: rect(0, 2.66, 5.6, 0.16), couleur: C.rouge }] } });
  entree(T, 3.2, E, C.rouge);
  T.boite('marquise', 'decor', [0, E + 2.72, 3.2 + 0.5], [2.9, 0.12, 1], C.rouge);
  ceinture(T, 2, 7.6, 6.8);
  volume(T, { teintes: 'rouge', nom: 'fut', k0: 2, k1: 10, l: 6, p: 5.4, couleur: C.rouge, matiere: 'ondule',
    face: (i, h, b) => i % 2 ? { trous: grille([-1.25, 1.25], [0.5, 2.1], (x, y) => rect(x, y, 0.5, 0.85)), decor: grille([-1.25, 1.25], [0.38, 1.98], (x, y) => ({ contour: rect(x, y, 0.72, 0.1), couleur: C.kraftClair })) }
      : { trous: grille([-2, -1.2, 1.2, 2], b === 3 ? [0.45, 1.95] : [0.3, 1.9], (x, y) => rect(x, y, 0.34, 1)) } });
  // Les côtes montent comme des tuyaux d'orgue : celles du milieu vont jusqu'à la cage.
  const bas = niveau(2) + E / 2, tetes = [7.2, 9.6, 11.6, niveau(10) - E / 2 - bas];
  for (const s of [1, -1]) for (let j = -3; j <= 3; j++) {
    const H = tetes[3 - Math.abs(j)], n = Math.round(H / 3.2), h = H / n, x = j * 0.8;
    for (let m = 0; m < n; m++) T.boite('cote', 'cote', [x, bas + (m + 0.5) * h, s * (2.7 + 0.12)], [0.3, h, 0.24], m === n - 1 && Math.abs(j) < 3 && j % 2 ? C.kraftClair : C.kraft, 'ondule');
  }
  ceinture(T, 10, 7.3, 6.7);
  volume(T, { teintes: 'cage', nom: 'cage', k0: 10, k1: 12, l: 6.6, p: 6, couleur: C.jaune,
    face: i => ({ trous: grille(i % 2 ? [-1.8, 0, 1.8] : [-2.2, -0.75, 0.75, 2.2], [0.35, 1.9], (x, y) => rect(x, y, 0.85, 0.95)), decor: [{ contour: rect(0, 1.42, i % 2 ? 5.7 : 6.5, 0.32), couleur: C.violet }] }) });
  T.dalle('ceinture-12', 12, carre(7.3, 6.7), { couleur: C.violet, trous: [] });
  // La couronne : quatre feuilles en dents, penchées vers dehors.
  const y = niveau(12) + E / 2;
  for (let i = 0; i < 4; i++) {
    const d = (i % 2 ? 3.3 : 3) + 0.05, demi = (i % 2 ? 3 : 3.3) + 0.05, ouvre = 0.42, H = 1.75;
    T.pan('couronne', i * QUART, [d, y], [d + ouvre, y + H], L => {
      const c = [[-demi, 0], [demi, 0]], n = 5, l = v => demi + ouvre * v / L;
      for (let j = 0; j <= 2 * n; j++) { const v = j % 2 ? L * 0.5 : (j % 4 ? L * 0.84 : L), t = 1 - j / n; c.push([t * l(v), v]); }
      return c;
    }, { couleur: C.violet, decor: [-2, 0, 2].map(x => ({ contour: rond(x * demi / 3.2, 0.5, 0.2, 4), couleur: C.jaune })), role: 'decor', porteur: false });
  }
  volume(T, { teintes: 'rouge', nom: 'tete', k0: 12, k1: 14, l: 4.4, p: 4, couleur: C.rouge, matiere: 'ondule', noyau: [0.8, 0.7, -0.35], meubles: 2,
    face: i => ({ trous: grille([-1, 0, 1], [1.75], (x, y) => arche(x, y, 0.6, 1)) }) });
  ceinture(T, 14, 5, 4.6);
  volume(T, { teintes: 'rouge', nom: 'guerite', k0: 14, k1: 15, l: 2.6, p: 2.4, couleur: C.rouge, matiere: 'ondule', habite: false, face: i => i % 2 ? {} : { trous: [rond(0, 0.75, 0.42)] } });
  ceinture(T, 15, 3.1, 2.9);
  const t = niveau(15) + E / 2;
  T.boite('pied-antenne', 'antenne', [0, t + 0.15, 0], [0.9, 0.3, 0.9], C.kraftClair, 'carton', true);
  T.tube('antenne', 'antenne', [0, t + 1.2, 0], 0.34, 1.8, C.kraft, true);
  T.tube('antenne', 'antenne', [0, t + 3.3, 0], 0.16, 2.4, C.kraftClair, true);
}

/* ---------- Gradins : quatre boîtes qui reculent en tournant, jardins sur chaque marche, pergola en haut ---------- */
function gradins(T) {
  const M = [[0, 4, 9.6, 8, 0, 0, C.corail], [4, 8, 7.6, 6.6, -0.9, -0.6, C.orange], [8, 11, 5.8, 5.2, -1.7, -1.2, C.jaune], [11, 13, 4.2, 3.9, -2.4, -1.75, C.creme]];
  T.dalle('socle', 0, carre(10.2, 8.6), { couleur: C.kraft, matiere: 'ondule' });
  M.forEach(([k0, k1, l, p, x, z, couleur], n) => {
    const cols = L => { const q = Math.floor((L - 0.7) / 1.5); return Array.from({ length: q }, (_, i) => (i - (q - 1) / 2) * (L - 0.7) / q); };
    volume(T, { teintes: 'gradins', nom: `marche-${n}`, k0, k1, l, p, x, z, couleur, pas: k1 - k0 === 3 ? 3 : 2, noyau: n > 1 ? [0.8, 0.6, -0.4] : [1.1, 0.9, -0.7], meubles: 6,
      face: (i, h, b, L) => {
        const rez = n === 0 && b === 0, ys = [0, 1, 2].map(j => 0.42 + j * ETAGE).filter(y => y < h - 1 && !(rez && y < 1)), xs = cols(L), larg = Math.min(1.15, (L - 0.7) / xs.length - 0.3);
        const trous = grille(xs, ys, (a, y) => rect(a, y, larg, 0.85));
        if (rez) trous.push(...(i ? xs.map(a => rect(a, 0.35, larg, 0.95)) : [-3.3, -1.75, 1.75, 3.3].map(a => rect(a, 0.3, 1.2, 1)).concat([rect(0, 0.02, 1.5, 1.35)])));
        return { trous, vitre: { couleur: n === 3 ? C.turquoise : C.bleu, rideau: C.blanc }, decor: ys.filter(y => y > 1 || !rez).map(y => ({ contour: rect(0, y - 0.24, L - 0.06, 0.13), couleur: C.blanc })) };
      } });
    const s = M[n + 1];
    // Le toit de la marche est un jardin : dalle verte, garde-corps découpé, arbres en feuilles croisées.
    T.dalle(`jardin-${k1}`, k1, carre(l + 0.4, p + 0.4, x, z), { couleur: s ? C.vert : C.kraft, matiere: 'carton' });
    const y = niveau(k1) + E / 2;
    for (let i = 0; i < 4; i++) {
      const L = (i % 2 ? p - 2 * EP : l) , d = (i % 2 ? l : p) / 2 - EP, libre = s ? Math.abs([z + p / 2 - s[5] - s[3] / 2, x + l / 2 - s[4] - s[2] / 2, z - p / 2 - s[5] + s[3] / 2, x - l / 2 - s[4] + s[2] / 2][i]) : 1;
      if (libre < 0.25) continue;
      const q = Math.round(L / 0.55), c = [[-L / 2, 0], [L / 2, 0]];
      for (let j = 0; j < q; j++) { const a = L / 2 - j * L / q, w = L / q; c.push([a, 0.3], [a - w * 0.25, 0.46], [a - w * 0.75, 0.46]); }
      c.push([-L / 2, 0.3]);
      T.mur('garde-corps', i * QUART, d, y, c, { axe: [x, z], e: EP * 2, couleur: C.blanc, matiere: 'papier', role: 'decor', porteur: false });
    }
    if (!s) return;
    const sapin = [[0.09, 0], [0.09, 0.2], [0.55, 0.2], [0.26, 0.5], [0.42, 0.5], [0.16, 0.78], [0.28, 0.78], [0.03, 1]], boule = [[0.08, 0], [0.08, 0.34], [0.36, 0.38], [0.52, 0.56], [0.48, 0.8], [0.26, 0.97], [0.1, 1]];
    const droite = (s[4] + s[2] / 2 + x + l / 2) / 2, devant = (s[5] + s[3] / 2 + z + p / 2) / 2, large = x + l / 2 - s[4] - s[2] / 2;
    const places = [[droite, devant - 0.1, 2], [droite, z - p * 0.2, 1.5], [x - l * 0.3, devant, 1.25], [x + 0.02 * l, devant, 1.1]];
    places.forEach(([a, b, h], j) => { const q = Math.min(h, 1.1 * (j < 2 ? large : z + p / 2 - s[5] - s[3] / 2)); T.croise('arbre', 'decor', a, y, b, q, (j + n) % 2 ? boule.map(([u, v]) => [Math.max(0.07, u * q / 1.5), v]) : sapin.map(([u, v]) => [v === 1 ? u : Math.max(0.07, u * q / 1.5), v]), (j + n) % 2 ? C.vertFonce : j ? C.vertFonce : C.turquoise, { cap: 0.4 + j }); });
  });
  // Auvents rayés du rez-de-chaussée.
  for (const a of [-2.55, 2.55]) T.pan('auvent', 0, [4.75, E + 1.4], [4.02, E + 1.78], L => { const c = [[a - 1.5, L], [a - 1.5, 0]]; for (let i = 0; i < 6; i++) c.push([a - 1.25 + i * 0.5, -0.14], [a - 1 + i * 0.5, 0]); c.push([a + 1.5, L]); return c; },
    { e: EP, matiere: 'papier', couleur: C.blanc, role: 'decor', decor: [0, 1, 2].map(i => ({ contour: rect(a - 1.25 + i, 0, 0.5, 0.78), couleur: C.turquoise })) });
  // Pergola et fanion.
  const [, k, , , x, z] = M[3], y = niveau(k) + E / 2, H = 1.5;
  for (const a of [-1, 1]) for (const b of [-1, 1]) T.tube('poteau', 'mur', [x + a * 1.2, y + H / 2, z + b * 1.1], 0.2, H, C.kraftClair, true);
  T.dalle('toit-pergola', 0, carre(3.1, 2.9, x, z), { y: y + H + E / 2, couleur: C.corail, matiere: 'ondule' });
  T.boite('table-haute', 'meuble', [x, y + 0.3, z], [0.8, 0.6, 0.8], C.turquoise);
  const t = y + H + E;
  for (let i = 0; i < 4; i++) T.pan('pointe', i * QUART, [1.15, t], [0.1, t + 1.5], L => [[-1.15, 0], [1.15, 0], [0.1, L], [-0.1, L]], { axe: [x, z], couleur: i % 2 ? C.corail : C.orange, porteur: true });
  T.tube('mat', 'antenne', [x, t + 1.5 + 0.9, z], 0.24, 1.8, C.kraft, true);
  T.feuille('fanion', 'decor', [x + 0.12, t + 2.45, z], [1, 0, 0], [0, 1, 0], [[0, 0], [1.3, 0.4], [0, 0.8]], { e: EP, matiere: 'papier', couleur: C.rouge });
}

/* ---------- Ronde : douze pans pliés, un ruban de fenêtres qui monte en vis, une soucoupe et un parasol ---------- */
function tourRonde(T) {
  const N = 12, tan = Math.tan(Math.PI / N), pas = 2 * Math.PI / N, blanc = i => i % 2 ? C.blanc : C.turquoise;
  const anneau = (nom, k0, k1, d, { couleur, trous, decor, vitre, e = E }) => {
    const y = niveau(k0) + (k0 === 0 || k0 === 3 || k0 === 11 ? E / 2 : 0), h = niveau(k1) - ([3, 11, 13].includes(k1) ? E / 2 : 0) - y, l = 2 * d * tan;
    for (let i = 0; i < N; i++) {
      const o = T.main(trous?.(i, h, l) ?? []);
      T.mur(nom, i * pas, d, y, rect(0, 0, l, h), { couleur: couleur(i), dos: couleur(i), trous: o, decor: decor?.(i, h, l) ?? [], e });
      if (o.length) T.vitre('vitre', i * pas, d, y, 2 * (d - EP) * tan, h, o, { ouvertes: 0.2, ...vitre });
    }
  };
  const habiter = (k, d, meubles) => T.etage(k, { hx: 2.12, hz: 2.32, portee: [d / Math.cos(Math.PI / 12) * 0.962, d - 0.01], noyau: [0.8, 0.8, 0], papiers: DEDANS.ronde.papiers, meubles, escalier: k % 2 === 0 && ![10, 12].includes(k) });
  const trou = {};
  T.dalle('socle', 0, ronde(N, 4.3), { couleur: C.kraft, matiere: 'ondule' });
  anneau('pied', 0, 3, 3.6, { couleur: i => i % 2 ? C.corail : C.creme, trous: (i, h, l) => [arche(0, i ? 0.5 : 0.02, l - 0.7, i ? 3.3 : 2.6)], vitre: { ouvertes: 0 }, decor: (i, h, l) => [{ contour: rect(0, 4.1, l - 0.1, 0.2), couleur: i % 2 ? C.creme : C.corail }] });
  for (let k = 0; k < 3; k++) trou[k + 1] = habiter(k, 3.57, 5);
  for (const k of [1, 2]) T.dalle(`plancher-${k}`, k, ronde(N, 3.57), { couleur: DEDANS.ronde.sols[k % 3], trous: trou[k] ? [trou[k]] : [] });
  T.dalle('ceinture-3', 3, ronde(N, 4), { couleur: C.kraft, matiere: 'ondule', trous: [] });
  const d = 3.05;
  // Le ruban monte d'un pan à l'autre ; il repart à l'arrière, où un pan plein porte l'échelle de service.
  const pente = 0.175, haut = 0.95;
  {
    for (let b = 0; b < 4; b++) {
      const k0 = 3 + 2 * b, y = niveau(k0) + (b ? 0 : E / 2), h = niveau(k0 + 2) - (b === 3 ? E / 2 : 0) - y, l = 2 * d * tan;
      for (let i = 0; i < N; i++) {
        const rang = (i + 5) % N, plein = rang === 11, y0 = 0.22 + rang * pente, g = l / 2 - 0.09;
        const o = plein ? [] : T.main([[[-g, y0], [g, y0 + pente * 0.9], [g, y0 + pente * 0.9 + haut], [-g, y0 + haut]]]);
        T.mur('pan', i * pas, d, y, rect(0, 0, l, h), { couleur: blanc(i), dos: blanc(i), trous: o, decor: plein ? Array.from({ length: 7 }, (_, j) => ({ contour: rect(0, 0.2 + j * 0.43, 0.7, 0.1), couleur: C.kraft })) : [{ contour: [[-l / 2 + 0.02, y0 - 0.26], [l / 2 - 0.02, y0 - 0.26 + pente], [l / 2 - 0.02, y0 - 0.12 + pente], [-l / 2 + 0.02, y0 - 0.12]], couleur: C.corail }] });
        if (o.length) T.vitre('vitre', i * pas, d, y, 2 * (d - EP) * tan, h, o, { ouvertes: 0, couleur: C.bleuFonce, rideau: C.jaune });
      }
    }
  }
  for (let k = 3; k < 11; k++) { trou[k + 1] = habiter(k, d - EP, 4); if (k > 3) T.dalle(`plancher-${k}`, k, ronde(N, d - EP), { couleur: DEDANS.ronde.sols[k % 3], trous: trou[k] ? [trou[k]] : [] }); }
  T.dalle('ceinture-11', 11, ronde(N, 3.7), { couleur: C.kraft, matiere: 'ondule' });
  // La soucoupe s'évase, puis porte la salle aux grandes baies.
  const y11 = niveau(11) + E / 2, y12 = niveau(12) - E / 2;
  for (let i = 0; i < N; i++) T.pan('evasement', i * pas, [3.2, y11], [4.75, y12 - E], L => [[-3.2 * tan, 0], [3.2 * tan, 0], [4.75 * tan, L], [-4.75 * tan, L]], { couleur: i % 2 ? C.corail : C.creme, porteur: true, decor: [{ contour: rond(0, 1.15, 0.3, 14), couleur: i % 2 ? C.creme : C.corail }] });
  T.etage(11, { hx: 2, hz: 2, noyau: [0.8, 0.8, 0], papiers: DEDANS.ronde.papiers, pleins: true });
  T.dalle('ceinture-12', 12, ronde(N, 5), { couleur: C.kraftClair, matiere: 'ondule', decor: [{ contour: ronde(N, 4.2), couleur: C.rose }] });
  const y = niveau(12) + E / 2, h = niveau(13) - E / 2 - y;
  for (let i = 0; i < N; i++) {
    const l = 2 * 4.6 * tan, o = T.main([rect(0, 0.3, l - 0.5, 0.95)]);
    T.mur('salle', i * pas, 4.6, y, rect(0, 0, l, h), { couleur: blanc(i), dos: blanc(i), trous: o });
    if (i % 3) T.vitre('vitre', i * pas, 4.6, y, 2 * (4.6 - EP) * tan, h, o, { ouvertes: 0 });
  }
  T.etage(12, { hx: 2, hz: 2, noyau: [0.8, 0.8, 0], papiers: DEDANS.ronde.papiers, pleins: true });
  for (let i = 0; i < 8; i++) { const a = (i + 0.5) * Math.PI / 4; T.meuble(i % 2 ? 'chaise' : 'table', 2.9 * Math.sin(a), y, 2.9 * Math.cos(a), a + (i % 2 ? QUART : 0), i % 2 ? C.jaune : C.corail); }
  T.dalle('ceinture-13', 13, ronde(N, 5.15), { couleur: C.kraft, matiere: 'ondule' });
  // Le parasol : douze pans, bord en feston, tenus par un mât.
  const t = niveau(13) + E / 2, H = 3.3, r0 = 5.1, r1 = 0.32;
  for (let i = 0; i < N; i++) T.pan('parasol', i * pas, [r0, t], [r1, t + H], L => [[-r0 * tan, 0], [r0 * tan, 0], [r1 * tan, L], [-r1 * tan, L]], { couleur: i % 2 ? C.corail : C.blanc, porteur: true });
  for (let i = 0; i < N; i++) T.mur('feston', i * pas, 5.15, t - 0.62, [[-5.1 * tan, 0.28], [-3.4 * tan, 0], [-1.7 * tan, 0.28], [0, 0], [1.7 * tan, 0.28], [3.4 * tan, 0], [5.1 * tan, 0.28], [5.1 * tan, 0.62], [-5.1 * tan, 0.62]], { e: EP, matiere: 'papier', role: 'decor', porteur: false, couleur: i % 2 ? C.blanc : C.corail });
  T.tube('mat', 'mur', [0, t + (H - 0.3) / 2, 0], 0.4, H - 0.3, C.kraft, true);
  T.dalle('capuchon', 0, ronde(N, 0.62), { y: t + H + 0.18, couleur: C.jaune, e: 0.16 });
  T.tube('fleche', 'antenne', [0, t + H + 0.26 + 0.8, 0], 0.26, 1.6, C.kraftClair, true);
  T.croise('etoile', 'decor', 0, t + H + 1.86, 0, 1.1, [[0.07, 0], [0.16, 0.3], [0.5, 0.5], [0.16, 0.68], [0.07, 1]], C.jaune, { cap: 0 });
}

/* ---------- Horloge : fût clair aux angles cousus, quatre cadrans, engrenages de carton, clocher et flèche ---------- */
function horloge(T) {
  const chaine = (L, h) => [-1, 1].flatMap(s => Array.from({ length: Math.floor(h / 0.53) }, (_, j) => { const w = j % 2 ? 0.62 : 0.36; return { contour: rect(s * (L / 2 - w / 2 - 0.02), 0.06 + j * 0.53, w, 0.4), couleur: C.corail }; }));
  T.dalle('socle', 0, carre(7.2), { couleur: C.kraft, matiere: 'ondule' });
  volume(T, { teintes: 'horloge', nom: 'pied', k0: 0, k1: 2, l: 6.4, p: 6.4, couleur: C.corail, meubles: 6,
    face: i => ({ trous: [arche(0, i ? 0.4 : 0.02, 1.7, i ? 2.1 : 2.2), arche(-2.1, 0.5, 0.8, 1.8), arche(2.1, 0.5, 0.8, 1.8)], vitre: { plus: i ? [] : battants(1.7, 1.75, C.vertFonce) }, decor: [{ contour: rect(0, 2.7, 6.1, 0.18), couleur: C.creme }] }) });
  entree(T, 3.2, E, C.vertFonce);
  ceinture(T, 2, 6.8, 6.8);
  volume(T, { teintes: 'horloge', nom: 'fut', k0: 2, k1: 10, l: 4.6, p: 4.6, couleur: C.creme, matiere: 'carton', noyau: [0.8, 0.6, -0.4],
    face: (i, h, b, L) => ({ trous: grille([-0.72, 0.72], [0.4, 2], (x, y) => arche(x, y, 0.62, 1.02)), vitre: { couleur: C.bleuFonce, rideau: C.rose }, decor: [...chaine(L, h), ...[0.27, 1.87].map(y => ({ contour: rect(0, y, 2.3, 0.1), couleur: C.vertFonce }))] }) });
  ceinture(T, 10, 6.9, 6.9);
  // Chambre de l'horloge : un seul volume de deux étages, plein de roues.
  const y = niveau(10) + E / 2, h = niveau(12) - E / 2 - y, R = 1.38, yc = h / 2;
  for (let i = 0; i < 4; i++) {
    const L = i % 2 ? 6.2 - 2 * E : 6.2, d = 3.1 - E, cap = i * QUART;
    T.mur('chambre', cap, d, y, rect(0, 0, L, h), { couleur: C.bleuFonce, matiere: 'ondule', decor: [-1, 1].flatMap(a => [0.35, h - 0.35].map(b => ({ contour: rond(a * 2.3, b, 0.24, 4), couleur: C.jaune }))) });
    T.mur('cerclage', cap, d + E, y, rond(0, yc, R + 0.14, 28), { role: 'cadran', porteur: false, couleur: C.jaune });
    T.mur('cadran', cap, d + 2 * E, y, rond(0, yc, R, 28), { role: 'cadran', porteur: false, couleur: C.blanc, decor: Array.from({ length: 12 }, (_, j) => { const a = j * Math.PI / 6, w = j % 3 ? 0.05 : 0.09, u = j % 3 ? 1.08 : 0.94, s = Math.sin(a), c = Math.cos(a); return { contour: [[-w, u], [w, u], [w, 1.26], [-w, 1.26]].map(([p, q]) => [p * c + q * s, yc - p * s + q * c]), couleur: C.bitume }; }) });
    const aiguille = (nom, a, l, w, n) => { const s = Math.sin(a), c = Math.cos(a); T.mur(nom, cap, d + 3 * E + n * 0.06, y, [[-w, -0.25], [w, -0.25], [w * 1.5, l * 0.7], [0, l], [-w * 1.5, l * 0.7]].map(([p, q]) => [p * c + q * s, yc - p * s + q * c]), { role: 'cadran', porteur: false, e: 0.06, couleur: n ? C.rouge : C.bitume }); };
    aiguille('heures', 5.2, 0.8, 0.09, 0); aiguille('minutes', 1.05, 1.12, 0.06, 1);
  }
  T.etage(10, { noyau: [0.8, 0.6, -0.9], haut: 2, papiers: [C.kraftClair], pleins: true });
  const roue = (x, v, z, r, n, couleur, a = 0) => {
    const dents = Array.from({ length: n }, (_, i) => [[-0.3, 0], [-0.2, 0.15], [0.2, 0.15], [0.3, 0]].map(([p, q]) => { const g = a + (i + p) * 2 * Math.PI / n; return [(r + q) * Math.cos(g), (r + q) * Math.sin(g)]; })).flat();
    const jours = r > 0.6 ? Array.from({ length: 5 }, (_, i) => rond(0.58 * r * Math.cos(i * 1.2566), 0.58 * r * Math.sin(i * 1.2566), r * 0.2, 12)) : [];
    T.feuille('roue', 'roue', [x, y + v, z], [1, 0, 0], [0, 1, 0], dents, { couleur, trous: [rond(0, 0, 0.14, 12), ...jours] });
  }, zf = -0.3, essieu = (x, v, de) => T.tube('essieu', 'roue', [x, y + v, (de + 2.12) / 2], 0.24, 2.12 - de, C.kraftClair, false, [Math.SQRT1_2, 0, 0, Math.SQRT1_2]);
  roue(-0.45, 1.5, 0.6, 1.05, 18, C.jaune); roue(0.4, 2.1, 1.0, 0.7, 12, C.corail, 0.2); roue(0.4, 2.1, 1.5, 0.45, 8, C.turquoise); roue(-0.45, 1.5, 1.5, 0.3, 6, C.rouge, 0.3); roue(1.7, 1.1, 0.8, 0.9, 16, C.rose, 0.1); roue(1.7, 1.1, 1.5, 0.42, 8, C.violet);
  essieu(-0.45, 1.5, zf); essieu(0.4, 2.1, 0.72); essieu(1.7, 1.1, 0.72);
  // Le bâti ajouré qui porte les essieux devant, sans cacher les roues.
  T.feuille('bati', 'bati', [0, y, 2.02], [1, 0, 0], [0, 1, 0], [[-0.65, 0], [-0.25, 0], [-0.25, 1.3], [0.4, 1.78], [1.5, 1], [1.5, 0], [1.9, 0], [1.9, 1.3], [0.45, 2.4], [-0.65, 1.72]], { couleur: C.kraft, matiere: 'ondule', trous: [rond(-0.45, 1.5, 0.13, 12), rond(0.4, 2.1, 0.13, 12), rond(1.7, 1.1, 0.13, 12)] });
  ceinture(T, 12, 6.9, 6.9);
  // Clocher ouvert aux quatre vents.
  const c = niveau(12) + E / 2, H = 2.1;
  for (let i = 0; i < 4; i++) T.mur('clocher', i * QUART, 2.2 - E, c, [[-(i % 2 ? 2.2 - E : 2.2), 0], [-1.35, 0], ...Array.from({ length: 9 }, (_, j) => [-1.35 * Math.cos(Math.PI * j / 8), 0.5 + 1.25 * Math.sin(Math.PI * j / 8)]), [1.35, 0], [i % 2 ? 2.2 - E : 2.2, 0], [i % 2 ? 2.2 - E : 2.2, H], [-(i % 2 ? 2.2 - E : 2.2), H]], { couleur: C.creme, decor: [-1, 1].map(s => ({ contour: rect(s * 1.7, 0.1, 0.3, 1.5), couleur: C.corail })) });
  T.dalle('toit', 0, carre(5.6), { y: c + H + E / 2, couleur: C.kraft, matiere: 'ondule' });
  T.tube('joug', 'decor', [0, c + H - 0.2, 0], 0.2, 0.4, C.kraft);
  T.croise('cloche', 'decor', 0, c + 0.75, 0, 0.95, [[0.52, 0], [0.4, 0.2], [0.33, 0.7], [0.2, 0.94], [0.12, 1]], C.jaune, { cap: 0.785, e: 0.12 });
  for (const a of [-1, 1]) for (const b of [-1, 1]) T.croise('pinacle', 'decor', a * 2.8, c, b * 2.8, 2, [[0.26, 0], [0.26, 0.4], [0.38, 0.4], [0.06, 1]], C.vertFonce, { cap: 0 });
  const t = c + H + E, F = 4.9;
  for (let i = 0; i < 4; i++) T.pan('fleche', i * QUART, [2.35, t], [0.13, t + F], L => [[-2.35, 0], [2.35, 0], [0.13, L], [-0.13, L]], { couleur: i % 2 ? C.vertFonce : C.vert, porteur: true,
    decor: [0.5, 1.15, 1.8, 2.45, 3.1, 3.75].map(v => { const g = 2.35 - 2.22 * v / L0(F) - 0.06, n = Math.max(1, Math.round(g / 0.35)), f = [[g, v + 0.16], [-g, v + 0.16]]; for (let j = 0; j < n; j++) f.push([-g + 2 * g * (j + 0.5) / n, v - 0.12], [-g + 2 * g * (j + 1) / n, v + 0.05]); return { contour: f, couleur: i % 2 ? C.vert : C.vertFonce }; }) });
  T.tube('epi', 'antenne', [0, t + F + 0.7, 0], 0.3, 1.4, C.kraftClair, true);
  T.feuille('girouette', 'decor', [0, t + F + 1.4, 0], [1, 0, 0], [0, 1, 0], [[-0.05, 0], [0.05, 0], [0.05, 0.2], [0.5, 0.2], [0.5, 0.08], [0.85, 0.3], [0.5, 0.52], [0.5, 0.4], [-0.3, 0.4], [-0.55, 0.6], [-0.55, 0], [-0.3, 0.2], [-0.05, 0.2]], { e: 0.08, couleur: C.rouge });
}
const L0 = F => Math.hypot(2.22, F);

const VARIANTES = { rouge, gradins, ronde: tourRonde, horloge };
export const variantes = Object.keys(VARIANTES);
/** Rend le Plan d'une tour. `variante` : 'rouge', 'gradins', 'ronde' ou 'horloge' ; la graine change l'intérieur et la coupe. */
export function construire({ graine = 1, variante = 'rouge' } = {}) {
  const T = etabli(variante, graine);
  (VARIANTES[variante] ?? rouge)(T);
  return T.finir(['socle']);
}
