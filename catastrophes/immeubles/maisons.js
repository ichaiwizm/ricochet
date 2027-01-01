/* Petites maisons, 4 à 6 m au faîte : sept habitants, chacun sa silhouette.
   construire({ graine, variante, largeur, profondeur, etages }) → Plan. `etages` : 1 ou 2 (au-delà, 2). `variante` : nom, numéro, ou rien (tirée au sort). */
import * as O from './outils-rue.js';
const { K, AV, AR, DR, GA, E, d, rect, ovale, etoile, corolle } = O, { PI, max, min, cos, sin } = Math;
const BAS = 1.75, HAUT = 1.5, VIFS = [K.rouge, K.jaune, K.turquoise, K.violet, K.orange, K.bleu, K.rose, K.vert];
const poserA = (p, lieu) => { p.p = lieu; return p; };
const rondCroix = (y, t, cadre) => [d(ovale(0, y, t, t, 16), K.bleu), d(rect(0, y, 0.05, t), K.creme), d(rect(0, y, t, 0.05), K.creme), d(O.anneau(0, y, t * 0.96, t * 1.3, 0, PI), cadre), d(O.anneau(0, y, t * 0.96, t * 1.3, PI, 2 * PI), cadre)];

const H = {
  pecheur: { // hublots, tuiles en écailles, poissons qui sèchent, bouées au mur
    teintes: [[K.bleu, K.ciel, K.corail, K.blanc], [K.turquoise, K.creme, K.orange, K.blanc]], etages: 2, axe: AV, m: 1.55, fen: { forme: 'rond', lf: 0.66, hf: 0.66, vide: 0.5 }, style: t => ({ cadre: t[3] }), ecailles: t => [t[2], K.rouge],
    pignon: (t, h) => [d(O.poisson(0, -h * 0.16, 1.05, 0.62), t[2]), d(ovale(-0.3, -h * 0.13, 0.1), K.blanc)],
    bouees: true, plus(c, b, t, T, s) {
      O.cheminee(c, T.sur(1, 0), [b.L * 0.24, T.a(b.L * 0.24) - 0.3, -b.P * 0.2], { h: 0.95, l: 0.44, couleur: K.creme });
      const z = b.P / 2 + 0.95, x = -s * b.L * 0.2, l = 1.9, ps = [-1, 1].map(k => c.tube('sechoir', 0.1, 1.15, [x + k * l / 2, 0.575, z], { couleur: K.kraft, ancre: true })), f = c.boite('sechoir-fil', [l + 0.2, 0.05, 0.05], AV, [x, 1.08, z], { couleur: K.bitume }); ps.forEach(p => c.lier(f, p, 'languette'));
      [K.orange, K.gris, K.corail].forEach((k, i) => c.lier(poserA(c.plaque('poisson', [0.62, 0.42, 0.04], AV, [0, 0, 0], { couleur: k, rz: PI / 2 + c.r.entre(-0.1, 0.1), contour: O.poisson(0, 0, 0.62, 0.42), decor: O.deuxFaces([d(ovale(-0.18, 0.04, 0.06), K.blanc)]) }), [x + (i - 1) * 0.56, 0.75, z]), f, 'languette'));
    },
  },
  jardiniere: { // grand toit bas, glycine, carrés de légumes, nichoir
    teintes: [[K.creme, K.jaune, K.vertFonce, K.rose], [K.rose, K.creme, K.vert, K.jaune]], etages: 1, axe: DR, m: 2.3, fen: { lf: 0.7, hf: 0.8, vide: 0.6 }, style: t => ({ volet: t[2], fleurs: [K.rose, K.jaune, K.blanc] }),
    lierre: true, pignon: (t) => rondCroix(-0.45, 0.6, t[2]), porche: true,
    plus(c, b, t, T, s) {
      O.cheminee(c, T.sur(1, s > 0 ? 1 : 0), [s * b.L * 0.3, T.a(b.P * 0.2) - 0.3, -b.P * 0.2], { h: 1, l: 0.46, couleur: K.corail });
      for (let i = 0; i < 2; i++) O.plante(c, null, [-s * (b.L * 0.34 - i * 1.0), 0, b.P / 2 + 0.55], { l: 0.72, h: 0.55, pot: K.kraft, fleurs: i ? [K.orange] : [K.rose, K.blanc], ancre: true });
      const x = -s * (b.L / 2 - 0.1), z = b.P / 2 + 1.05, m = c.tube('mat', 0.09, 1.6, [x, 0.8, z], { couleur: K.kraft, ancre: true }); O.cabanon(c, m, [x, 1.58, z], { l: 0.5, p: 0.42, h: 0.4, couleur: K.turquoise, toit: [K.rouge, K.corail], nom: 'nichoir', decor: [d(ovale(0, 0, 0.17), K.bitume)] });
      for (const k of [0, 1]) O.cabanon(c, T.sur(-1, k), [(k ? 1 : -1) * b.L * 0.24, T.a(b.P * 0.3) - 0.42, b.P * 0.3], { l: 0.8, p: 0.9, h: 0.72, couleur: t[0], toit: [t[2], t[3]], nom: 'lucarne', decor: [d(c.main(rect(0, -0.1, 0.46, 0.5)), K.bleu), d(rect(0, -0.1, 0.05, 0.5), K.creme)] });
    },
  },
  famille: { // chaque fenêtre sa couleur, lessive, cerf-volant accroché au toit
    teintes: [[K.jaune, K.creme, K.rouge, K.bleu], [K.orange, K.jaune, K.bleuFonce, K.rouge], [K.vert, K.creme, K.violet, K.orange]], etages: 2, axe: AV, m: 1.6, bicolore: true, fen: { lf: 0.58, hf: 0.8, vide: 0.42 }, style: (t, k) => ({ cadre: VIFS[k % 8], appui: K.creme }), balcon: true,
    pignon: (t, h) => [d(etoile(0, -h * 0.14, 0.85), t[3]), d(etoile(0, -h * 0.14, 0.4), K.blanc)],
    plus(c, b, t, T, s) {
      const m = c.tube('mat', 0.07, 1.1, [0, T.y + 0.6, -b.P * 0.24], { couleur: K.kraft }); c.lier(m, 'faitage', 'languette');
      const k = poserA(c.plaque('cerf-volant', [1, 1.3, 0.04], 0.3, [0, 0, 0], { couleur: K.rouge, matiere: 'papier', rz: 0.35, contour: [[0, -0.65], [0.5, 0.22], [0, 0.65], [-0.5, 0.22]], decor: O.deuxFaces([d([[0, -0.65], [0.5, 0.22], [0, 0.22]], K.jaune), d([[0, 0.22], [0, 0.65], [-0.5, 0.22]], K.bleu)]) }), [0, T.y + 1.35, -b.P * 0.24]); c.lier(k, m, 'languette');
      O.linge(c, null, [-s * b.L * 0.14, 0, -b.P / 2 - 0.9], { long: 3, h: 1.3, ancre: true });
      c.lier(c.boite('boite-aux-lettres', [0.3, 0.26, 0.22], AV, [-s * (b.L / 2 - 0.2), 0.86, b.P / 2 + 0.8], { couleur: K.rouge }), c.tube('piquet', 0.08, 0.75, [-s * (b.L / 2 - 0.2), 0.375, b.P / 2 + 0.8], { couleur: K.kraft, ancre: true }), 'languette');
    },
  },
  chats: { // étroite, toit pointu, des chats aux fenêtres et sur le faîte
    teintes: [[K.rose, K.creme, K.violet, K.turquoise], [K.corail, K.rose, K.bleuFonce, K.creme], [K.violet, K.rose, K.corail, K.jaune]], etages: 2, axe: AV, m: 2.1, l: [4, 4.5], fen: { forme: 'arc', lf: 0.66, hf: 0.92, vide: 0.5 }, style: t => ({ cadre: K.blanc, appui: t[2] }), rideau: K.jaune, chats: true, ecailles: t => [t[2], t[3]],
    pignon: (t, h) => [d(O.coeur(0, -h * 0.2, 0.6), t[2])],
    plus(c, b, t, T, s) {
      for (const [z, k, cap] of [[b.P * 0.24, K.bitume, DR], [-b.P * 0.05, K.orange, DR], [-b.P * 0.34, K.blanc, 0.9]]) { const h = c.r.entre(0.7, 0.85); c.lier(poserA(c.plaque('chat', [h * 0.9, h, 0.08], cap, [0, 0, 0], { couleur: k, contour: O.chat(0, 0, h * 0.9, h), decor: O.deuxFaces([-1, 1].map(q => d(ovale(q * 0.08, h * 0.22, 0.06, 0.08, 6), k === K.bitume ? K.jaune : K.bitume))) }), [0, T.y + 0.12 + h / 2, z]), 'faitage', 'languette'); }
      O.cheminee(c, T.sur(s, 0), [s * b.L * 0.26, T.a(b.L * 0.26) - 0.35, -b.P * 0.1], { h: 1.1, l: 0.42, couleur: K.creme });
      O.plante(c, null, [-s * b.L * 0.36, 0, b.P / 2 + 0.4], { pot: t[3], ancre: true });
    },
  },
  astronome: { // toit-terrasse bleu nuit, coupole en rondelles de carton, lunette pointée
    teintes: [[K.bleuFonce, K.violet, K.jaune, K.creme], [K.violet, K.bleuFonce, K.orange, K.creme]], etages: 2, toit: 'plat', fen: { lf: 0.5, hf: 0.88, vide: 0.5 }, style: t => ({ cadre: t[2], appui: t[3] }), etoiles: true, lumiere: 0.5,
    plus(c, b, t, T, s) {
      const x = -s * (b.L / 2 - 1.3), z = -b.P / 2 + 1.35, g = c.tube('coupole', 2, 0.55, [x, T.y + 0.275, z], { couleur: t[3] }); c.lier(g, T.sur, 'plancher', { n: 2 }); let y = T.y + 0.55, bas = g;
      for (const [q, e, k] of [[2.12, 0.1, t[2]], ...[0.15, 0.3, 0.45, 0.6, 0.75].map(h => [1.96 * Math.sqrt(1 - (h * 1.2) ** 2), 0.15, K.blanc])]) { const u = c.tube('coupole-rondelle', q, e, [x, y + e / 2, z], { couleur: k }); c.lier(u, bas, 'plancher'); bas = u; y += e; } T.sommet = y;
      const q = O.quat(s * 0.6, 0.85), v = O.tourner(q, [0, 1, 0]), f = c.tube('lunette', 0.34, 1.5, [0, 0, 0], { couleur: K.rouge }), e = c.tube('lunette-bout', 0.46, 0.24, [0, 0, 0], { couleur: K.jaune }); f.q = e.q = q; f.p = [x + v[0] * 1.05, y - 0.62 + v[1] * 1.05, z + v[2] * 1.05]; e.p = [x + v[0] * 1.9, y - 0.62 + v[1] * 1.9, z + v[2] * 1.9]; c.lier(f, 'coupole-rondelle-4', 'plancher'); c.lier(e, f, 'languette');
      const k = c.boite('coffre', [0.8, 0.4, 0.5], AV, [s * b.L * 0.22, T.y + 0.2, b.P * 0.22], { couleur: K.turquoise }); c.lier(k, T.sur, 'languette');
    },
  },
  pigeons: { // pigeonnier à cheval sur le toit, oiseaux posés
    teintes: [[K.creme, K.turquoise, K.corail, K.bleuFonce], [K.ciel, K.blanc, K.rouge, K.orange]], etages: 1, axe: DR, m: 1.75, bicolore: true, bas: 1.9, fen: { lf: 0.7, hf: 0.9, vide: 0.56 }, style: t => ({ volet: t[3], appui: K.kraft, linteau: K.kraft }), pignon: t => rondCroix(-0.3, 0.56, t[3]), porche: true,
    plus(c, b, t, T, s) {
      const trous = [-0.26, 0.26].flatMap(x => [-0.28, 0.08].map(y => d(O.arche(x, y, 0.24, 0.28), K.bitume))); O.cabanon(c, T.sur(1, s > 0 ? 0 : 1), [-s * b.L * 0.2, T.y - 0.25, 0], { l: 1.15, p: 1.1, h: 1.05, couleur: t[1], toit: [t[2], K.jaune], nom: 'pigeonnier', decor: [...trous, d(rect(0, -0.5, 1.05, 0.08), K.kraft)] });
      const oi = (x, y, z, k, sur, cap) => c.lier(poserA(c.plaque('pigeon', [0.62, 0.5, 0.05], cap, [0, 0, 0], { couleur: k, contour: O.oiseau(0, 0, 0.62, 0.5), decor: O.deuxFaces([d(ovale(0.05, -0.02, 0.26, 0.14, 8, -0.3), K.gris), d(ovale(-0.17, 0.13, 0.04, 0.04, 6), K.bitume)]) }), [x, y, z]), sur, 'languette');
      for (const [q, k] of [[0.12, K.blanc], [0.28, K.ciel], [0.42, K.rose]]) oi(s * b.L * q, T.y + 0.5, 0, k, 'faitage', c.r.parmi([0, PI]) + c.r.entre(-0.4, 0.4));
      O.cheminee(c, T.sur(1, s > 0 ? 1 : 0), [s * b.L * 0.26, T.a(b.P * 0.24) - 0.3, -b.P * 0.24], { h: 0.95, l: 0.44, couleur: K.creme });
    },
  },
  bricoleur: { // garage, toit rafistolé, échelle, roue dentée
    teintes: [[K.vert, K.kraftClair, K.orange, K.rouge], [K.orange, K.kraftClair, K.turquoise, K.bleuFonce]], etages: 2, axe: AV, m: 1.4, rapiece: true, fen: { lf: 0.72, hf: 0.72, vide: 0.42 }, style: (t, k) => k % 2 ? { cadre: K.creme, appui: K.kraft } : { volet: t[2], appui: K.kraft }, garage: true,
    pignon: (t, h) => [d(etoile(0, -h * 0.14, 0.9, 10, 0.78), K.gris), d(ovale(0, -h * 0.14, 0.34), t[2])],
    plus(c, b, t, T, s) {
      const x = s * b.L * 0.34, z = -b.P / 2, m = b.etage(AR, 1), ec = c.plaque('echelle', [0.62, 3.3, 0.07], AR, [0, 0, 0], { couleur: K.kraftClair, rx: -0.12, trous: Array.from({ length: 8 }, (_, i) => rect(0, -1.42 + i * 0.405, 0.42, 0.3)), ancre: true }); poserA(ec, [x, 1.65, z - 0.26]); c.lier(ec, m, 'languette');
      const a = c.tube('antenne', 0.07, 1.2, [0, T.y + 0.65, -b.P * 0.2], { couleur: K.bitume }); c.lier(a, 'faitage', 'languette'); [0.9, 0.62, 0.4].forEach((l, i) => c.lier(poserA(c.boite('antenne-brin', [l, 0.05, 0.05], 0.3, [0, 0, 0], { couleur: K.bitume }), [0, T.y + 1.15 - i * 0.17, -b.P * 0.2]), a, 'languette'));
      for (let i = 0; i < 3; i++) { const q = poserA(c.boite('caisse', [0.5, 0.36, 0.42], c.r.entre(-0.3, 0.3), [0, 0, 0], { couleur: [K.kraft, K.rouge, K.kraftClair][i], ancre: i < 2 }), [-s * b.L * 0.3 + (i === 1 ? 0.6 : i === 2 ? 0.28 : 0), i === 2 ? 0.54 : 0.18, z - 0.42]); if (i === 2) c.lier(q, 'caisse', 'languette'); }
    },
  },
};
export const VARIANTES = Object.keys(H);

