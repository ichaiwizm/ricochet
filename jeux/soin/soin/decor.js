// La salle de bain en pâte. `loin` : tout le fond, photographié une fois puis flouté sur une seule plaque. `pres` : le comptoir net.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate } from './matiere.js';
import { boudin, tourne, galet, mets, FUCHSIA, CREME, ROSE, CANARD, ORANGE } from './formes.js';

const { sin, cos, PI, abs, sqrt, max, min, pow, sign, tan } = Math, V = (x, y, z) => new T.Vector3(x, y, z);
const DESSUS = -1.8, MUR = -3.2, E1 = .8, E2 = -.66;          // comptoir, mur, dessus des deux étagères

// Bout de la mèche de chaque bougie. `flou` : au fond, sa flamme est déjà dans la photo du fond.
export const BOUGIES = [
  { p: V(-3.36, DESSUS + .71, 1.0), taille: 1, flou: false }, { p: V(3.17, DESSUS + .47, 1.5), taille: 1.15, flou: false },
  { p: V(-4.22, E2 + .47, -2.42), taille: 1.2, flou: true }, { p: V(2.78, E2 + .4, -2.38), taille: 1.1, flou: true }, { p: V(4.3, E2 + .6, -2.55), taille: 1.2, flou: true },
];

// --- Modelage
const hasard = g => () => { g = (g * 16807) % 2147483647; return g / 2147483647; };
const onde = (x, y, z) => sin(x * 3.1 + sin(y * 2.3 + z) * 1.7) * sin(y * 3.7 + sin(z * 2.9 + x * 1.3)) + .5 * sin(x * 7.3 + z * 5.1 + 1.7) * sin(y * 8.1 + x * 2.2);
const bosse = (g, k = .012) => { const p = g.attributes.position, n = g.attributes.normal; for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i), z = p.getZ(i), h = k * onde(x, y, z); p.setXYZ(i, x + n.getX(i) * h, y + n.getY(i) * h, z + n.getZ(i) * h); } return g; };
const pose = (g, x, y, z, rx = 0, ry = 0, rz = 0, s = 1) => g.applyMatrix4(new T.Matrix4().compose(V(x, y, z), new T.Quaternion().setFromEuler(new T.Euler(rx, ry, rz)), V(s, s, s)));
// Nappe fermée en u, tournée vers l'extérieur quel que soit le sens de sa construction.
function nappe(f, nu, nv) {
  const p = [], ix = [], w = nu + 1; for (let j = 0; j <= nv; j++) for (let i = 0; i <= nu; i++) p.push(...f(i / nu * 2 * PI, j / nv));
  for (let j = 0; j < nv; j++) for (let i = 0; i < nu; i++) { const a = j * w + i; ix.push(a, a + 1, a + w + 1, a, a + w + 1, a + w); }
  let vol = 0; const A = V(), B = V(), C = V(); for (let i = 0; i < ix.length; i += 3) vol += A.fromArray(p, ix[i] * 3).dot(B.fromArray(p, ix[i + 1] * 3).cross(C.fromArray(p, ix[i + 2] * 3)));
  if (vol < 0) ix.reverse();
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(p, 3)); g.setIndex(ix); g.computeVertexNormals();
  const n = g.attributes.normal; for (let j = 0; j <= nv; j++) { const a = j * w, b = a + nu; A.set(n.getX(a) + n.getX(b), n.getY(a) + n.getY(b), n.getZ(a) + n.getZ(b)).normalize(); n.setXYZ(a, A.x, A.y, A.z); n.setXYZ(b, A.x, A.y, A.z); }
  return g;
}
// Pavé aux bords ronds, points serrés dans les arrondis.
function dalle(L, H, P, r, n = [8, 4, 4], k = 5) {
  const axe = (t, m) => { const o = []; for (let i = 0; i < k; i++) o.push(-t / 2 + r * (1 - cos(i / k * PI / 2))); for (let i = 0; i <= m; i++) o.push(-t / 2 + r + (t - 2 * r) * i / m); for (let i = k - 1; i >= 0; i--) o.push(t / 2 - r * (1 - cos(i / k * PI / 2))); return o; };
  const X = axe(L, n[0]), Y = axe(H, n[1]), Z = axe(P, n[2]), g = new T.BoxGeometry(1, 1, 1, X.length - 1, Y.length - 1, Z.length - 1), p = g.attributes.position, N = g.attributes.normal, v = V(), c = V();
  const lire = (A, t) => A[Math.round((t + .5) * (A.length - 1))];
  for (let i = 0; i < p.count; i++) { v.set(lire(X, p.getX(i)), lire(Y, p.getY(i)), lire(Z, p.getZ(i))); c.set(T.MathUtils.clamp(v.x, r - L / 2, L / 2 - r), T.MathUtils.clamp(v.y, r - H / 2, H / 2 - r), T.MathUtils.clamp(v.z, r - P / 2, P / 2 - r)); v.sub(c).normalize(); N.setXYZ(i, v.x, v.y, v.z); p.setXYZ(i, c.x + v.x * r, c.y + v.y * r, c.z + v.z * r); }
  return g;
}
// Tissu épais le long d'un chemin (plan XY), large en Z.
function ruban(pts, e, large, n = 80, m = 32) {
  const c = new T.CatmullRomCurve3(pts.map(p => V(p[0], p[1], 0)), false, 'centripetal'), L = c.getLength(), K = 8, bout = e * .9 / L, s = (a, q) => sign(a) * pow(abs(a), q);
  return nappe((a, t) => { const i = Math.round(t * n), k = min(i, n - i), w = min(1, k / K) * PI / 2, f = max(.02, sin(w)), v = k < K ? bout * (1 - cos(w)) : bout + (k - K) / (n / 2 - K) * (.5 - bout);   // bouts arrondis
    t = i <= n / 2 ? v : 1 - v; const q = c.getPointAt(t), d = c.getTangentAt(t), h = e * s(sin(a), .62) * f * (1 + .1 * sin(t * 17 + cos(a) * 3)), l = (typeof large === 'function' ? large(t) : large) * s(cos(a), .34) * (1 - .8 * e / (typeof large === 'function' ? large(t) : large) * (1 - f)); return [q.x - d.y * h, q.y + d.x * h, l + .008 * sin(t * 21)]; }, m, n);
}
const pliee = (L, e, P) => ruban([[L / 2, e * 3.05], [0, e * 3.12], [-L / 2 + e * 1.4, e * 3.05], [-L / 2 + e * .25, e * 2], [-L / 2 + e * 1.4, e * .97], [0, e], [L / 2 - e * .5, e * .97]], e, P / 2);

