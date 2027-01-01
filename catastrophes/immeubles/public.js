/* Bâtiments publics de la ville en carton : gare, château d'eau, phare, grande roue, panneau.
   Chacun a sa façon de tomber, portée par le genre et la force de ses liens. */
import { COULEURS as C, EPAISSEUR } from '../socle/commun.js';
import { etabli, choisir, rect, rond, arc, arche, secteur, DROIT, COTE, COUCHE, AXE_Z, autour, mul } from './outils-port.js';

const PI = Math.PI, e = EPAISSEUR.carton;

/* La gare : la verrière de soie crève et se déchire, les arceaux restent debout puis se couchent l'un sur l'autre. */
function gare(E) {
  const teinte = E.h.parmi([C.corail, C.jaune, C.rose]), L = 5.2, M = 3.3, Z = 5, pignon = [[-L, 0], [L, 0], [L, M], ...arc(L, 0, PI, 20, 0, M).slice(1, -1), [-L, M]];
  const sol = E.dalle([17, 0.3, 11.4], [0, 0], C.kraftClair, 'ondule');
  // Façade : un éventail de vitres au-dessus de trois portes.
  const eventail = [0, 1, 2, 3, 4].map(i => secteur(1.5, 4.5, PI * i / 5 + 0.05, PI * (i + 1) / 5 - 0.05, 5, 0, M + 0.25)), portes = [-3, 0, 3].map(x => arche(1.9, 2.6, x, 0.12));
  const f = E.decoupe('facade', pignon, [0, 0.3, Z], DROIT, teinte, 'carton', { porteur: true, trous: [...eventail, ...portes, secteur(0.01, 1.15, 0.05, PI - 0.05, 8, 0, M + 0.25)], decor: [{ contour: rect(10.2, 0.28, 0, M - 0.08), couleur: C.kraft, face: 1 }, ...[-4.5, -1.5, 1.5, 4.5].map(x => ({ contour: rect(0.35, 2.9, x, 1.5), couleur: C.creme, face: 1 }))] });
  const v = E.decoupe('vitrail', [[-4.7, 0], [4.7, 0], ...arc(4.7, 0, PI, 16).slice(1, -1)], [0, M + 0.35, Z - 0.1], DROIT, C.bleu, 'papier'); E.joindre(f, v, 0.5);
  const pf = [-3, 0, 3].map((x, i) => E.feuille(`porte${i}`, 2, 2.6, [x, 1.65, Z - 0.1], DROIT, C.bleuFonce, 'papier')); E.tous(pf, f, 0.4, 'languette');
  // Fond ouvert sur les voies, arceaux et flancs.
  const ouvert = [[-L + 0.7, 0], [L - 0.7, 0], ...arc(L - 0.7, 0, PI, 16, 0, M - 0.2)], A = [f];
  for (const [i, z] of [2.5, 0, -2.5, -Z].entries()) A.push(E.decoupe(`arceau${i}`, pignon, [0, 0.3, z], DROIT, i === 3 ? teinte : C.kraft, 'carton', { porteur: true, trous: [ouvert.map(([x, y]) => [x, y + 0.14])] }));
  for (const a of A) E.joindre(a, sol, 1.6, 'pli');
  const vit = [-3.8, -1.3, 1.2, 3.7].map(x => rect(1.5, 1.7, x, 0.1)), flancs = [-1, 1].map(s => { const m = E.feuille(`flanc${s}`, 10.1, M, [s * (L + 0.06), 0.3 + M / 2, 0], COTE, teinte, 'carton', { trous: vit, porteur: true }); E.joindre(m, sol, 1.2, 'pli'); E.tous(m, A, 1); const b = E.feuille(`vitres${s}`, 9.6, 2, [s * (L - 0.04), 2.05, 0], COTE, C.bleu, 'papier'); E.joindre(b, m, 0.4); return m; });
  // Verrière : sept pans par travée, tenus par les arceaux seulement.
  const n = 7, p = PI / n, R = L + 0.03, l = 2 * R * Math.tan(p / 2);
  for (let t = 0; t < 4; t++) { const S = []; for (let k = 0; k < n; k++) { const a = p * (k + 0.5), z = 3.75 - 2.5 * t; S.push(E.piece(`soie${t}-${k}`, 'plaque', [l, 2.46, 0.03], [R * Math.cos(a), 0.3 + M + R * Math.sin(a), z], mul(autour([0, 0, 1], a - PI / 2), COUCHE), [C.ciel, C.blanc, C.turquoise][(k + t) % 3], 'soie', { decor: [-1, 0, 1].map(x => ({ contour: rect(0.07, 2.4, x * l / 3, 0), couleur: C.kraft, face: 1 })) })); } E.tous(S, [A[t], A[t + 1]], 0.22, 'languette'); }
  const faite = E.boite('faitage', [0.7, 0.16, 10.3], [0, 0.3 + M + L + 0.1, 0], C.kraft); E.tous(faite, A, 0.7);
  // Aile basse à gauche, beffroi à droite.
  const aile = [E.feuille('aileA', 2.9, 3, [-6.75, 1.8, 4.2], DROIT, C.creme, 'carton', { trous: [rect(0.7, 1.5, -0.7, -0.1), rect(0.7, 1.5, 0.7, -0.1)] }), E.feuille('aileB', 2.9, 3, [-6.75, 1.8, -4.2], DROIT, C.creme), E.feuille('aileC', 8.5, 3, [-8.15, 1.8, 0], COTE, C.creme, 'carton', { trous: [-3, -1, 1, 3].map(x => rect(0.9, 1.5, x, -0.1)) })];
  E.chaine([aile[0], aile[2], aile[1]], 0.8); E.joindre(aile[0], flancs[0], 0.8); E.joindre(aile[1], flancs[0], 0.8); E.tous(aile, sol, 0.8, 'pli');
  const bl = [E.feuille('bleuA', 2.6, 1.9, [-6.75, 1.75, 4.1], DROIT, C.bleu, 'papier'), E.feuille('bleuC', 7.8, 1.9, [-8.05, 1.75, 0], COTE, C.bleu, 'papier')]; E.joindre(bl[0], aile[0], 0.4); E.joindre(bl[1], aile[2], 0.4);
  const ta = E.boite('toitAile', [3.3, 0.2, 9], [-6.75, 3.4, 0], C.vertFonce, 'ondule'); E.tous(ta, aile, 0.6);
  E.dans('b-', [6.72, 0.3, 3.4], DROIT, () => {
    const H = 11, pan = (i, q, x, z) => E.feuille(`mur${i}`, i % 2 ? 2.56 : 2.8, H, [x, H / 2, z], q, teinte, 'carton', { porteur: true, trous: i === 2 ? [] : [rect(0.6, 1.5, 0, -2.6), rect(0.6, 1.5, 0, 0.1)], decor: [{ contour: rect(2.5, 0.22, 0, 2.1), couleur: C.kraft, face: i === 0 || i === 1 ? 1 : -1 }] });
    const T = [pan(0, DROIT, 0, 1.34), pan(1, COTE, 1.34, 0), pan(2, DROIT, 0, -1.34), pan(3, COTE, -1.34, 0)]; E.chaine(T, 1.1, 'colle', true); E.tous(T, sol, 1.3, 'pli');
    E.joindre(T[3], flancs[1], 0.5, 'languette');
    for (const y of [3.4, 6.8]) { const d = E.feuille(`plancher${y}`, 2.5, 2.5, [0, y, 0], COUCHE, C.kraft); E.tous(d, T, 0.5); const b = E.feuille(`vitre${y}`, 0.8, 1.7, [0, y === 3.4 ? 2.9 : 5.6, 1.24], DROIT, C.bleu, 'papier'); E.joindre(b, T[0], 0.3); }
    const c = E.boite('corniche', [3.3, 0.22, 3.3], [0, H + 0.11, 0], C.kraftClair, 'ondule'); E.tous(c, T, 0.8);
    const K = E.couronne('fleche', 4, 1.5, 0.02, H + 0.2, H + 3.1, C.vertFonce); E.tous(K, c, 0.6);
    // L'heure se lit sans chiffre : quatre repères et deux aiguilles.
    const h = E.h() * 2 * PI, aig = (a, l, w) => [[-w, -0.1], [w, -0.1], [w * 0.5, l], [-w * 0.5, l]].map(([x, y]) => [x * Math.cos(a) + y * Math.sin(a), y * Math.cos(a) - x * Math.sin(a)]);
    for (const [i, q, x, z] of [[0, DROIT, 0, 1.46], [1, COTE, 1.46, 0]]) { const d = E.decoupe(`cadran${i}`, rond(1.15, 24), [x, 9.4, z], q, C.blanc, 'carton', { decor: [...[0, 1, 2, 3].map(k => ({ contour: rect(k % 2 ? 0.24 : 0.12, k % 2 ? 0.12 : 0.24, 0.9 * Math.sin(k * PI / 2), 0.9 * Math.cos(k * PI / 2)), couleur: C.bitume, face: 1 })), { contour: aig(h, 0.55, 0.09), couleur: C.bitume, face: 1 }, { contour: aig(h * 12, 0.85, 0.06), couleur: C.rouge, face: 1 }] }); E.joindre(d, T[i], 0.25, 'languette'); }
  });
  // À quai : deux quais, une voie, un petit train qui attend.
  const q1 = E.boite('quai', [3, 0.5, 9], [-2.6, 0.55, -0.6], C.gris), q2 = E.boite('quai2', [3, 0.5, 9], [2.6, 0.55, -0.6], C.gris); E.tous([q1, q2], sol, 1);
  const w = E.boite('wagon', [1.7, 1.6, 6], [0, 1.1, -2], C.turquoise), tw = E.boite('toitWagon', [1.9, 0.16, 6.2], [0, 1.98, -2], C.blanc); E.joindre(w, sol, 0.3, 'languette', [0, 0.4, -2]); E.joindre(w, tw, 0.5);
}

