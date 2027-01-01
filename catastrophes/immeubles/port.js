/* Le port en carton : hangar, grue portique, pile de conteneurs, réservoirs de carburant.
   Une pièce marquée `explosif: énergie` (1 à 100) saute quand le feu l'atteint ou quand on la crève. */
import { COULEURS as C } from '../socle/commun.js';
import { etabli, choisir, rect, rond, arc, rayures, DROIT, COTE, COUCHE, AXE_Z, autour, mul } from './outils-port.js';

const PI = Math.PI;

/* Un conteneur creux, tôle plissée, deux portes ; posé sur y = 0, long selon x. Rend ses pièces porteuses. */
function conteneur(E, c, { ouvert = false, L = 3.9, H = 1.6, l = 1.6 } = {}) {
  const k = 0.12, f = 3, sombre = C.bitume;
  const bas = E.feuille('bas', L, l, [0, k / 2, 0], COUCHE, C.kraft), haut = E.feuille('haut', L, l, [0, H - k / 2, 0], COUCHE, c);
  const g = [1, -1].map(s => E.feuille(`flanc${s}`, L, H - 2 * k, [0, H / 2, s * (l - k) / 2], DROIT, c, 'carton', { decor: rayures(L, H - 2 * k, 0.32, sombre, 0.16, [s]).map(d => ({ ...d, contour: d.contour.map(([x, y], i) => [x - (i === 1 || i === 2 ? 0.07 : 0), y]) })) }));
  const fond = E.feuille('fond', l - 2 * k, H - 2 * k, [-(L - k) / 2, H / 2, 0], COTE, c), w = (l - 2 * k) / 2;
  const P = [1, -1].map(s => { const a = ouvert ? s * 1.9 : 0, z = s * w, x = (L - k) / 2, q = mul(autour([0, 1, 0], -a), COTE), d = [Math.sin(a) * s * w / 2, 0, -s * Math.cos(a) * w / 2]; return E.feuille(`porte${s}`, w - 0.02, H - 2 * k, [x + Math.abs(d[0]), H / 2, z + d[2]], q, c, 'carton', { decor: [-0.18, 0.18].map(u => ({ contour: rect(0.05, H - 0.4, u, 0), couleur: C.blanc, face: 1 })) }); });
  E.tous(g, [bas, haut], f); E.tous(fond, [bas, haut, ...g], f); P.forEach((p, i) => { E.joindre(p, g[i], 0.6, 'pli'); if (!ouvert) E.tous(p, [bas, haut], 0.3, 'languette'); });
  return { bas, haut };
}

/* La pile : rien que des languettes entre les boîtes, chaque conteneur dégringole entier puis crève en bas. */
function conteneurs(E) {
  const sol = E.dalle([10, 0.2, 5.4], [0, 0], C.gris, 'ondule');
  const T = [C.rouge, C.bleu, C.orange, C.turquoise, C.vert, C.jaune, C.violet, C.corail], d = E.h.entier(0, 7), pose = [];
  // [x, étage, z, cap, ouvert] : des porte-à-faux exprès, que seules les languettes retiennent.
  const plan = [[-2.25, 0, -1.25], [2.25, 0, -1.25], [-2.3, 0, 0.75], [2.2, 0, 0.75, 0, true], [-1.95, 1, -1.15], [2.5, 1, -1.2], [-0.3, 1, 1.35], [-2.5, 2, -0.65], [2.3, 2, -0.12, 1.53], [-0.6, 2, 1.95, 0.05], [-2, 3, -0.05, 0.25]];
  for (const [i, [x, n, z, cap = 0, ouvert]] of plan.entries()) {
    const yaw = cap + (n ? E.h.entre(-0.05, 0.05) : E.h.entre(-0.02, 0.02)), y = 0.2 + n * 1.61;
    const k = E.dans(`c${i}-`, [x, y, z], autour([0, 1, 0], yaw), () => conteneur(E, T[(i * 3 + d) % 8], { ouvert })); pose.push({ ...k, x, n, z });
    const dessous = n ? pose.filter(o => o.n === n - 1).map(o => o.haut) : [sol]; E.proches(k.bas, dessous, n ? 0.6 : 1, 'languette', 0.05);
  }
  // Devant la boîte ouverte, ce qu'elle contenait.
  for (const [i, [x, y, z, t]] of [[4.05, 0.32, 0.85, 0.55], [1.6, 0.66, 0.8, 0.66]].entries()) { const b = E.boite(`colis${i}`, [t, i ? t : 0.24, t], [x + (i ? 0 : 0.5), y, z], C.kraftClair, 'carton'); E.joindre(b, i ? 'c3-bas' : sol, 0.2, 'languette'); }
}