// Range les morceaux par matière : une seule géométrie pour chacune.
class Tas {
  constructor() { this.m = new Map(); }
  met(g, mat) { g.deleteAttribute('uv'); if (!this.m.has(mat)) this.m.set(mat, []); this.m.get(mat).push(g); return this; }
  groupe(ombre = true) { const o = new T.Group(); for (const [mat, l] of this.m) { const x = mets(mergeGeometries(l), mat, ombre); x.matrixAutoUpdate = false; o.add(x); l.forEach(g => g.dispose()); } return o; }
}
const lisse = c => pate(c, { roughness: .45, clearcoat: .4, clearcoatRoughness: .4 }), mat = c => pate(c, { roughness: .8, clearcoat: 0 }), linge = c => pate(c, { roughness: .95, clearcoat: 0, sheen: 1, grain: 1.7 });
const cires = { cire: mat('#f6e2c6'), cireRose: mat('#ec9a9d') }; cires.cire.emissive.set('#ff8a3c'); cires.cireRose.emissive.set('#ff4a34');   // la cire s'éclaire de l'intérieur la nuit
const luire = v => { cires.cire.emissiveIntensity = cires.cireRose.emissiveIntensity = v; }; luire(0);

// --- Les pots : ventre rond, col court, bouchon au choix.
function pot(tas, M, x, y, z, o) {
  const { r = .32, h = .5, corps, bouchon, tete = 'plat', col = .72, ventre = 1.08, etiquette, perle, tour = 0 } = o, va = g => pose(bosse(g, .011), x, y, z, 0, tour, 0);
  tas.met(va(tourne([[.001, 0], [r * .74, 0], [r * .93, .035], [r * ventre, h * .34], [r * (ventre + .01), h * .56], [r * .95, h * .82], [r * (col + .06), h * .95], [r * col, h + .02], [.001, h + .02]])), M[corps]);
  const R = r * (col + .16), b = M[bouchon];
  if (tete === 'plat') tas.met(va(tourne([[.001, h], [R * .93, h], [R * 1.02, h + .035], [R * 1.03, h + .12], [R * .93, h + .165], [.001, h + .175]])), b);
  if (tete === 'dome' || tete === 'boule' || tete === 'baie') {
    tas.met(va(tourne([[.001, h], [R * 1.05, h], [R * 1.13, h + .035], [R * 1.06, h + .08], [R * .85, h + .15], [R * .4, h + .2], [.001, h + .21]])), b);
    if (tete === 'boule') tas.met(pose(galet(.085, .08, .085, 2.1, 24), x, y + h + .265, z), M[perle ?? bouchon]);
    if (tete === 'baie') for (let i = 0; i < 17; i++) { const q = 1 - 2 * (i + .5) / 17, a = i * 2.4, k = sqrt(1 - q * q); tas.met(pose(galet(.045, .045, .045, 2, 12), x + .075 * k * cos(a), y + h + .27 + .075 * q, z + .075 * k * sin(a)), M[perle ?? bouchon]); }
  }
  if (tete === 'liege') tas.met(va(tourne([[.001, h - .02], [r * col * .9, h - .02], [r * col * .95, h + .1], [r * col * 1.08, h + .19], [r * col * .95, h + .235], [.001, h + .24]])), b);
  if (tete === 'pompe') { tas.met(va(tourne([[.001, h], [R * .9, h], [R * .92, h + .09], [R * .4, h + .12], [.035, h + .14], [.033, h + .26], [.001, h + .27]])), b); tas.met(pose(boudin([[-.09, 0, 0], [.06, .015, 0], [.17, .0, 0], [.21, -.05, 0]], .043, { n: 24, m: 14 }), x, y + h + .29, z, 0, tour, 0), b); }
  if (etiquette) { const g = dalle(r * 1.15, h * .36, .035, .016, [16, 4, 1], 3), p = g.attributes.position, n = g.attributes.normal, Q = r * (ventre + .005); for (let i = 0; i < p.count; i++) { const a = p.getX(i) / Q, k = Q + p.getZ(i), nx = n.getX(i), nz = n.getZ(i); p.setXYZ(i, k * sin(a), p.getY(i) + h * .46, k * cos(a)); n.setXYZ(i, nx * cos(a) + nz * sin(a), n.getY(i), nz * cos(a) - nx * sin(a)); } tas.met(pose(g, x, y, z, 0, tour, 0), M[etiquette]); }
}
function bougie(tas, M, b, r, h, cire, coupe) {               // la cire fondue creuse le dessus, la mèche finit sur b.p
  const { x, z } = b.p, y = b.p.y - h - .07;
  tas.met(pose(bosse(tourne([[.001, 0], [r * .9, 0], [r, .025], [r * 1.02, h * .5], [r * .98, h - .02], [r * .86, h + .008], [r * .6, h - .03], [.001, h - .04]]), .008), x, y, z), M[cire]);
  tas.met(pose(boudin([[0, h - .05, 0], [.006, h + .02, 0], [0, h + .07, 0]], .013, { n: 8, m: 8 }), x, y, z), M.meche);
  if (coupe) tas.met(pose(bosse(tourne([[.001, -.03], [r * 1.15, -.03], [r * 1.45, 0], [r * 1.5, .045], [r * 1.38, .06], [r * 1.2, .02], [.001, .01]]), .006), x, y, z), M[coupe]);
}