/* Le château d'eau : les genoux de ses pieds plient d'un côté, la cuve s'assoit puis roule et se vide. */
function chateauEau(E) {
  const teinte = E.h.parmi([C.turquoise, C.corail, C.jaune]), Y = 7.6, H = 3.4, R = 2.35, n = 10, P = [];
  const sol = E.dalle([7, 0.25, 7], [0, 0], C.gris, 'ondule');
  const fond = E.decoupe('fond', rond(R + 0.25, n), [0, Y, 0], COUCHE, C.kraft, 'ondule', { porteur: true });
  const pt = (k, y) => { const a = PI / 4 + k * PI / 2, r = 2.95 - 1.2 * y / Y; return [r * Math.sin(a), y, r * Math.cos(a)]; };
  for (let k = 0; k < 4; k++) {
    const bas = E.tendre(`piedBas${k}`, pt(k, 0.25), pt(k, 3.9), [0.42, 0.42], C.kraft, 'carton', { porteur: true }), haut = E.tendre(`piedHaut${k}`, pt(k, 3.9), pt(k, Y - 0.1), [0.38, 0.38], C.kraftClair, 'carton', { porteur: true }), faible = k < 2 ? 0.75 : 1.25;
    E.joindre(bas, sol, 1.5 * faible, 'pli'); E.joindre(bas, haut, faible * 1.5, 'pli', pt(k, 3.9)); E.joindre(haut, fond, 1.6); P.push([bas, haut]);
  }
  for (let k = 0; k < 4; k++) { const j = (k + 1) % 4, c = E.tendre(`ceinture${k}`, pt(k, 3.9), pt(j, 3.9), [0.3, 0.12], C.kraft); E.tous(c, [P[k][0], P[j][0]], 0.6, 'languette'); for (const [s, a, b] of [['x', k, j], ['y', j, k]]) { const d = E.tendre(`ficelle${s}${k}`, pt(a, 0.6), pt(b, 3.7), 0.07, C.creme, 'papier'); E.joindre(d, P[a][0], 0.25, 'languette'); E.joindre(d, P[b][0], 0.25, 'languette'); } }
  // La colonne d'eau pend sous la cuve sans la porter : seuls les pieds tiennent.
  const t = E.tube('colonne', 0.6, Y - 0.75, [0, Y / 2 + 0.25, 0], C.blanc), vanne = E.tube('vanne', 1, 0.3, [0, 0.38, 0], C.bleuFonce); E.joindre(vanne, sol, 0.6); E.joindre(t, fond, 0.8);
  const cuve = E.couronne('douelle', n, R, R, Y + 0.05, Y + H, i => i % 2 ? teinte : C.blanc, 'carton', { force: 1, pan: () => ({ decor: [{ contour: rect(1.5, 0.2, 0, 1.15), couleur: C.kraft, face: 1 }, { contour: rect(1.5, 0.2, 0, -1.3), couleur: C.kraft, face: 1 }] }) }); E.tous(cuve, fond, 0.9);
  const eau = E.decoupe('eau', rond(R - 0.1, n), [0, Y + 2.4, 0], COUCHE, C.mer, 'soie'); E.tous(eau, cuve, 0.15, 'languette');
  const toit = E.couronne('toit', n, R + 0.35, 0.03, Y + H, Y + H + 1.7, C.rouge); toit.forEach((x, i) => E.joindre(x, cuve[i], 0.5, 'languette'));
  const b = E.tube('bouton', 0.4, 0.5, [0, Y + H + 1.85, 0], C.jaune); E.tous(b, toit, 0.2);
  const ec = E.feuille('echelle', 0.7, Y + 2, [0, Y / 2 + 1.1, R + 0.19], DROIT, C.blanc, 'carton', { trous: Array.from({ length: 16 }, (_, i) => rect(0.46, 0.44, 0, -4.4 + i * 0.585)) }); E.joindre(ec, cuve[0], 0.4, 'languette'); E.joindre(ec, fond, 0.4, 'languette');
}