/* La grue portique : les pieds du côté de la flèche sont faibles, elle pique du nez et s'abat de tout son long. */
function grue(E) {
  const teinte = E.h.parmi([C.orange, C.rouge, C.bleu]), fl = C.jaune, X = [-4.6, 0.4], Z = 2.3, Y = 9.4, x0 = -7.6, x1 = 8.6, A = [X[1] - 0.8, 14.6];
  const sol = E.dalle([7.4, 0.22, 6.2], [-2.1, 0], C.gris, 'ondule');
  const J = {}; const patin = [1, -1].map(s => { const r = E.boite(`longeron${s}`, [6.2, 0.45, 0.5], [-2.1, 0.95, s * Z], C.bitume, 'carton', DROIT, { porteur: true }); for (const x of [-4.9, -4.1, -0.1, 0.7]) { const t = E.tube(`galet${s}${x}`, 0.62, 0.4, [x, 0.52, s * Z], C.kraft, 'ondule', AXE_Z); E.joindre(t, r, 0.9); E.joindre(t, sol, x > -2 ? 1.1 : 0.8, x > -2 ? 'pli' : 'languette'); E.ancrer(t); } return r; });
  for (const [i, x] of X.entries()) for (const [j, s] of [1, -1].entries()) { const p = E.boite(`pied${i}${j}`, [0.5, Y - 1.17, 0.5], [x, (Y + 1.17) / 2, s * Z], teinte, 'carton', DROIT, { porteur: true }); J[`${i}${j}`] = p; E.joindre(p, patin[j], i ? 1.6 : 2.2, 'pli'); }
  for (const j of [0, 1]) { const s = j ? -1 : 1, h = E.boite(`poutre${j}`, [5.5, 0.5, 0.42], [-2.1, 5.2, s * Z], teinte); E.tous(h, [J[`0${j}`], J[`1${j}`]], 1); const d = E.tendre(`echarpe${j}`, [X[0] + 0.1, 5.4, s * (Z + 0.3)], [X[1] - 0.1, Y - 0.2, s * (Z + 0.3)], [0.34, 0.12], teinte); E.tous(d, [J[`0${j}`], J[`1${j}`]], 0.8); }
  const T = X.map((x, i) => { const t = E.boite(`portique${i}`, [0.55, 0.5, 2 * Z + 0.7], [x, Y + 0.25, 0], teinte, 'carton', DROIT, { porteur: true }); E.tous(t, [J[`${i}0`], J[`${i}1`]], 1.3); return t; });
  // La flèche : deux treillis découpés d'une feuille, en trois tronçons, et le tablier entre eux.
  const H = 1.15, yf = Y + 0.5, coupes = [x0, -2, 3.4, x1], V = { 1: [], [-1]: [] }, D = [];
  for (let i = 0; i < 3; i++) {
    const a = coupes[i], b = coupes[i + 1], n = Math.round((b - a) / 1.1), p = (b - a) / n, tr = Array.from({ length: n }, (_, k) => { const u = a + k * p + 0.1, v = a + (k + 1) * p - 0.1; return k % 2 ? [[u + 0.05, 0.16], [v, 0.16], [v, H - 0.28]] : [[u, 0.28], [v - 0.05, H - 0.16], [u, H - 0.16]]; });
    const bout = i === 2 ? [[a, 0], [b - 0.9, 0], [b, H * 0.55], [b, H], [a, H]] : [[a, 0], [b, 0], [b, H], [a, H]];
    for (const s of [1, -1]) V[s].push(E.decoupe(`treillis${s}-${i}`, bout, [0, yf, s * 0.75], DROIT, fl, 'carton', { porteur: true, trous: tr.slice(0, i === 2 ? n - 1 : n) }));
    const d = E.feuille(`tablier${i}`, b - a - (i === 2 ? 1 : 0), 1.38, [(a + b - (i === 2 ? 1 : 0)) / 2, yf + 0.06, 0], COUCHE, C.kraft, 'carton', { porteur: true }); D.push(d); E.tous(d, [V[1][i], V[-1][i]], 1);
  }
  for (const L of [V[1], V[-1], D]) E.chaine(L, 1.3, 'pli'); E.proches(T, [...V[1], ...V[-1]], 1.5);
  // Mât et haubans de ficelle.
  const M = [[-0.75, 1], [0.75, 1], [-0.75, -1], [0.75, -1]].map(([dx, s], i) => E.tendre(`mat${i}`, [A[0] + dx * 1.3, yf + H, s * 0.75], [A[0] + dx * 0.12, A[1], s * 0.2], [0.3, 0.2], teinte, 'carton', { porteur: true })), tete = E.boite('tete', [0.7, 0.5, 0.8], [A[0], A[1] + 0.1, 0], C.bitume); E.tous(M, tete, 1.2); M.forEach((m, i) => E.proches(m, V[i < 2 ? 1 : -1], 1.3, 'colle', 0.12));
  for (const [i, [x, t]] of [[7.9, 2], [3.6, 2], [-6.9, 0]].entries()) for (const s of [1, -1]) { const f = E.tendre(`hauban${i}${s}`, [A[0], A[1] + 0.1, s * 0.34], [x, yf + H - 0.05, s * 0.75], 0.1, C.creme, 'papier'); E.joindre(f, tete, 0.7, 'languette'); E.joindre(f, V[s][t], 0.7, 'languette'); }
  const sm = E.boite('machines', [2.5, 1.5, 1.9], [-6, yf + H + 0.75, 0], C.blanc), st = E.boite('toitMachines', [2.8, 0.14, 2.2], [-6, yf + H + 1.57, 0], teinte, 'ondule'); E.tous(sm, [V[1][0], V[-1][0]], 0.9); E.joindre(sm, st, 0.6);
  // Chariot, cabine et conteneur suspendu.
  const xc = 5.4, ch = E.boite('chariot', [1.8, 0.35, 1.2], [xc, yf - 0.17, 0], C.bitume); E.joindre(ch, D[2], 0.9, 'languette');
  const cab = E.boite('cabine', [1, 1.1, 1.1], [xc - 1.5, yf - 0.55, 0], C.ciel, 'carton'); E.joindre(cab, D[2], 0.7, 'languette');
  const pal = E.boite('palonnier', [3, 0.2, 1.1], [xc, 5.7, 0], fl); for (const [i, [dx, dz]] of [[-1, 1], [1, 1], [-1, -1], [1, -1]].entries()) { const f = E.tendre(`cable${i}`, [xc + dx * 0.7, yf - 0.2, dz * 0.45], [xc + dx * 1.2, 5.7, dz * 0.4], 0.09, C.creme, 'papier'); E.joindre(f, ch, 0.5, 'languette'); E.joindre(f, pal, 0.5, 'languette'); }
  const k = E.dans('k-', [xc, 3.99, 0], DROIT, () => conteneur(E, C.turquoise)); E.joindre(k.haut, pal, 1, 'languette');
}