function chambre() {
  const tas = new Tas(), h = hasard(41), M = { fuchsia: lisse(FUCHSIA), creme: mat(CREME), rose: mat('#eb9fa0'), clair: mat('#eab3a8'), canard: lisse(CANARD), eau: mat('#8cc9bb'), orange: lisse(ORANGE), planche: mat('#d58f84'), carreau: mat('#dda2a0'), carreau2: mat('#d39394'), joint: mat('#ecc8ba'), cadre: mat('#f6e4cc'), feuille: lisse('#3f8f6d'), feuille2: lisse('#5aa884'), meche: mat('#4a2621'), lin: linge('#f3dfc6'), linRose: linge('#ec8f9d'), linEau: linge('#86c5bb'), mousse: mat('#fff6f0'), ...cires };
  // le mur, repoussé au pouce
  const mur = new T.PlaneGeometry(17, 11, 220, 140), p = mur.attributes.position;
  for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i); p.setZ(i, .05 * onde(x * .42, y * .5, 1) + .016 * onde(x * 1.5, y * 1.4, 4)); } mur.computeVertexNormals();
  tas.met(pose(mur, 0, 0, MUR), pate('#dba3a2', { roughness: .95, clearcoat: 0, grain: .7 }));
  // carreaux bombés dans le bas, sous une baguette roulée
  for (let j = 0; j < 4; j++) for (let i = -14; i <= 14; i++) if (abs(i) > 2) tas.met(pose(dalle(.545, .5, .12, .055, [3, 3, 1], 4), i * .58 + .02 * (h() - .5), -1.42 - j * .54 + .015 * (h() - .5), MUR + .07 + .02 * h(), .04 * (h() - .5), .05 * (h() - .5), .03 * (h() - .5)), h() < .36 ? M.carreau2 : M.carreau);
  tas.met(pose(new T.PlaneGeometry(17, 3), 0, -2.6, MUR + .075), M.joint);
  { const b = []; for (let i = 0; i <= 22; i++) b.push([-7 + i * .64, -1.06 + .012 * sin(i * 2.1), MUR + .1]); tas.met(boudin(b, t => .095 + .008 * sin(t * 60), { n: 160, m: 16, bouts: false }), M.clair); }
  // le miroir : anneau épais, un peu irrégulier
  { const c = []; for (let i = 0; i < 28; i++) { const a = i / 28 * 2 * PI, R = 2.12 + .02 * sin(a * 3 + 1) + .012 * sin(a * 7); c.push([R * cos(a), .5 + R * sin(a), MUR + .24]); }
    tas.met(bosse(boudin(c, t => .185 + .012 * sin(t * 2 * PI * 5 + 1), { boucle: true, n: 200, m: 32, bouts: false }), .012), M.cadre); }
  // étagères et consoles
  for (const y of [E1, E2]) for (const s of [-1, 1]) {
    tas.met(pose(bosse(dalle(3.1, .19, .86, .09, [40, 1, 8]), .012), s * 4.13, y - .095, MUR + .5, 0, 0, s * .004), M.planche);
    for (const x of [2.95, 4.75]) tas.met(boudin([[s * x, y - .15, MUR + .72], [s * x, y - .24, MUR + .55], [s * x, y - .42, MUR + .12]], .065, { n: 20, m: 14 }), M.clair);
  }
  const P = (x, y, z, o) => pot(tas, M, x, y, z, o);
  // en haut à gauche
  P(-4.3, E1, -2.72, { r: .37, h: .5, corps: 'creme', bouchon: 'rose', tete: 'boule', perle: 'fuchsia', tour: .1 });
  P(-3.5, E1, -2.62, { r: .33, h: .47, corps: 'fuchsia', bouchon: 'fuchsia', etiquette: 'creme', tour: .12 });
  P(-2.86, E1, -2.74, { r: .22, h: .66, corps: 'canard', bouchon: 'creme', tete: 'liege', col: .5 });
  P(-3.02, E1, -2.38, { r: .15, h: .17, corps: 'orange', bouchon: 'orange', col: .9 });
  P(-5.0, E1, -2.7, { r: .27, h: .62, corps: 'orange', bouchon: 'creme', tete: 'dome' });
  // en bas à gauche : serviettes, petit pot, bougie
  [['linEau', 0, .02], ['lin', .232, -.03], ['linRose', .464, .03]].forEach(([m, y, a]) => tas.met(pose(pliee(1.0, .057, .62), -3.35, E2 + y, -2.6, 0, a, 0), M[m]));
  P(-3.32, E2 + .69, -2.6, { r: .15, h: .15, corps: 'orange', bouchon: 'creme', col: .9 });
  bougie(tas, M, BOUGIES[2], .2, .4, 'cire', 'fuchsia'); P(-4.95, E2, -2.7, { r: .3, h: .5, corps: 'rose', bouchon: 'canard' });
  // en haut à droite : la plante devant la fenêtre
  P(2.86, E1, -2.62, { r: .29, h: .4, corps: 'rose', bouchon: 'fuchsia', tete: 'baie', etiquette: 'fuchsia', tour: -.1 });
  P(3.46, E1, -2.7, { r: .27, h: .56, corps: 'creme', bouchon: 'orange', tour: -.1 });
  tas.met(pose(bosse(tourne([[.001, 0], [.24, 0], [.3, .04], [.37, .3], [.4, .42], [.38, .47], [.33, .45], [.3, .38], [.001, .37]])), 4.42, E1, -2.66), M.canard);
  for (let i = 0; i < 26; i++) {
    const a = i * 2.4 + h() * .5, k = pow((i + .5) / 26, .6), pend = k > .8 ? .5 : 0, R = .16 + .42 * k, H = .74 - .42 * k * k - pend * h() * .9, b = V(4.42 + R * cos(a), E1 + .3 + H, -2.66 + R * sin(a) * .75);
    tas.met(boudin([[4.42 + .08 * cos(a), E1 + .36, -2.66 + .08 * sin(a)], [4.42 + R * .55 * cos(a), E1 + .42 + H * .8, -2.66 + R * .4 * sin(a)], b.toArray()], .017, { n: 12, m: 8 }), M.feuille2);
    tas.met(pose(galet(.125, .035, .19, 2.2, 18), b.x + .07 * cos(a), b.y - .02, b.z + .07 * sin(a), .45 + pend * .6, PI / 2 - a, 0, .85 + .4 * h()), i % 3 ? M.feuille : M.feuille2);
  }
  // en bas à droite
  bougie(tas, M, BOUGIES[3], .19, .33, 'cireRose', 'creme');
  tas.met(pose(bosse(tourne([[.001, 0], [.24, 0], [.29, .04], [.31, .25], [.28, .5], [.24, .53], [.22, .48], [.001, .44]])), 3.42, E2, -2.68), M.fuchsia);
  [[-.1, .08, -.2, 'orange'], [.03, -.03, .05, 'creme'], [.12, .05, .24, 'eau']].forEach(([x, z, a, m]) => { tas.met(pose(boudin([[0, 0, 0], [0, .3, 0], [0, .52, 0]], .032, { n: 14, m: 10 }), 3.42 + x, E2 + .38, -2.68 + z, 0, 0, -a), M.clair); tas.met(pose(galet(.075, .14, .055, 2.4, 20), 3.42 + x + sin(a) * .56, E2 + .38 + cos(a) * .56, -2.68 + z, 0, 0, -a), M[m]); });
  P(3.86, E2, -2.42, { r: .19, h: .21, corps: 'eau', bouchon: 'canard', col: .85 });
  bougie(tas, M, BOUGIES[4], .21, .53, 'cire', 'orange'); P(4.95, E2, -2.68, { r: .3, h: .44, corps: 'fuchsia', bouchon: 'rose', tete: 'dome' });
  // serviette pendue à sa barre, boules orange
  tas.met(boudin([[-4.75, -1.2, MUR + .42], [-3.7, -1.215, MUR + .43], [-2.6, -1.2, MUR + .42]], .05, { n: 30, m: 14 }), M.cadre); for (const x of [-4.8, -2.55]) tas.met(pose(galet(.105, .105, .105, 2, 24), x, -1.2, MUR + .42), M.orange);
  tas.met(pose(ruban([[-.1, -1.05], [-.09, -.3], [-.07, -.02], [0, .07], [.075, -.02], [.1, -.4], [.09, -1.3]], .042, .46), -3.75, -1.2, MUR + .42, 0, -PI / 2, 0), M.lin);
  // la baignoire et sa mousse
  { const g = bosse(tourne([[.001, -1.3], [.85, -1.3], [1.12, -.9], [1.2, -.3], [1.27, -.06], [1.27, .03], [1.19, .07], [1.1, 0], [1.05, -.25], [.001, -.3]], 72), .02); g.scale(1.15, 1, .62); tas.met(pose(g, 4.15, -1.42, -1.95), M.cadre);
    for (let i = 0; i < 46; i++) { const a = h() * 2 * PI, k = sqrt(h()), r = .09 + .13 * h(); tas.met(pose(galet(r, r * .92, r, 2, 18), 4.15 + 1.12 * k * cos(a), -1.42 + .1 * (1 - k) + .1 * h(), -1.95 + .55 * k * sin(a)), M.mousse); } }
  // la petite fenêtre
  const X = 3.72, Y = 1.6, bord = (a, r = .1) => tas.met(bosse(boudin(a.map(q => [X + q[0], Y + q[1], MUR + .13]), r, { n: 60, m: 18, bouts: false, boucle: a.length > 2 }), .01), M.cadre);
  { const c = []; for (let i = 0; i < 24; i++) { const a = i / 24 * 2 * PI, s = (v, q) => sign(v) * pow(abs(v), q); c.push([.66 * s(cos(a), .45), .56 * s(sin(a), .45)]); } bord(c, .115); } bord([[0, -.54], [0, .54]], .05); bord([[-.64, 0], [.64, 0]], .05);
  tas.met(pose(bosse(dalle(1.66, .13, .36, .065, [12, 1, 3]), .008), X, Y - .67, MUR + .2), M.cadre);

  const scene = new T.Scene(); scene.add(tas.groupe());
  const carre = f => { const g = new T.PlaneGeometry(1.26, 1.08); return new T.Mesh(g, new T.ShaderMaterial({ uniforms: { uNuit: { value: 0 } }, vertexShader: 'varying vec2 v; void main(){ v=uv; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.); }', fragmentShader: `varying vec2 v; uniform float uNuit; void main(){ ${f} }` })); };
  const ciel = carre(`float c=smoothstep(.34,.26,length((v-vec2(.3,.18))*vec2(1.,1.5)))+smoothstep(.3,.22,length((v-vec2(.62,.1))*vec2(1.,1.3)));
    vec3 j=mix(vec3(1.5,1.02,.78),vec3(1.25,1.1,1.02),v.y)+vec3(.25,.2,.17)*min(c,1.);
    vec3 n=mix(vec3(.17,.07,.19),vec3(.05,.035,.13),v.y)+vec3(1.5,1.2,.85)*smoothstep(.115,.1,length((v-vec2(.27,.72))*vec2(1.08,1.)));
    gl_FragColor=vec4(mix(j,n,uNuit),1.);`); ciel.position.set(X, Y, MUR + .06);
  // la glace rend la pièce d'en face : un ton pâle, deux reflets en biais
  const glace = new T.Mesh(new T.CircleGeometry(2.1, 80), new T.MeshStandardMaterial({ color: '#f3cfc2', roughness: .55 })); glace.position.set(0, .5, MUR + .1); glace.receiveShadow = true;
  glace.material.onBeforeCompile = s => { s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec2 vG;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvG=position.xy;'); s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec2 vG;').replace('#include <color_fragment>', '#include <color_fragment>\nfloat bi=vG.x*.8+vG.y*.6; diffuseColor.rgb*=.86+.1*smoothstep(-2.,2.,vG.y)+.16*smoothstep(-1.75,-1.6,bi)*smoothstep(-1.1,-1.25,bi)+.12*smoothstep(1.2,1.3,bi)*smoothstep(1.62,1.5,bi);'); };
  scene.add(ciel, glace);
  // elle, vue du mur : une ombre et rien d'autre
  const ombre = new T.Mesh(mergeGeometries([pose(galet(1.25, 1.35, 1, 2, 32), 0, .1, -.2), pose(galet(1.7, 1.2, .7, 2, 32), 0, -1.6, -.4)]), new T.MeshBasicMaterial({ colorWrite: false, depthWrite: false })); ombre.castShadow = true; scene.add(ombre);

  // lumières : toujours les mêmes, seule leur force change
  const cle = new T.DirectionalLight('#ffe2c4', 1); cle.position.set(-3, 4.2, 5); cle.castShadow = true; cle.shadow.mapSize.set(2048, 2048); Object.assign(cle.shadow.camera, { left: -7, right: 7, top: 5, bottom: -5, near: .5, far: 16 }); cle.shadow.radius = 9; cle.shadow.normalBias = .03;
  const dome = new T.HemisphereLight('#ffe9dc', '#d9677a', 1), n = 128, px = new Uint8Array(n * n * 4), S = (a, b, v) => T.MathUtils.smoothstep(v, a, b);
  for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) { const x = abs(i / n * 2 - 1), y = abs(j / n * 2 - 1), c = (1 - S(.5, .62, pow(pow(x, 6) + pow(y * .86, 6), 1 / 6))) * S(.035, .085, x) * S(.035, .085, y); px.set([255 * c, 255 * c, 255 * c, 255], (j * n + i) * 4); }
  const carreaux = new T.DataTexture(px, n, n); carreaux.minFilter = carreaux.magFilter = T.LinearFilter; carreaux.needsUpdate = true;
  const soleil = new T.SpotLight('#ffdcae', 1, 0, .2, 0, 0); soleil.position.set(1.6, 6.4, 5.2); soleil.target.position.set(-3.55, 1.25, MUR); soleil.map = carreaux; soleil.castShadow = true; soleil.shadow.mapSize.set(1024, 1024); soleil.shadow.camera.near = 2; soleil.shadow.camera.far = 18; soleil.shadow.radius = 4; soleil.shadow.normalBias = .02;
  const feux = BOUGIES.filter(b => b.flou).map(b => { const l = new T.PointLight('#ff9a4a', 0, 5, 1.6); l.position.copy(b.p).add(V(0, .12, .22)); return l; });
  const flammes = new T.Group(), jaune = new T.MeshBasicMaterial({ color: new T.Color(5.5, 2.7, .85) }); for (const b of BOUGIES) if (b.flou) { const f = new T.Mesh(tourne([[.001, 0], [.04, .035], [.048, .08], [.026, .16], [.001, .24]], 20), jaune); f.position.copy(b.p); f.scale.setScalar(b.taille); flammes.add(f); }
  scene.add(cle, dome, soleil, soleil.target, ...feux, flammes);
  const heure = b => {
    luire(b ? .55 : 0); cle.intensity = b ? .3 : 1.35; cle.color.set(b ? '#a58be0' : '#ffeadb'); dome.intensity = b ? .34 : .85; dome.color.set(b ? '#a98be0' : '#ffe9dc'); dome.groundColor.set(b ? '#6a2a50' : '#d48a8c');
    soleil.intensity = b ? .6 : 6.2; soleil.color.set(b ? '#9fa6ff' : '#ffdcae'); feux.forEach(f => { f.intensity = b ? 2.6 : 0; }); flammes.visible = b; ciel.material.uniforms.uNuit.value = +b; scene.environmentIntensity = b ? .08 : .36;
  };
  return { scene, heure };
}