/* Le phare : ses tranches se décalent comme une pile de bols, la lanterne part devant. */
function phare(E) {
  const n = 8, teinte = E.h.parmi([C.rouge, C.bleu, C.corail]), H = 2.9, r = y => 2.15 - 0.085 * y;
  const sol = E.decoupe('sol', rond(3.9, 10), [0, 0.11, 0], COUCHE, C.gris, 'ondule'); E.ancrer(sol);
  const socle = E.couronne('socle', n, 3, 2.7, 0.22, 1.2, C.kraftClair, 'ondule'); E.tous(socle, sol, 1.3, 'pli'); E.ancrer(socle);
  let sous = E.decoupe('dalle', rond(2.95, n), [0, 1.26, 0], COUCHE, C.kraft); E.tous(sous, socle, 1.1);
  for (let i = 0; i < 4; i++) {
    const y = 1.32 + i * (H + 0.12), f = E.couronne(`fut${i}-`, n, r(y - 1.3), r(y + H - 1.3), y, y + H, i % 2 ? C.blanc : teinte, 'carton', { force: 1.4, pan: (k, w0, w1, s) => (k === 0 && i ? { trous: [arche(0.62, 1.1, 0, -0.5)], porteur: true } : k === 0 ? { decor: [{ contour: arche(0.95, 1.9, 0, -s / 2 + 0.03), couleur: C.bleuFonce, face: 1 }, { contour: rond(0.06, 8, 0.28, -0.55), couleur: C.jaune, face: 1 }], porteur: true } : { porteur: true }) });
    E.tous(f, sous, i ? 0.8 : 1.3, i ? 'colle' : 'pli');
    if (i) { const v = E.feuille(`vitre${i}`, 0.8, 1.3, [0, y + H / 2, r(y + H / 2 - 1.3) - 0.09], DROIT, C.bleu, 'papier'); E.joindre(v, f[0], 0.3); }
    sous = E.decoupe(`plancher${i}`, rond(i === 3 ? 2.15 : r(y + H - 1.3) + 0.12, n), [0, y + H + 0.06, 0], COUCHE, C.kraft); E.tous(sous, f, 0.8);
  }
  const Y = 1.32 + 4 * (H + 0.12), balcon = E.couronne('balcon', n, 1.9, 1.95, Y, Y + 0.75, C.blanc, 'carton', { force: 0.3, pan: (k, a, b) => ({ trous: [-0.5, 0, 0.5].map(x => rect(0.28, 0.45, x * 0.8, 0)) }) }); E.tous(balcon, sous, 0.3, 'languette');
  const lan = E.couronne('lanterne', n, 1.05, 1.05, Y, Y + 1.7, C.jaune, 'soie', { force: 0.5, pan: () => ({ decor: [{ contour: rect(0.09, 1.7, -0.4, 0), couleur: C.bitume, face: 1 }, { contour: rect(0.86, 0.09, 0, 0), couleur: C.bitume, face: 1 }] }) }); E.tous(lan, sous, 0.3, 'languette');
  const feu = E.tube('lampe', 0.6, 1.66, [0, Y + 0.83, 0], C.orange, 'carton'); E.joindre(feu, sous, 0.9, 'languette');
  const cl = E.decoupe('plafond', rond(1.35, n), [0, Y + 1.76, 0], COUCHE, C.kraft); E.joindre(feu, cl, 0.9); E.tous(cl, lan, 0.3);
  const t = E.couronne('chapeau', n, 1.4, 0.03, Y + 1.82, Y + 3.1, teinte); E.tous(t, cl, 0.5); const b = E.tube('pointe', 0.16, 1.1, [0, Y + 3.5, 0], C.jaune); E.tous(b, t, 0.2);
}

