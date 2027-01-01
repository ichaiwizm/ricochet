// Les habits : le bandeau de toilette et son noeud, puis le pull à col roulé dont chaque maille est modelée.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate } from './matiere.js';

const { sin, cos, PI, abs, exp, sqrt, max, min, pow, floor, atan2, hypot } = Math;
const FUCHSIA = '#cf1a6c', borne = (x, a = 0, b = 1) => min(b, max(a, x)), doux = (a, b, x) => { const t = borne((x - a) / (b - a)); return t * t * (3 - 2 * t); };
const bosse = (x, c, l) => exp(-(((x - c) / l) ** 2));

// Une nappe f(i,j) -> [x, y, z, ombre]. `ombre` assombrit les creux, que l'éclairage seul laisserait trop clairs.
function nappe(f, nu, nv, { tour = false, envers = false } = {}) {
  const w = nu + 1, p = new Float32Array(w * (nv + 1) * 3), c = new Float32Array(p.length), ix = [];
  for (let j = 0, k = 0; j <= nv; j++) for (let i = 0; i <= nu; i++, k += 3) { const q = f(i / nu, j / nv); p[k] = q[0]; p[k + 1] = q[1]; p[k + 2] = q[2]; const o = q[3] ?? 1; c[k] = pow(o, .8); c[k + 1] = c[k + 2] = pow(o, 1.25); }
  for (let j = 0; j < nv; j++) for (let i = 0; i < nu; i++) { const a = j * w + i, b = a + 1, d = a + w, e = d + 1; envers ? ix.push(a, e, b, a, d, e) : ix.push(a, b, e, a, e, d); }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(p, 3)); g.setAttribute('color', new T.BufferAttribute(c, 3)); g.setIndex(ix); g.computeVertexNormals();
  if (tour) { const n = g.attributes.normal, v = new T.Vector3(), u = new T.Vector3(); for (let j = 0; j <= nv; j++) { const a = j * w, b = a + nu; v.fromBufferAttribute(n, a).add(u.fromBufferAttribute(n, b)).normalize(); n.setXYZ(a, v.x, v.y, v.z); n.setXYZ(b, v.x, v.y, v.z); } }
  return g;
}
const pose = (g, m) => { const o = new T.Mesh(g, m); o.castShadow = o.receiveShadow = true; return o; };

// L'étoffe garde la pâte commune, avec un grain d'éponge plus serré et la couleur des creux.
function etoffe(grain, fin) {
  const m = pate(FUCHSIA, { grain, roughness: .82, clearcoat: 0, sheen: .55, sheenRoughness: .55, sheenColor: new T.Color('#ff6fae'), vertexColors: true }), avant = m.onBeforeCompile;
  m.onBeforeCompile = h => { avant(h); h.fragmentShader = h.fragmentShader.replace('+ br(p*46.)*.0012;', `+ br(p*52.)*${(.0016 * fin).toFixed(5)} + br(p*105.)*${(.0011 * fin).toFixed(5)};`); };
  m.customProgramCacheKey = () => `etoffe${grain}-${fin}`;
  return m;
}