// --- La plaque : photo du fond, floue comme derrière un objectif de portrait. Refaite si le cadre change ou à la première nuit.
const PLEIN = 'varying vec2 v; void main(){ v=uv; gl_Position=vec4(position.xy,0.,1.); }';
const FLOU = /* glsl */`varying vec2 v; uniform sampler2D uT; uniform vec2 uPas; uniform float uVif;
void main(){ vec3 s=vec3(0.); float k=0.; for(int i=0;i<N;i++){ float a=float(i)*2.399963, r=sqrt((float(i)+.5)/float(N)); vec3 c=texture2D(uT,v+vec2(cos(a),sin(a))*r*uPas).rgb; float w=1.+uVif*min(3.,dot(c,vec3(.33))); s+=c*w; k+=w; } gl_FragColor=vec4(s/k,1.); }`;
function fond(ctx) {
  const { rendu, cam } = ctx, piece = chambre(), MARGE = 1.07, HP = 880, FLOUE = .0125;
  const u = { uJour: { value: null }, uSoir: { value: null }, uNuit: { value: 0 }, uVacille: { value: 1 } };
  const plaque = new T.Mesh(new T.PlaneGeometry(1, 1), new T.ShaderMaterial({ uniforms: u, depthTest: false, depthWrite: false, vertexShader: 'varying vec2 v; void main(){ v=uv; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.); }',
    fragmentShader: /* glsl */`varying vec2 v; uniform sampler2D uJour,uSoir; uniform float uNuit,uVacille;
      void main(){ vec3 c=vec3(0.); if(uNuit<1.) c+=texture2D(uJour,v).rgb*(1.-uNuit); if(uNuit>0.){ vec3 n=texture2D(uSoir,v).rgb; c+=n*mix(1.,uVacille,smoothstep(.05,.45,n.r-n.b))*uNuit; } gl_FragColor=vec4(c,1.);
      #include <tonemapping_fragment>
      #include <colorspace_fragment>
      }` }));
  plaque.renderOrder = -100; plaque.frustumCulled = false;
  const oeil = new T.PerspectiveCamera(), plein = new T.OrthographicCamera(-1, 1, 1, -1, 0, 1), page = new T.Scene(), carre = new T.Mesh(new T.PlaneGeometry(2, 2)); page.add(carre);
  const flou = n => new T.ShaderMaterial({ defines: { N: n }, uniforms: { uT: { value: null }, uPas: { value: new T.Vector2() }, uVif: { value: 0 } }, vertexShader: PLEIN, fragmentShader: FLOU, depthTest: false, depthWrite: false, toneMapped: false }), grand = flou(120), petit = flou(28); grand.uniforms.uVif.value = 1.2;
  const cible = (w, h, o) => new T.WebGLRenderTarget(w, h, { type: T.HalfFloatType, depthBuffer: false, ...o }), photos = [null, null], place = V(9e9, 0, 0), dir = V(); let aspect = 0, fov = 0, vise = 0, avant = 0;
  function photographier(b) {
    const garde = rendu.getRenderTarget(), auto = rendu.autoClear, w = Math.round(HP * oeil.aspect), brut = cible(w, HP, { depthBuffer: true, samples: 4 }), a = cible(w, HP), z = photos[+b] ?? (photos[+b] = cible(w, HP));
    if (z.width !== w) z.setSize(w, HP); rendu.autoClear = true;
    piece.heure(b); piece.scene.environment = ctx.scene.environment; rendu.setRenderTarget(brut); rendu.render(piece.scene, oeil);
    const passe = (m, de, vers, r) => { m.uniforms.uT.value = de.texture; m.uniforms.uPas.value.set(r / oeil.aspect, r); carre.material = m; rendu.setRenderTarget(vers); rendu.render(page, plein); };
    passe(grand, brut, a, FLOUE); passe(petit, a, z, FLOUE * .3); brut.dispose(); a.dispose(); rendu.setRenderTarget(garde); rendu.autoClear = auto; u[b ? 'uSoir' : 'uJour'].value = z.texture; luire(.5 * vise);
  }
  const faites = [false, false];
  plaque.onBeforeRender = () => {
    if (cam.position.distanceToSquared(place) > 1e-4 || cam.aspect > aspect) {   // un simple gros plan garde la même photo
      fov ||= cam.fov; place.copy(cam.position); aspect = max(16 / 9, cam.aspect); const t = tan(fov * PI / 360) * MARGE, D = cam.position.z + 2.4;
      oeil.fov = Math.atan(t) * 360 / PI; oeil.aspect = aspect; oeil.near = 2; oeil.far = 60; oeil.position.copy(cam.position); oeil.quaternion.copy(cam.quaternion); oeil.updateProjectionMatrix(); oeil.updateMatrixWorld();
      cam.getWorldDirection(dir); plaque.position.copy(cam.position).addScaledVector(dir, D); plaque.quaternion.copy(cam.quaternion); plaque.scale.set(2 * D * t * aspect, 2 * D * t, 1); plaque.updateMatrixWorld(); faites[0] = faites[1] = false;
    }
    const m = performance.now(), dt = min(.05, (m - avant) / 1000), s = m / 1000; avant = m;
    u.uNuit.value = ctx.fige ? vise : T.MathUtils.clamp(u.uNuit.value + sign(vise - u.uNuit.value) * min(dt / 1.4, abs(vise - u.uNuit.value)), 0, 1);
    u.uVacille.value = ctx.fige ? 1 : 1 + .045 * sin(s * 6.1 + 2 * sin(s * 1.7)) + .025 * sin(s * 13.7);
    if (u.uNuit.value < 1 && !faites[0]) { photographier(false); faites[0] = true; } if (u.uNuit.value > 0 && !faites[1]) { photographier(true); faites[1] = true; }
  };
  const loin = new T.Group(); loin.add(plaque); return { loin, nuit: b => { vise = +!!b; }, soir: () => u.uNuit.value * u.uVacille.value };
}