/* La grande roue : l'essieu quitte ses fourches, la roue entière retombe sur sa jante et s'en va en roulant ; les nacelles s'égrènent par les jantes ouvertes. */
function roue(E) {
  const Y = 8.1, R = 7.1, G = 5, n = 12, T = [C.rouge, C.jaune, C.turquoise, C.orange, C.violet, C.vert], cote = { 1: [], [-1]: [] };
  const sol = E.dalle([11, 0.25, 6.4], [0, 0], C.kraftClair, 'ondule');
  const moyeu = E.tube('essieu', 0.7, 2.94, [0, Y, 0], C.bitume, 'carton', AXE_Z, { porteur: true });
  for (const s of [1, -1]) {
    for (let i = 0; i < 6; i++) { const a = i * PI / 3, b = a + PI / 3, m = (a + b) / 2, trou = [[a, m], [m, b]].flatMap(([u, v]) => [[1, 3.5], [3.8, R - 0.65]].map(([r0, r1]) => { const k = r => 0.13 / r; return [...arc(r1, u + k(r1), v - k(r1), 4), ...arc(r0, v - k(r0), u + k(r0), 3)]; }));
      cote[s].push(E.decoupe(`jante${s}-${i}`, secteur(0.36, R, a, b, 8), [0, Y, s * 0.95], DROIT, T[i], 'carton', { porteur: true, roule: [0, 0, -0.7], trous: trou, decor: [1, -1].flatMap(face => [0, 1, 2, 3].map(k => ({ contour: rond(0.13, 8, (R - 0.32) * Math.cos(a + PI / 12 * (k + 0.5)), (R - 0.32) * Math.sin(a + PI / 12 * (k + 0.5))), couleur: C.blanc, face }))) })); }
    E.chaine(cote[s], 6, 'colle', true); E.tous(cote[s], moyeu, 6);
    const et = E.decoupe(`etoile${s}`, Array.from({ length: 16 }, (_, k) => { const r = k % 2 ? 0.75 : 1.35, a = k * PI / 8; return [r * Math.cos(a), r * Math.sin(a)]; }), [0, Y, s * 1.09], DROIT, C.creme); E.tous(et, cote[s], 0.5); E.joindre(et, moyeu, 1);
    // Fourche en A : l'essieu s'arrête au ras des paliers, rien ne le rattrape quand ils lâchent.
    // La fourche est bien plus solide que le palier : arrachée avec la roue, elle l'empêcherait de rouler.
    const P = [-1, 1].map(x => E.tendre(`jambe${s}-${x}`, [x * 4.2, 0.25, s * 2.7], [x * 0.2, Y - 0.45, s * 1.6], [0.5, 0.26], C.bleu, 'carton', { porteur: true })); E.tous(P, sol, 4); E.joindre(P[0], P[1], 4);
    const pal = E.decoupe(`palier${s}`, rond(0.75, 12), [0, Y - 0.1, s * 1.53], DROIT, C.bleuFonce); E.tous(pal, P, 4); E.joindre(pal, moyeu, 0.5, 'languette', [0, Y, s * 1.47]);
    const tr = E.tendre(`traverse${s}`, [-2.6, 3.9, s * 2.27], [2.6, 3.9, s * 2.27], [0.35, 0.14], C.bleu); E.tous(tr, P, 0.7);
  }
  for (let i = 0; i < n; i++) {
    const a = i * PI / 6, x = G * Math.cos(a), y = Y + G * Math.sin(a), b = E.tube(`barre${i}`, 0.2, 1.8, [x, y, 0], C.blanc, 'carton', AXE_Z); E.proches(b, [...cote[1], ...cote[-1]], 4, 'colle');
    E.dans(`n${i}-`, [x, y, 0], DROIT, () => {
      const c = T[(i + 3) % 6], corps = E.boite('corps', [1.5, 0.7, 1.2], [0, -1.5, 0], c), F = [1, -1].map(s => E.decoupe(`face${s}`, [[-0.75, -1.86], [0.75, -1.86], [0.75, -0.72], [0.14, 0.16], [-0.14, 0.16], [-0.75, -0.72]], [0, 0, s * 0.68], DROIT, c, 'carton', { trous: [rect(1.1, 0.45, 0, -0.9)], decor: [{ contour: rect(1.5, 0.14, 0, -1.3), couleur: C.blanc, face: s }] })), t = E.boite('toit', [1.75, 0.1, 1.22], [0, -0.56, 0], C.creme);
      E.tous(F, corps, 0.7); E.tous(t, F, 0.4); for (const f of F) E.joindre(f, `barre${i}`, 0.75, 'languette');
    });
  }
  // Rampe d'embarquement : la roue qui retombe dessus prend la pente et part vers +x.
  const pente = E.boite('rampe', [6.2, 0.16, 2.9], [0.2, 0.74, 0], C.kraft, 'ondule', autour([0, 0, 1], -0.15)), cales = [[-2.6, 0.8], [0.2, 0.42]].map(([x, h], i) => E.boite(`cale${i}`, [0.4, h, 2.7], [x, 0.25 + h / 2, 0], C.kraftClair)); E.tous(cales, pente, 0.9); E.tous(cales, sol, 0.9); E.joindre(pente, sol, 0.9);
  const g = E.boite('guichet', [1.5, 1.6, 1.1], [3.6, 1.05, 2.3], C.corail), gt = E.boite('toitGuichet', [1.9, 0.14, 1.5], [3.6, 1.92, 2.3], C.blanc); E.joindre(g, sol, 0.5, 'languette'); E.joindre(g, gt, 0.5);
}

