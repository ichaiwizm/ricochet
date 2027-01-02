// Le marché, le portique d'arrivée et les piquets du bord de route : des formes simples, peintes sommet par sommet.
import { surRoute, routeP, MARCHE, DEPART, ETALS } from "../pasteques/trajet.js";
export function decorer(hauteur) {
  const sommets = [], faces = [];
  const face = (pts, c) => { const [a, b, d] = pts, u = b.map((x, i) => x - a[i]), v = d.map((x, i) => x - a[i]), n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]], l = Math.hypot(...n) || 1, k = sommets.length / 10; for (const p of pts) sommets.push(...p, ...n.map(x => x / l), ...c, 1); for (let i = 2; i < pts.length; i++) faces.push(k, k + i - 1, k + i); };
  // Un repère posé sur la route : x en avant, y en haut, z vers la droite.
  const repere = (x, u, tour = 0) => { const [X, Z] = surRoute(x, u), a = Math.atan(routeP(x)) + tour, c = Math.cos(a), s = Math.sin(a), y = hauteur(X, Z); return p => [X + c * p[0] - s * p[2], y + p[1], Z + s * p[0] + c * p[2]]; };
  const boite = (R, a, b, c) => { const q = k => R([k & 1 ? b[0] : a[0], k & 2 ? b[1] : a[1], k & 4 ? b[2] : a[2]]); for (const f of [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]]) face(f.map(q), c); };
  const BOIS = [.34, .2, .1], CLAIR = [.56, .38, .2], CREME = [.9, .82, .62], ROUGE = [.72, .07, .05], VERT = [.08, .34, .09];
  const etal = (x, u, tour, teinte) => { const R = repere(x, u, tour);
    for (const a of [-1.5, 1.5]) for (const b of [-.9, .9]) boite(R, [a - .05, -.3, b - .05], [a + .05, b < 0 ? 2.25 : 2.75, b + .05], BOIS);
    boite(R, [-1.55, .82, -.75], [1.55, .9, .5], CLAIR); boite(R, [-1.5, .35, -.7], [1.5, .8, -.65], BOIS); for (const a of [-1.5, -.5, .5, 1.45]) boite(R, [a, .9, -.75], [a + .05, 1.04, .5], BOIS); boite(R, [-1.55, .9, -.79], [1.55, 1.05, -.74], CLAIR);
    const n = 9; for (let i = 0; i < n; i++) { const a = -1.75 + i * 3.5 / n, b = a + 3.5 / n, c = i % 2 ? CREME : teinte; for (let k = 0; k < 4; k++) { const z = -1.2 + k * .6, y = z => 2.82 - .2 * ((1.2 - z) / 1.2) ** 1.5 * .9 - .02; for (const e of [0, -.025]) { const q = [[a, y(z) + e, z], [a, y(z + .6) + e, z + .6], [b, y(z + .6) + e, z + .6], [b, y(z) + e, z]]; face((e ? q.reverse() : q).map(R), c); } }
      const y = 2.82 - .2 * 2 ** 1.5 * .9 - .02, m = (a + b) / 2, l = [[a, y, -1.2], [b, y, -1.2], [b, y - .2, -1.21], [m, y - .3, -1.215], [a, y - .2, -1.21]]; face(l.map(R), c); face(l.slice().reverse().map(p => R([p[0], p[1], p[2] + .01])), c); }
  };
  const teintes = [ROUGE, VERT, [.82, .42, .04], ROUGE, VERT]; ETALS.forEach((e, i) => etal(...e, teintes[i]));
  // Le portique : deux mâts et une banderole rayée comme une pastèque.
  const arche = (x, a, b) => { const R = repere(x, 0); for (const s of [-1, 1]) { boite(R, [-.09, -.4, s * 4.3 - .09], [.09, 4.9, s * 4.3 + .09], BOIS); boite(R, [-.25, -.1, s * 4.3 - .25], [.25, .25, s * 4.3 + .25], [.4, .37, .32]); } const n = 17; for (let i = 0; i < n; i++) { const u = -4.3 + i * 8.6 / n, v = u + 8.6 / n, y = t => 4.75 - .35 * (1 - (t / 4.3) ** 2), c = i % 2 ? a : b; for (const s of [-1, 1]) { const q = [[s * .01, y(u), u], [s * .01, y(v), v], [s * .01, y(v) - .75, v], [s * .01, y((u + v) / 2) - .92, (u + v) / 2], [s * .01, y(u) - .75, u]]; face((s > 0 ? q : q.reverse()).map(R), c); } } };
  arche(MARCHE - 9, ROUGE, CREME); arche(DEPART + 7, VERT, [.45, .68, .2]);
  // Des piquets clairs au bord de la route : ils donnent la vitesse et montrent le prochain virage.
  for (let x = DEPART + 12; x < MARCHE - 12; x += 9) for (const s of [-1, 1]) { const R = repere(x, s * 4.1, 0), p = Math.sin(x * 7.3 + s) * .06; boite(p2 => R([p2[0] + p2[1] * p, p2[1], p2[2] + p2[1] * p * .6]), [-.055, -.3, -.055], [.055, .82, .055], BOIS); boite(p2 => R([p2[0] + p2[1] * p, p2[1], p2[2] + p2[1] * p * .6]), [-.06, .62, -.06], [.06, .78, .06], s > 0 ? ROUGE : CREME); }
  return { sommets: new Float32Array(sommets), faces: new Uint32Array(faces) };
}