// --- Le comptoir et ses deux bouts.
function comptoir() {
  const tas = new Tas(), M = { creme: mat(CREME), rose: lisse(ROSE), fuchsia: lisse(FUCHSIA), orange: lisse(ORANGE), meche: mat('#4a2621'), lin: linge('#f5e2cb'), linEau: linge('#7fc0b8'), linRose: linge('#e8809a'), ...cires };
  const dessus = dalle(10, .46, 1.62, .17, [120, 1, 16], 8), p = dessus.attributes.position;           // plat là où l'on pose, bosselé sur la tranche
  for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i), z = p.getZ(i), k = T.MathUtils.smoothstep(z, .5, .8); p.setZ(i, z + k * .03 * onde(x * .9, y, 2)); p.setY(i, y - k * .012 + k * .02 * onde(x * 1.3, 1, z)); }
  tas.met(pose(dessus, 0, DESSUS - .23, 1.41), pate('#f6e3cb', { roughness: .55, clearcoat: .3, grain: 1.35 }));
  for (let i = -2; i <= 2; i++) { tas.met(pose(bosse(dalle(1.86, .8, .2, .09, [10, 5, 1]), .012), i * 1.95, DESSUS - .92, 2.0), M.creme); tas.met(pose(galet(.12, .1, .1, 2.2, 24), i * 1.95, DESSUS - .8, 2.16), M.orange); }
  tas.met(pose(dalle(10, 1.1, 1.3, .1, [4, 2, 2]), 0, DESSUS - .95, 1.4), M.rose);
  // à gauche : deux petites serviettes, une bougie
  tas.met(pose(pliee(.74, .044, .52), -3.17, DESSUS, 1.5, 0, .1, 0), M.linEau); tas.met(pose(pliee(.7, .042, .49), -3.16, DESSUS + .18, 1.5, 0, .03, 0), M.lin);
  bougie(tas, M, BOUGIES[0], .14, .61, 'cireRose', 'orange');
  tas.met(pose(bosse(galet(.17, .075, .115, 2.7, 40), .008), -3.02, DESSUS + .43, 1.52, 0, .3, 0), M.fuchsia);   // un savon sur la pile
  // à droite : une bougie. Le reste de ce bout est au chaton.
  bougie(tas, M, BOUGIES[1], .165, .37, 'cire', 'fuchsia');
  return tas.groupe();
}

// ctx : rendu, scene, cam, fige. Rend aussi nuit(b) et les bougies.
export function decor(ctx) { const f = fond(ctx); return { loin: f.loin, pres: comptoir(), nuit: f.nuit, temps() { luire(.5 * f.soir()); }, bougies: BOUGIES }; }