/** Une maison. Perron et jardin débordent de 1,4 m au plus, devant comme derrière. */
export function construire({ graine = 1, variante, largeur, profondeur, etages } = {}) {
  const c = O.chantier('maison', `maison-${graine}`, 60), r = c.r, tirage = r.parmi(VARIANTES), nom = typeof variante === 'number' ? VARIANTES[variante % VARIANTES.length] : H[variante] ? variante : tirage, v = H[nom];
  const t = r.parmi(v.teintes), s = r() < 0.5 ? -1 : 1, [l0, l1] = v.l ?? [4.6, 5.5], L = max(3.9, min(7, largeur ?? r.entre(l0, l1))), P = max(3.8, min(7, profondeur ?? r.entre(4.2, 5.2)));
  const deux = v.toit === 'plat' || v.garage || v.balcon || (etages ?? v.etages) > 1, niveaux = deux ? [BAS, HAUT] : [v.bas ?? BAS], m = min(deux ? v.m ?? 0.5 : max(v.m, 2.3), 6 - niveaux.reduce((a, b) => a + b, 0) ) * r.entre(0.92, 1), lg = v.garage ? min(2.1, L * 0.42) : 0, xp = v.garage ? s * (L / 2 - 0.65) : s * (L / 2 - r.entre(0.75, 1.1));
  const entree = O.baiePorte(xp, niveaux[0], { h: 1.32, arc: v.fen.forme === 'arc' }), garage = lg && { x: -s * (L / 2 - 0.35 - lg / 2), y: -niveaux[0] / 2 + 0.07 + 0.64, l: lg, h: 1.28, forme: 'rect', libre: 0 };
  const habitant = v.chats ? () => r() < 0.55 ? O.chatAssis(r.parmi([K.bitume, K.orange, K.blanc])) : undefined : () => undefined, vitres = l => l.flatMap(a => O.carreaux(c, a, { rideau: v.rideau ?? K.creme, lumiere: v.lumiere, habitant: habitant() }));
  const semis = (l, h, baies) => { const o = []; for (let i = 0; i < 9; i++) { const x = r.entre(-l / 2 + 0.2, l / 2 - 0.2), y = r.entre(-h / 2 + 0.2, h / 2 - 0.15); if (baies.every(b => Math.abs(b.x - x) > b.l / 2 + 0.22 || Math.abs(b.y - y) > b.h / 2 + 0.22)) o.push(d(i % 4 ? etoile(x, y, r.entre(0.14, 0.26)) : O.lune(x, y, 0.28), i % 3 ? K.jaune : K.blanc)); } return o; };
  const grimpe = (l, h, cote) => Array.from({ length: 26 }, (_, i) => { const q = i / 26, x = cote * (l / 2 - 0.16 - r() ** 2 * 0.75 * (q + 0.25)), y = -h / 2 + 0.12 + q * (h - 0.25); return i % 4 === 3 ? d(corolle(x, y, 0.19), K.violet) : d(ovale(x, y, 0.3, 0.2, 7, r.entre(-1, 1)), i % 2 ? K.vert : K.vertFonce); });
  const pieces = (l, h) => v.rapiece ? [0, 1, 2].flatMap(i => { const x = r.entre(-l / 2 + 0.5, l / 2 - 0.5), y = r.entre(-h * 0.25, h * 0.25); return [d(c.main(rect(x, y, r.entre(0.5, 0.8), r.entre(0.35, 0.6)), 0.05), [K.kraftClair, t[2], K.creme][i])]; }) : [];
  r(); r(); // deux tirages sans emploi, gardés pour que chaque graine rende toujours la même façade
  const b = O.corps(c, {
    L, P, niveaux, couleur: (i, cap) => cap === AR ? t[1] : i === 0 && deux && nom !== 'pecheur' ? (cap === AV ? t[1] : t[0]) : t[0],
    avant(i, l, h) {
      let baies; const bord = xp - s * 0.5; // à l'étage une rangée, en bas ce que la porte laisse
      if (i) baies = O.rangee(l, { ...v.fen, y: v.balcon ? 0.05 : 0 }); else if (v.garage) baies = [];
      else { const a = -s * (l / 2), w = Math.abs(bord - a) - 0.1; baies = O.rangee(w, { ...v.fen, y: 0.04, marge: 0.3 }).map(q => ({ ...q, x: q.x + (bord + a) / 2 })); }
      const decor = [...(v.etoiles ? semis(l, h, i ? baies : [...baies, entree]) : []), ...pieces(l, h).slice(0, i), d(c.main(rect(0, -h / 2 + 0.08, l - 0.02, 0.15)), i ? K.kraft : K.gris), ...baies.flatMap((a, k) => O.habiller(c, a, v.style(t, k * 3 + i * 2 + 1)))];
      if (!i) decor.push(...O.habiller(c, entree, { cadre: t[3] })); if (!i && garage) decor.push(...O.habiller(c, garage, { cadre: K.kraft }));
      if (!i && v.lierre) decor.push(...grimpe(l, h, -s));
      if (i && v.bouees) { const x = 0; if (baies.every(q => Math.abs(q.x - x) > q.l / 2 + 0.3)) for (let k = 0; k < 4; k++) decor.push(d(O.anneau(x, 0, 0.24, 0.5, k * PI / 2, (k + 1) * PI / 2, 4), k % 2 ? K.blanc : K.rouge)); }
      return { baies: [...baies, ...(i ? [] : [entree, ...(garage ? [garage] : [])])], decor, vitre: vitres(baies) };
    },
    arriere(i, l, h) { const baies = O.rangee(l, { lf: 0.68, hf: 0.74, vide: 0.9, marge: 0.5, y: 0.05 }); return { baies, decor: [...(v.etoiles ? semis(l, h, baies) : []), d(c.main(rect(0, -h / 2 + 0.08, l - 0.02, 0.15)), i ? K.kraft : K.gris), ...baies.flatMap((a, k) => O.habiller(c, a, { volet: k % 2 ? t[2] : t[3], appui: K.kraft })), ...(v.lierre ? grimpe(l, h, s) : [])], vitre: vitres(baies) }; },
    cote(i, l, h, cap) { const a = { x: (cap === DR ? 1 : -1) * l * 0.16, y: 0.02, l: 0.6, h: 0.76, forme: 'rect', libre: 1 }; return { decor: [...(v.etoiles ? semis(l, h, [a]) : []), ...(v.rapiece ? [d(c.main(rect(-a.x * 1.7, -0.1, 0.8, 0.6), 0.05), K.kraftClair)] : []), d(c.main(rect(0, -h / 2 + 0.08, l - 0.02, 0.15)), i ? K.kraft : K.gris), d(c.main(rect(a.x, a.y, a.l, a.h)), K.bleu), ...O.carreaux(c, a, { rideau: v.rideau }), ...O.habiller(c, a, { cadre: K.creme, appui: K.kraft }), ...(v.lierre && cap === -s * DR ? grimpe(l, h, s) : [])] }; },
  });
  const D = P / 2, face = b.etage(AV, 0), T = v.toit === 'plat' ? O.toitPlat(c, b, { couleur: t[3], parapet: t[1], corniche: t[2], decor: [d(c.main(rect(0, 0, L - 0.6, P - 0.6), 0.04), K.kraftClair), d(etoile(s * L * 0.2, P * 0.05, 1.3), t[2])] })
    : O.toitPignon(c, b, { axe: v.axe, m, couleurs: v.bicolore ? [t[2], t[3]] : [t[2], t[2]], faitage: K.kraft, mur: t[0], ecailles: v.ecailles?.(t), matiere: v.ecailles ? 'carton' : 'ondule', decor: (cap, W, G) => cap === AR ? rondCroix(-G * 0.15, 0.5, t[3]) : v.pignon(t, G) });
  if (v.rapiece) for (const q of [1, -1]) { const p = T.sur(q, q > 0 ? 1 : 0); p.decor = [d(c.main(rect(0.1, 0.1, 0.9, 0.7), 0.06), K.creme), d(c.main(rect(-0.4, -0.5, 0.7, 0.55), 0.06), t[3]), ...[-0.3, 0, 0.3].map(x => d(rect(0.1 + x, 0.48, 0.05, 0.16), K.bitume))]; }
  O.porte(c, face, AV, D, { x: xp, h: 1.32, couleur: nom === 'bricoleur' ? t[3] : t[2], arc: v.fen.forme === 'arc' }); O.marches(c, face, AV, D, { x: xp, l: 1, n: 2 });
  if (garage) { const p = c.plaque('rideau-garage', [lg - 0.05, 0.9, 0.08], AV, [garage.x, 0.07 + 1.26 - 0.45, D - E / 2], { couleur: K.gris, matiere: 'ondule', decor: [-0.3, -0.1, 0.1, 0.3].map(y => d(rect(0, y, lg - 0.15, 0.05), K.blanc)) }); c.lier(p, face, 'pli', { p: [garage.x, 1.35, D - E / 2] }); }
  // au-dessus de la porte : un auvent sur deux poteaux, ou un petit pan plié
  const ya = niveaux[0] - 0.12, la = 1.35;
  if (v.porche) { const a = c.pan('porche', AV, { y0: ya - 0.34, d0: D + 1, y1: ya, d1: D, u: xp, l: la, e: 0.12, couleur: t[3], matiere: 'ondule' }); c.lier(a, face, 'plancher'); for (const q of [-1, 1]) { const h = ya - 0.3, k = c.tube('poteau', 0.1, h, [xp + q * (la / 2 - 0.12), h / 2, D + 0.88], { couleur: K.creme, ancre: true, porteur: true }); c.lier(k, a, 'languette'); } }
  else O.auvent(c, face, AV, D, { x: xp, y: ya, l: la, sortie: 0.62, chute: 0.22, couleurs: [K.blanc, t[2] === K.blanc ? K.rouge : t[2]], n: 5, nom: 'marquise' });
  if (v.balcon) O.balcon(c, b.etage(AV, 1), AV, D, { x: -s * 0.55, y: BAS + 0.08, l: L * 0.56, couleur: t[3], motif: K.creme, style: r.entier(0, 2) });
  v.plus(c, b, t, T, s);
  return c.plan({ variante: nom, emprise: [L, P], hauteur: T.sommet ?? T.y });
}