/* Le hangar : les tôles ondulées s'envolent une à une, les murs s'ouvrent vers l'extérieur comme un château de cartes. */
function hangar(E) {
  const teinte = E.h.parmi([C.bleu, C.corail, C.vertFonce]), l = 5.6, Z = 4.4, M = 4.2, F = 6.9, sol = E.dalle([12.4, 0.24, 10], [0, 0], C.gris, 'ondule');
  const pignon = [[-l, 0], [l, 0], [l, M], [0, F], [-l, M]], g = 0.24, pente = Math.atan2(F - M, l), ancre = ancreMarine(0, 4.75), P = [];
  P.push(E.decoupe('facade', pignon, [0, g, Z], DROIT, teinte, 'carton', { porteur: true, trous: [rect(5.2, 3.5, 0, 1.82), rect(1.1, 1, -4.1, 2.6), rect(1.1, 1, 4.1, 2.6)], decor: [...ancre.map(contour => ({ contour, couleur: C.blanc, face: 1 })), { contour: rect(11.1, 0.22, 0, 3.86), couleur: C.kraft, face: 1 }] }));
  for (const [i, z] of [1.5, -1.5].entries()) P.push(E.decoupe(`ferme${i}`, pignon, [0, g, z], DROIT, C.kraft, 'carton', { porteur: true, trous: [[[-l + 0.5, 0.12], [l - 0.5, 0.12], [l - 0.5, M - 0.5], [-l + 0.5, M - 0.5]], [[-4.6, M - 0.1], [-0.3, M - 0.1], [-0.3, F - 0.8]], [[0.3, M - 0.1], [4.6, M - 0.1], [0.3, F - 0.8]]] }));
  P.push(E.decoupe('arriere', pignon, [0, g, -Z], DROIT, teinte, 'carton', { porteur: true })); E.tous(P, sol, 1.2, 'pli');
  const vit = E.feuille('vitresF', 10.4, 1.3, [0, g + 2.6, Z - 0.11], DROIT, C.bleu, 'papier', { trous: [rect(5.4, 1.28, 0, 0)] }); E.joindre(vit, P[0], 0.4);
  const S = [1, -1].map(s => { const m = E.feuille(`flanc${s}`, 2 * Z + 0.1, M, [s * (l + 0.06), g + M / 2, 0], COTE, teinte, 'carton', { porteur: true, trous: [-3, 0, 3].map(x => rect(1.6, 0.9, x, 0.9)) }); E.joindre(m, sol, 1, 'pli'); E.tous(m, P, 0.55); const b = E.feuille(`vitres${s}`, 2 * Z - 0.3, 1.2, [s * (l - 0.05), g + M / 2 + 0.9, 0], COTE, C.bleu, 'papier'); E.joindre(b, m, 0.4); return m; });
  // Portes coulissantes, l'une laissée entrouverte.
  for (const [i, x] of [-2.4, 1.35].entries()) { const p = E.feuille(`porte${i}`, 2.7, 3.55, [x, g + 1.82, Z + 0.17], DROIT, C.jaune, 'ondule', { decor: rayures(2.7, 3.55, 0.3, C.orange, 0.12, [1]) }); E.joindre(p, P[0], 0.5, 'languette'); E.joindre(p, sol, 0.3, 'languette'); }
  const rail = E.boite('rail', [7.6, 0.2, 0.3], [-0.2, g + 3.66, Z + 0.2], C.bitume); E.joindre(rail, P[0], 0.7);
  // Toit : trois travées, deux tôles par pente, plissées dans le sens de l'eau.
  const long = Math.hypot(l + 0.55, (l + 0.55) * Math.tan(pente)) / 2, O = [];
  for (let t = 0; t < 3; t++) for (const s of [1, -1]) for (const k of [0, 1]) {
    const d = (k + 0.5) * long, n = [s * Math.sin(pente), Math.cos(pente)], dec = 0.17 + (k ? 0 : 0.05), q = mul(autour([0, 0, 1], -s * (pente + E.h.entre(-0.006, 0.006))), COUCHE), larg = 3.12;
    const o = E.feuille(`tole${t}${s}${k}`, long + 0.12, larg, [s * d * Math.cos(pente) + n[0] * dec, g + F - d * Math.sin(pente) + n[1] * dec, 2.95 * (1 - t) * 1.02], q, (t + k) % 2 ? C.rouge : C.corail, 'ondule', { decor: Array.from({ length: 9 }, (_, i) => ({ contour: rect(long, 0.13, 0, -larg / 2 + 0.2 + i * 0.34), couleur: (t + k) % 2 ? C.corail : C.rouge, face: 1 })) });
    E.proches(o, [P[t], P[t + 1]], 0.35, 'languette', 0.2); if (k) E.joindre(o, O.at(-1), 0.3, 'languette'); O.push(o);
  }
  const f = E.boite('faitiere', [0.9, 0.14, 9.3], [0, g + F + 0.36, 0], C.kraft); E.tous(f, O.filter((_, i) => i % 2 === 0), 0.2, 'languette');
  for (const [i, z] of [-2.2, 2.2].entries()) { const c = E.tube(`event${i}`, 0.7, 0.9, [0, g + F + 0.85, z], C.blanc, 'carton'), t = E.tube(`capot${i}`, 1.1, 0.12, [0, g + F + 1.36, z], C.kraft); E.joindre(c, f, 0.4, 'languette'); E.joindre(c, t, 0.4); }
  for (const [i, [x, y, z, t, c]] of [[-3.6, 0, -2.8, 1.5, C.kraftClair], [-2, 0, -3, 1.3, C.kraft], [-3.4, 1.5, -2.8, 1.1, C.jaune], [3.5, 0, -2.6, 1.6, C.kraftClair], [3.4, 0, 0.1, 1.2, C.turquoise]].entries()) { const b = E.boite(`caisse${i}`, [t, t, t], [x, g + y + t / 2, z], c, 'carton', autour([0, 1, 0], E.h.entre(-0.2, 0.2))); E.joindre(b, i === 2 ? 'caisse0' : sol, 0.3, 'languette'); }
}
/** Ancre de marine, en trois découpes. */
function ancreMarine(x, y) { const t = L => L.map(([a, b]) => [x + a, y + b]); return [t([[-0.11, -0.65], [0.11, -0.65], [0.11, 0.55], [-0.11, 0.55]]), t(rect(0.9, 0.17, 0, 0.35)), t(rond(0.24, 12, 0, 0.72)), t([...arc(0.85, PI * 1.05, PI * 1.95, 10), ...arc(0.62, PI * 1.9, PI * 1.1, 10)])]; }