// --- Le bandeau
const AXE = (a, v) => v.set(-1.08 * cos(a), .10 + 1.20 * sin(a), .06 + .30 * sin(a));
function geoArc() {
  const P = new T.Vector3(), A = new T.Vector3(), t = new T.Vector3(), n = new T.Vector3(), b = new T.Vector3();
  // Fronces : des bourrelets en biais, serrés et inégaux, qui se fondent en longs plis près du noeud.
  const phase = s => s * 5.1 + .42 * sin(s * 4.3 + .8) + .2 * sin(s * 9.7);
  return nappe((u, v) => {
    const a = .09 + (PI - .18) * v, k = u * 2 * PI, co = cos(k), si = sin(k), cote = a < PI / 2 ? -1 : 1, s = abs(a - PI / 2) * 1.14;
    AXE(a, P); AXE(a + .01, A); t.copy(A).sub(P).normalize(); const rentre = doux(1.2, 1.68, s); P.x -= cote * .07 * rentre; P.z -= .05 * rentre;   // les bouts se glissent sous les cheveux, au-dessus des oreilles
    n.set(-cos(a) * .8, sin(a) * .8, .62); n.addScaledVector(t, -n.dot(t)).normalize(); b.crossVectors(t, n);
    const large = .205 * (1 - .3 * doux(1.05, 1.68, s)) * (1 - .1 * bosse(s, 0, .3)), epais = .125, bout = sqrt(max(0, 1 - pow(abs(2 * v - 1), 26)));
    const e = 2.35, r = pow(pow(abs(co), e) + pow(abs(si), e), -1 / e), dehors = doux(-.35, .5, si);
    const travers = co * 1.15, q = phase(s + travers * (.07 + .05 * sin(s * 6 + cote)) + (cote > 0 ? .37 : 0)), f = q - floor(q), rang = floor(q), h = abs(sin(rang * 12.9 + cote * 3.1));
    const bourrelet = pow(max(0, 1 - pow(abs(2 * f - 1), 2.4)), .62), force = doux(.35, .75, s) * (.55 + .45 * h);
    const plis = (1 - doux(.3, .95, s)) * (bosse(co, .42 - .2 * s, .13) + .8 * bosse(co, -.3 + .1 * s, .12));
    const creux = force * (1 - bourrelet) * dehors + plis * dehors * .8, m = 1 - .3 * creux, x = co * r * large * (1 + .06 * force * (bourrelet - .6)) * bout, y = si * r * epais * m * (1 + .12 * force * bourrelet * (.4 + h) + .05 * sin(k * 2 + rang * 1.7) * force) * bout;
    return [P.x + b.x * x + n.x * y, P.y + b.y * x + n.y * y, P.z + b.z * x + n.z * y, 1 - .42 * borne(creux)];
  }, 56, 340, { tour: true, envers: true });
}
// Une boucle : un coussin pincé au centre, au bord extérieur presque carré, creusé de plis qui partent du noeud.
function geoBoucle(cote) {
  return nappe((u, v) => {
    const k = u * 2 * PI, t = 1 - pow(1 - v, 1.7), fin = t < .5 ? 1 : pow(max(0, 1 - pow((t - .5) / .5, 3.1)), 1 / 2.5), co = cos(k), si = sin(k), e = 2.5, r = pow(pow(abs(co), e) + pow(abs(si), e), -1 / e);
    const h = (.165 + .135 * doux(0, .55, t)) * fin, d = (.12 + .125 * doux(0, .45, t)) * fin, Y = si * r, Z = co * r, devant = doux(-.1, .45, Z);
    const lon = 1 - doux(.2, .62, t), a1 = -.30 - .22 * t * (cote > 0 ? 1 : .45), a2 = .44 + .12 * t, l = .08 + .13 * t;
    const pli = borne(bosse(Y, a1, l) * (1 - doux(.45, .92, t)) + .6 * bosse(Y, a2, l * .9) * lon + .25 * bosse(Y, .06, .07) * (1 - doux(.12, .4, t)));
    const mou = 1 + .035 * sin(t * 7 + si * 2.4 + cote) + .025 * sin(si * 5 - t * 4);
    const y = h * Y * mou, z = d * Z * (1 - .5 * pli * devant) * mou;
    return [cote * (.03 + .7 * t - .03 * abs(Y) * doux(.75, 1, t)), y + .045 * t + .035 * t * t * Y, z - .07 * t * t, (1 - .38 * pli * devant) * (.62 + .38 * doux(.13, .3, t))];
  }, 96, 90, { tour: true, envers: cote > 0 });
}
function geoCentre() {
  return nappe((u, v) => {
    const k = u * 2 * PI, b = PI * (v - .5), sp = (a, p) => Math.sign(a) * pow(abs(a), p), X = sp(max(0, cos(b)), .62) * sp(sin(k), .72), Y = sp(sin(b), .66), Z = sp(max(0, cos(b)), .62) * sp(cos(k), .72), dv = doux(0, .5, Z);
    const c1 = -.36 + .07 * sin(Y * 2), c2 = .34 + .06 * cos(Y * 2.4), pli = borne(bosse(X, c1, .12) + .85 * bosse(X, c2, .11)) * dv * (.55 + .45 * abs(Y));
    return [.178 * X * (1 - .07 * (1 - Y * Y)), .232 * Y * (1 - .06 * pli), .175 * Z * (1 - .17 * pli), 1 - .34 * pli];
  }, 80, 60, { tour: true });
}
export function bandeau() {
  const g = new T.Group(), tissu = etoffe(1, 1), noeud = new T.Group(), gauche = pose(geoBoucle(-1), tissu), droite = pose(geoBoucle(1), tissu), centre = pose(geoCentre(), tissu);
  g.add(pose(geoArc(), tissu)); noeud.add(gauche, droite, centre); noeud.position.set(0, 1.36, .56); noeud.rotation.x = -.1; g.add(noeud);
  // Trois ressorts : l'écrasement, le battement de chaque boucle. Au repos, plus rien ne bouge.
  let ecrase = 0, vE = 0, bG = 0, vG = 0, bD = 0, vD = 0;
  g.noeud = noeud;
  g.vise = p => abs(p.x) < .76 && abs(p.y - 1.38) < .3;            // p : point visé, repère du visage
  g.toucher = (x = 0, force = 1) => { vE -= 3.4 * force; vG += (x > .15 ? 2.2 : 5.2) * force; vD += (x < -.15 ? 2.2 : 5.2) * force; };
  g.temps = (t, dt, e) => {
    if (e?.contact) { const s = min(1, e.vitesse * .25) * dt * 5; vG += s * sin(t * 17); vD += s * sin(t * 17 + 1.1); }
    for (let i = 0; i < 4; i++) { const d = min(dt, .05) / 4; vE += (-210 * ecrase - 9 * vE) * d; ecrase += vE * d; vG += (-165 * bG - 6.5 * vG) * d; bG += vG * d; vD += (-150 * bD - 6.2 * vD) * d; bD += vD * d; }
    const s = borne(ecrase, -.3, .3); noeud.scale.set(1 - s * .55, 1 + s, 1 - s * .4);
    gauche.rotation.set(0, -bG * .35, -bG * .75); droite.rotation.set(0, bD * .35, bD * .75);
  };
  return g;
}