/* Le panneau géant : ses deux pieds plient au genou et l'image se couche à plat ; les lés se décollent un à un. */
function panneau(E) {
  const L = 10.4, H = 5.2, Y = 4.2, sol = E.dalle([9, 0.3, 3], [0, 0], C.gris, 'ondule');
  const cadre = E.feuille('cadre', L + 0.5, H + 0.5, [0, Y + H / 2, 0], DROIT, C.kraft, 'ondule', { porteur: true });
  const P = [-3, 3].map((x, i) => { const b = E.boite(`poteauBas${i}`, [0.5, 2.7, 0.5], [x, 1.65, -0.38], C.bleuFonce, 'carton', DROIT, { porteur: true }), h = E.boite(`poteauHaut${i}`, [0.44, 5.6, 0.44], [x, 5.8, -0.34], C.bleuFonce, 'carton', DROIT, { porteur: true }); E.joindre(b, sol, 2.4, 'pli'); E.joindre(b, h, 1.9, 'pli', [x, 3, -0.38]); E.joindre(h, cadre, 1.6); const c = E.tendre(`contrefiche${i}`, [x, 0.3, -1.4], [x, 4.6, -0.5], [0.24, 0.2], C.kraftClair); E.joindre(c, sol, 0.7, 'languette'); E.joindre(c, h, 0.7, 'languette'); return b; });
  const t = E.tendre('traverse', [-3, 2, -0.38], [3, 2, -0.38], [0.3, 0.14], C.bleuFonce); E.tous(t, P, 0.8);
  // L'image : une mer, un soleil, un voilier. Trois lés qui se raccordent.
  const l = L / 3, vague = (y, a, c) => x0 => ({ contour: [[-l / 2, -H / 2], [l / 2, -H / 2], ...Array.from({ length: 13 }, (_, i) => { const x = l / 2 - l * i / 12; return [x, y + a * Math.abs(Math.sin((x + x0) * 1.35 + y))]; })], couleur: c, face: 1 });
  const coupe = (c, x0) => { let P = c.map(([x, y]) => [x - x0, y]); for (const s of [1, -1]) { const Q = []; P.forEach((p, i) => { const q = P[(i + 1) % P.length], a = s * p[0] <= l / 2, b = s * q[0] <= l / 2; if (a) Q.push(p); if (a !== b) { const k = (s * l / 2 - p[0]) / (q[0] - p[0]); Q.push([s * l / 2, p[1] + k * (q[1] - p[1])]); } }); P = Q; } return P; };
  const dessin = [[rond(1.5, 28, 2.6, 0.75), C.jaune], [rond(1.05, 24, 2.6, 0.75), C.orange], [[[-2.5, -0.55], [-2.5, 2.2], [-0.5, -0.55]], C.blanc], [[[-2.75, -0.55], [-2.75, 1.7], [-4.1, -0.55]], C.corail], [[[-4.3, -0.8], [-0.3, -0.8], [-1.1, -1.7], [-3.7, -1.7]], C.rouge]];
  const S = [-1, 0, 1].map((k, i) => { const x0 = k * l, v = [[-1.05, 0.28, C.mer], [-1.6, 0.28, C.bleu], [-2.1, 0.25, C.bleuFonce]].map(a => vague(...a)(x0)); return E.feuille(`le${i}`, l - 0.03, H, [x0, Y + H / 2, 0.14 + 0.01 * i], DROIT, C.ciel, 'papier', { decor: [...dessin.map(([c, couleur]) => ({ contour: coupe(c, x0), couleur, face: 1 })).filter(d => d.contour.length > 2), ...v] }); });
  E.tous(S, cadre, 0.5, 'languette');
  const pas = E.boite('passerelle', [L, 0.14, 1], [0, Y - 0.35, 0.6], C.kraftClair); E.joindre(pas, cadre, 0.9);
  const garde = E.feuille('garde', L, 0.5, [0, Y - 0.05, 1.1], DROIT, C.kraft, 'carton', { trous: Array.from({ length: 10 }, (_, i) => rect(0.8, 0.28, -4.68 + i * 1.04, 0)) }); E.joindre(garde, pas, 0.5);
  for (const [i, x] of [-3.4, 0, 3.4].entries()) { const b = E.tendre(`bras${i}`, [x, Y + H + 0.1, 0.1], [x, Y + H + 0.75, 1.3], [0.14, 0.14], C.bitume), a = E.boite(`lampe${i}`, [1, 0.3, 0.5], [x, Y + H + 0.7, 1.4], C.jaune); E.joindre(b, cadre, 0.3, 'languette'); E.joindre(a, b, 0.3); }
}

export const VARIANTES = { gare, 'chateau-eau': chateauEau, phare, roue, panneau };
/** Place prise au sol, [largeur, profondeur]. */
export const EMPRISES = { gare: [17, 11.4], 'chateau-eau': [7, 7], phare: [7.8, 7.8], roue: [15, 6.4], panneau: [11, 3] };
export function construire({ graine = 1, variante } = {}) { const v = choisir(VARIANTES, graine, variante), E = etabli(v, graine); VARIANTES[v](E); return E.plan(); }