/* Les réservoirs : douelles de carton autour d'un cœur de papier orange. Percée, la cuve s'ouvre ; au feu, elle saute. La sphère roule. */
function reservoirs(E) {
  const sol = E.dalle([13.6, 0.24, 8], [0, 0], C.gris, 'ondule');
  // Flamme découpée, le seul avertissement.
  const flamme = k => [[[0, 0.75], [0.16, 0.35], [0.3, 0.42], [0.42, -0.05], [0.3, -0.45], [0, -0.58], [-0.3, -0.45], [-0.42, -0.05], [-0.24, 0.2], [-0.12, 0.1]], C.orange, [[0, 0.15], [0.17, -0.15], [0.12, -0.42], [-0.12, -0.42], [-0.18, -0.15]], C.jaune].map(v => Array.isArray(v) ? v.map(([x, y]) => [x * k, y * k]) : v);
  const cuve = (id, x, z, R, H, n, bande, energie) => E.dans(id, [x, 0.24, z], DROIT, () => {
    const [f1, c1, f2, c2] = flamme(R * 0.62), P = E.couronne('pan', n, R, R, 0, H, C.blanc, 'carton', { force: 0.9, pan: (i, w) => ({ porteur: true, decor: [{ contour: rect(2 * w, 0.42, 0, H / 2 - 0.5), couleur: bande, face: 1 }, { contour: rect(2 * w, 0.2, 0, -H / 2 + 0.25), couleur: bande, face: 1 }, ...(i === 0 ? [{ contour: f1, couleur: c1, face: 1 }, { contour: f2, couleur: c2, face: 1 }] : [])] }) });
    E.tous(P, sol, 0.9, 'pli');
    const coeur = E.tube('carburant', 2 * R - 0.3, H - 0.5, [0, H / 2 - 0.25, 0], C.braise, 'papier', DROIT, { explosif: energie }); E.joindre(coeur, sol, 1.5); E.tous(coeur, P.filter((_, i) => i % 2 === 0), 0.3, 'languette');
    const t = E.couronne('toit', n, R + 0.16, 0.25, H + 0.04, H + 0.75, bande); t.forEach((a, i) => E.joindre(a, P[i], 0.35, 'languette')); const v = E.tube('event', 0.55, 0.6, [0, H + 0.85, 0], C.bitume); E.tous(v, t, 0.25);
    return P;
  });
  const g = cuve('g-', -3.9, -0.9, 2.5, 4.4, 12, C.rouge, 55), p = cuve('p-', 1, -1.6, 1.75, 3.3, 10, C.bleu, 35);
  // Échelle le long de la grande cuve.
  const ec = E.feuille('echelle', 0.66, 4.5, [-3.9 + 2.5 * Math.sin(PI / 3) + 0.14, 2.5, -0.9 + 2.5 * Math.cos(PI / 3) + 0.09], autour([0, 1, 0], PI / 3), C.jaune, 'carton', { trous: Array.from({ length: 9 }, (_, i) => rect(0.42, 0.34, 0, -1.9 + i * 0.475)) }); E.joindre(ec, g[2], 0.4, 'languette'); E.joindre(ec, sol, 0.4, 'languette');
  // La sphère sur ses quatre pieds.
  E.dans('s-', [4.6, 3.3, 0.7], DROIT, () => {
    const R = 1.95, n = 8, L = [-80, -42, 0, 42, 80].map(d => d * PI / 180), K = []; for (let i = 0; i < 4; i++) { const c = E.couronne(`zone${i}-`, n, R * Math.cos(L[i]), R * Math.cos(L[i + 1]), R * Math.sin(L[i]), R * Math.sin(L[i + 1]), k => (i === 1 || i === 2) && k % 2 ? C.orange : C.blanc, 'carton', { force: 3, pan: () => ({ porteur: true, roule: [0.3, 0, -0.9] }) }); if (i) c.forEach((a, k) => E.joindre(a, K[i - 1][k], 3)); K.push(c); }
    const c = E.tube('gaz', 2.6, 2.4, [0, 0, 0], C.braise, 'papier', DROIT, { explosif: 45 }); E.tous(c, K[1], 3, 'colle');
    for (let k = 0; k < 4; k++) { const a = PI / 4 + k * PI / 2, o = [Math.sin(a), Math.cos(a)], r = E.tendre(`pied${k}`, [o[0] * 2.15, -3.06, o[1] * 2.15], [o[0] * 1.98, 0.1, o[1] * 1.98], [0.34, 0.24], C.bleuFonce, 'carton', { porteur: true }); E.joindre(r, sol, 1, 'pli'); E.joindre(r, K[1][1 + 2 * k], 0.9, 'languette'); }
    const t = E.tube('event', 0.7, 0.45, [0, R + 0.1, 0], C.bitume); E.tous(t, K[3], 0.3);
  });
  // Tuyaux au sol et muret.
  const T = [['a', [-3.9, 0.75, 2.5], [4.6, 0.75, 2.5]], ['b', [-3.9, 0.75, 1.5], [-3.9, 0.75, 2.6]], ['c', [1, 0.75, 0.1], [1, 0.75, 2.6]], ['d', [4.6, 0.6, 2.6], [4.6, 1.5, 1]]].map(([n, a, b], i) => E.tendre(`tuyau${n}`, a, b, 0.34, i ? C.jaune : C.turquoise)); E.tous(T[0], T.slice(1), 0.4, 'languette');
  E.joindre(T[1], g[0], 0.3, 'languette'); E.joindre(T[2], p[0], 0.3, 'languette'); E.proches(T[3], ['s-zone0-0', 's-zone1-0'], 0.3, 'languette', 0.35);
  for (const [i, x] of [-2, 2.8].entries()) { const c = E.boite(`cale${i}`, [0.5, 0.36, 0.6], [x, 0.42, 2.5], C.kraft); E.joindre(c, sol, 0.6); E.joindre(c, T[0], 0.4, 'languette'); }
  const m = E.feuille('muret', 13.4, 0.55, [0, 0.52, 3.85], DROIT, C.kraftClair, 'ondule', { decor: Array.from({ length: 14 }, (_, i) => ({ contour: [[-6.6 + i * 0.95, -0.27], [-6.15 + i * 0.95, -0.27], [-5.85 + i * 0.95, 0.27], [-6.3 + i * 0.95, 0.27]], couleur: i % 2 ? C.bitume : C.jaune, face: 1 })) }); E.joindre(m, sol, 0.8, 'pli');
}

export const VARIANTES = { hangar, grue, conteneurs, reservoirs };
/** Place prise au sol, [largeur, profondeur]. */
export const EMPRISES = { hangar: [12.4, 10], grue: [17, 6.2], conteneurs: [10, 5.4], reservoirs: [13.6, 8] };
export function construire({ graine = 1, variante } = {}) { const v = choisir(VARIANTES, graine, variante), E = etabli(v, graine); VARIANTES[v](E); return E.plan(); }