// --- Le tricot. Chaque maille est un V de deux brins dodus ; le bas du brin glisse sous le rang suivant.
function brin(q, r) {                                              // q en colonnes, r en rangs croissants vers le bas
  const c = q - floor(q), x = c < .5 ? c : 1 - c; let h = 0;
  for (let k = floor(r) - 1; k <= floor(r) + 1; k++) {
    const y = r - k - .5, dx = x - .255, l = dx - y * .30, L = y + dx * .55;          // le brin rejoint le milieu en descendant
    const d = (l / .25) ** 2 + (L / .80) ** 2; if (d < 1) h = max(h, sqrt(1 - d) * (1 - .2 * y));
  }
  return h;
}
function tricoter(base, cols, rangs, relief, pc, pr, o = {}) {      // base(q, r, v) pose le point d'une colonne et d'un rang
  const a = new T.Vector3(), b = new T.Vector3(), c = new T.Vector3(), n = new T.Vector3(), E = .04;
  return nappe((u, v) => {
    const q = u * cols + (o.debut ?? 0), r = v * rangs; base(q, r, a); base(q + E, r, b).sub(a); base(q, r + E, c).sub(a); n.crossVectors(c, b).normalize();
    const h = brin(q, r + .1 * sin(floor(q) * 2.3)), f = relief * (h - .55) * (o.fondu ? o.fondu(q, r) : 1);
    return [a.x + n.x * f, a.y + n.y * f, a.z + n.z * f, .44 + .56 * doux(.1, .85, h)];
  }, round(cols * pc), round(rangs * pr), { tour: o.tour, envers: true });
}
const round = Math.round;
// Une courbe parcourue à vitesse constante, en table.
function reglette(pts, ferme) {
  const c = new T.CatmullRomCurve3(pts.map(p => new T.Vector3(...p)), !!ferme, 'centripetal'); c.arcLengthDivisions = 400; const L = c.getLength();
  const N = 600, A = [], G = []; for (let i = 0; i <= N; i++) { A.push(c.getPointAt(i / N)); G.push(c.getTangentAt(i / N)); }
  const lire = Q => (s, v) => { const x = borne(s / L) * N, i = min(N - 1, floor(x)); return v.lerpVectors(Q[i], Q[i + 1], x - i); };
  return { L, a: lire(A), t: lire(G) };
}
export function pull() {
  const g = new T.Group(), laine = etoffe(.7, 1.5), geos = [], MC = .146, MR = .116, P = new T.Vector3();
  { // le col, un rouleau replié : dedans, lèvre ronde, puis le revers épais
    const prof = reglette([[.40, -1.12, 0], [.435, -1.035, 0], [.50, -1.025, 0], [.555, -1.09, 0], [.575, -1.2, 0], [.565, -1.32, 0], [.51, -1.40, 0], [.42, -1.41, 0]]), cols = 26, rangs = round(prof.L / .104);
    geos.push(tricoter((q, r, v) => { prof.a(r / rangs * prof.L, P); const a = q / cols * 2 * PI, m = 1 + .012 * sin(a * 3 + 1); return v.set(P.x * sin(a) * m, P.y + .012 * sin(a * 2 + .6), -.1 + P.x * cos(a) * .95 * m); }, cols, rangs, .056, 12, 9, { tour: true }));
  }
  { // le buste : la ligne des épaules donne les colonnes, l'arrondi vers la poitrine donne les rangs
    const demi = [[0, -1.30, 0], [.3, -1.305, 0], [.6, -1.35, 0], [.86, -1.44, 0], [1.06, -1.6, 0], [1.17, -1.84, 0], [1.22, -2.15, 0]], ligne = reglette([...demi.slice(1).reverse().map(p => [-p[0], p[1], 0]), ...demi]), cols = round(ligne.L / MC / 2) * 2;
    const buste = (sens) => (q, r, v) => {
      ligne.a((q / cols) * ligne.L, P); const x = P.x, bord = doux(.75, 1.2, abs(x)), D = .60 - .22 * bord, H = .27 + .03 * bord, quart = 1.5708 * sqrt((D * D + H * H) / 2), s = r * MR, a = min(PI / 2, s / quart * PI / 2), reste = max(0, s - quart);
      return v.set(x * (1 - .05 * sin(a) * bord), P.y - H * (1 - cos(a)) - reste, -.12 + sens * D * sin(a) + sens * .05 * sin(min(1, reste) * 1.5));
    };
    geos.push(tricoter(buste(1), cols, 9, .066, 12, 9));
    const dos = nappe((u, v) => { const p = buste(-1)(u * cols, v * 8, new T.Vector3()); return [p.x, p.y, p.z, .7]; }, 20, 8); geos.push(dos);
  }
  for (const c of [-1, 1]) { // les manches : une tête ronde sortie de l'emmanchure, puis le bras, sans le côté du corps ni ce que cache le comptoir
    const axe = reglette([[.66, -1.70, -.1], [.98, -1.85, -.08], [1.17, -2.06, -.05], [1.23, -2.2, -.03]]), cols = 18, rangs = round(axe.L / MR), R = .31, t = new T.Vector3(), n = new T.Vector3(), b = new T.Vector3();
    geos.push(tricoter((q, r, v) => {
      const s = r * MR; axe.a(s, P); axe.t(s, t); const a = c * q / cols * 2 * PI, k = R * (s < .26 ? sqrt(max(.004, 1 - ((.26 - s) / .262) ** 2)) : 1 + .06 * (s - .26)); n.set(0, 0, 1).addScaledVector(t, -t.z).normalize(); b.crossVectors(t, n);
      v.copy(P).addScaledVector(n, cos(a) * k).addScaledVector(b, -sin(a) * k); v.x *= c; return v;
    }, 11, rangs, .066, 12, 9, { debut: c > 0 ? -3 : -8 }));
  }
  g.add(pose(mergeGeometries(geos), laine)); return g;
}
