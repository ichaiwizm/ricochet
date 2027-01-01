/* Le séisme : le sol de papier se déchire depuis le clic, l'onde part de la déchirure et gagne la ville de proche en
   proche. Chaque lieu a donc son heure : un frisson rapide la précède, puis le grand mouvement arrive.
   Un immeuble oscille à sa propre période, longue s'il est haut ; il cède après quelques balancements, selon sa hauteur
   et la distance. Les feuilles soulevées et la faille restent jusqu'à la remise à neuf. */
import * as THREE from 'three';
import { COULEURS, hasard } from '../socle/commun.js';
import { commune, numero } from '../style/matiere.js';
import { feuilles, bribes, relief, auSol } from './feuilles.js';

const FORCES = [   // longueur sans tracé, demi-largeur, énergie au pied, portée du mouvement, durée du grand mouvement
  { long: 20, large: 0.55, energie: 13, portee: 15, duree: 3.5, sol: 0.018 }, { long: 34, large: 0.95, energie: 25, portee: 24, duree: 5.5, sol: 0.035 }, { long: 52, large: 1.5, energie: 42, portee: 36, duree: 7.5, sol: 0.043 },
];
const DECHIRE = 15, FRISSON = 36, ONDE = 12, PAS = 0.9, POINTS = 190, DALLES = 320, GARDEES = 3, BEANTE = 1.75, PI2 = Math.PI * 2, SOMMETS = 48000;
const borne = (x, a = 0, b = 1) => x < a ? a : x > b ? b : x, doux = x => (x = borne(x), x * x * (3 - 2 * x));
const tirette = x => x <= 0 ? 0 : x >= 1 ? 1 : 1 - Math.pow(1 - x, 2.2) * Math.cos(x * 7);
const rang = (f = 0.6) => f < 0.45 ? 0 : f < 0.8 ? 1 : 2, lu = (p, i) => p[i] ?? (i ? i > 1 ? p.z : p.y : p.x);

/** La couleur du papier à cet endroit, au plus près de ville/sol.js : chaussée, trottoir, pentes et jardin verts, îlots crème. */
const DALLE = new THREE.Color(COULEURS.blanc).lerp(new THREE.Color(COULEURS.gris), 0.28), ILOT = new THREE.Color(COULEURS.creme).lerp(new THREE.Color(COULEURS.kraftClair), 0.3);
const peauDuSol = (ville, x, z) => (ville?.rue?.(x, z) ?? -1) < 0 ? COULEURS.bitume : (ville?.pave?.(x, z) ?? -1) < 0 ? DALLE : x > 34 || z > 20 ? COULEURS.vert : ILOT;

/** L'intérieur de la fente : un V creusé par le regard dans chaque pixel, avec ses couches de carton, noir au fond. Autour,
    la peau du sol est arrachée : une marge de pâte claire au contour irrégulier. Le sol n'est pas percé.
    `marge` est la même formule des deux côtés. */
const marge = w => (0.4 + 0.3 * w) * Math.min(1, w * 5);
function matiereFente() {
  const m = new THREE.MeshLambertMaterial({ color: '#ffffff', side: THREE.DoubleSide, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }), C = n => ({ value: new THREE.Color(COULEURS[n]) });
  m.onBeforeCompile = s => {
    Object.assign(s.uniforms, { kA: C('kraft'), kB: C('kraftClair'), kC: C('bitume') });
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute vec4 fente; attribute vec2 travers; varying vec4 vF; varying vec2 vT; varying vec3 vP;')
      .replace('#include <project_vertex>', '#include <project_vertex>\nvF = fente; vT = travers; vP = (modelMatrix * vec4(transformed, 1.0)).xyz;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nuniform vec3 kA, kB, kC; varying vec4 vF; varying vec2 vT; varying vec3 vP;\nfloat hb(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }\nfloat nb(vec2 p) { vec2 i = floor(p), f = p - i; f *= f * (3.0 - 2.0 * f); return mix(mix(hb(i), hb(i + vec2(1, 0)), f.x), mix(hb(i + vec2(0, 1)), hb(i + vec2(1, 1)), f.x), f.y); }')
      .replace('#include <color_fragment>', `
float w0 = max(vF.y, 0.01), bande = (0.4 + 0.3 * w0) * min(1.0, w0 * 5.0), cote = sign(vF.x), fibre = nb(vP.xz * 9.0), dehors = (abs(vF.x) - w0) / bande;
if (dehors > 0.25 + 0.55 * nb(vP.xz * 1.1) + 0.2 * nb(vP.xz * 4.3)) discard;
float w = w0 * (0.8 + 0.2 * nb(vP.xz * 1.7 + 40.0)) + 0.06 * (fibre - 0.5); bool peau = abs(vF.x) > w;
vec3 v = normalize(vP - cameraPosition); float a = vF.x, va = dot(v.xz, normalize(vT)), bas = max(-v.y, 0.02), P = 1.2 + 2.6 * w, k = w * bas / P;
float td = (w - a) / max(va + k, 1e-4), tg = (w + a) / max(k - va, 1e-4), t = min(va + k > 0.0 ? td : 1e5, k - va > 0.0 ? tg : 1e5), d = min(bas * t, P);
float l = vF.z + dot(v.xz, vec2(-normalize(vT).y, normalize(vT).x)) * t, c = d / 0.46 + 0.22 * nb(vec2(l * 1.6, 3.0)), n = floor(c), f = fract(c), net = max(fwidth(c), 0.01);
// Des feuilles de carton empilées : une peau lisse, puis ses cannelures. Chaque couche a sa teinte et son ombre, d'un seul ton.
vec3 q = n < 0.5 ? vec3(0.96, 0.92, 0.84) : mod(n, 2.0) < 0.5 ? kB : mix(kA, kB, 0.35);
float onde = abs((f - 0.67) / 0.25 - 0.8 * sin(l * 20.0)), cannelure = mix(0.3, 0.8, 1.0 - smoothstep(0.28, 0.28 + 4.0 * net, onde)), peauLisse = 1.0 - smoothstep(0.34, 0.34 + net, f);
diffuseColor.rgb = d > P - 0.01 || n > 4.5 ? vec3(0.006, 0.005, 0.005) : mix(kA * cannelure, q, peauLisse) * (td < tg ? 1.0 : 0.7) * pow(0.6, n);
if (peau) { float pas1 = step(0.3 + 0.3 * nb(vP.xz * 1.9 + 9.0), dehors); diffuseColor.rgb = mix(kB, vec3(0.97, 0.94, 0.88), pas1) * (0.9 + 0.1 * fibre); }`);
  };
  return m;
}

/** Le dessus dessiné de la ville, rangé par carrés de quatre mètres : une plaque soulevée y est découpée, avec ses marques. */
function peinture(ville) {
  const A = ville?.sol?.objet?.children?.[0]?.geometry?.attributes, cases = new Map(), cle = (i, k) => i * 1000 + k; if (!A?.position || !A.color || !A.couche) return null;
  const P = A.position.array, n = A.position.count / 3;
  for (let t = 0; t < n; t++) {
    const i = 9 * t, ux = P[i + 3] - P[i], uz = P[i + 5] - P[i + 2], vx = P[i + 6] - P[i], vz = P[i + 8] - P[i + 2]; if (Math.abs(ux * vz - uz * vx) < 1e-5 || A.normal.array[i + 1] < 0.5) continue;
    const a = Math.floor(Math.min(P[i], P[i + 3], P[i + 6]) / 4), b = Math.floor(Math.max(P[i], P[i + 3], P[i + 6]) / 4), c = Math.floor(Math.min(P[i + 2], P[i + 5], P[i + 8]) / 4), d = Math.floor(Math.max(P[i + 2], P[i + 5], P[i + 8]) / 4);
    for (let x = a; x <= b; x++) for (let z = c; z <= d; z++) { const k = cle(x, z); (cases.get(k) ?? cases.set(k, []).get(k)).push(t); }
  }
  const sommet = k => [P[3 * k], P[3 * k + 2], P[3 * k + 1], A.uv.array[2 * k], A.uv.array[2 * k + 1], A.couche.array[2 * k], A.couche.array[2 * k + 1], A.color.array[3 * k], A.color.array[3 * k + 1], A.color.array[3 * k + 2]];
  /** Ce qui est peint dans un quadrilatère convexe [[x, z] × 4] : des polygones de sommets [x, z, y, u, v, couche, déchire, r, v, b]. */
  return quad => {
    let aire = 0; for (let e = 0; e < 4; e++) { const a = quad[e], b = quad[(e + 1) % 4]; aire += a[0] * b[1] - b[0] * a[1]; } const Q = aire < 0 ? [...quad].reverse() : quad, xs = Q.map(q => q[0]), zs = Q.map(q => q[1]), vus = new Set(), sortie = [];
    for (let x = Math.floor(Math.min(...xs) / 4); x <= Math.max(...xs) / 4; x++) for (let z = Math.floor(Math.min(...zs) / 4); z <= Math.max(...zs) / 4; z++) for (const t of cases.get(cle(x, z)) ?? []) {
      if (vus.has(t)) continue; vus.add(t); let poly = [sommet(3 * t), sommet(3 * t + 1), sommet(3 * t + 2)];
      for (let e = 0; e < 4 && poly.length > 2; e++) { const a = Q[e], b = Q[(e + 1) % 4], f = q => (b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0]), garde = []; poly.forEach((q, i) => { const u = poly[(i + 1) % poly.length], g = f(q), h = f(u); if (g >= 0) garde.push(q); if (g >= 0 !== h >= 0) garde.push(q.map((v, k) => v + (u[k] - v) * g / (g - h))); }); poly = garde; }
      if (poly.length > 2) sortie.push(poly);
    }
    return sortie;
  };
}
/** Plaques de chaussée arrachées : dessus découpé dans la ville, carton ondulé d'un doigt, kraft dessous, trois plis francs.
    Rien ne se fabrique au clic : une plaque par image, juste avant que la déchirure l'atteigne, dans des tableaux fixes.
    Repère d'une plaque : t le long de la déchirure, s de la charnière (0) au bord libre (L), h au-dessus du sol. */
function plaques() {
  const objet = new THREE.Mesh(new THREE.BufferGeometry(), commune({ sommets: true })); objet.castShadow = objet.receiveShadow = true; objet.frustumCulled = false; objet.visible = false;
  const KRAFT = numero('kraft'), CHANT = numero('tranche-ondule'), PALE = numero('dechiree'), BLANC = [1, 1, 1], clair = new THREE.Color(COULEURS.blanc).toArray(), EP = 0.24;
  let L = [], attente = [], V = null, n = 0;
  function reserver() {
    const g = objet.geometry; V = { brut: new Float32Array(SOMMETS * 7) };
    for (const [nom, k] of [['position', 3], ['normal', 3], ['uv', 2], ['couche', 2], ['color', 3]]) { V[nom] = new THREE.BufferAttribute(new Float32Array(SOMMETS * k), k).setUsage(THREE.DynamicDrawUsage); g.setAttribute(nom, V[nom]); }
  }
  const poser = (id, pli, nor, pts, c, col, uvs) => { // nor : normale à plat (t, s, h) ; le sens des faces est remis d'après elle
    for (let i = 2; i < pts.length && n < SOMMETS - 3; i++) {
      const [a, b, d] = [pts[0], pts[i - 1], pts[i]], u = [0, 1, 2].map(k => b[k] - a[k]), v = [0, 1, 2].map(k => d[k] - a[k]), x = (u[1] * v[2] - u[2] * v[1]) * nor[0] + (u[2] * v[0] - u[0] * v[2]) * nor[1] + (u[0] * v[1] - u[1] * v[0]) * nor[2];
      for (let e = 0; e < 3; e++) {
        const k = e ? (x >= 0) === (e === 1) ? i - 1 : i : 0, q = pts[k], o = 7 * n, t = uvs?.[k], l = Array.isArray(col[0]) ? col[k] : col;
        V.brut[o] = pli; for (let m = 0; m < 3; m++) { V.brut[o + 1 + m] = q[m]; V.brut[o + 4 + m] = nor[m]; }
        V.uv.setXY(n, t ? t[0] : q[0] + id * 3, t ? t[1] : q[1]); V.couche.setXY(n, Array.isArray(c) ? c[k] : c, 0); V.color.setXYZ(n, l[0], l[1], l[2]); n++;
      }
    }
  };
  return {
    objet,
    vider() { L = []; attente = []; n = 0; objet.visible = false; objet.geometry.setDrawRange(0, 0); },
    prevoir(liste) { attente = liste.sort((a, b) => a.t - b.t); },
    /** (x, z) : milieu de la charnière ; (dx, dz) : vers la déchirure. */
    ajouter({ x, z, y, dx, dz, long, large, t, teinte, peindre, r }) {
      if (L.some(q => Math.hypot(q.x + q.dx * q.long / 2 - x - dx * long / 2, q.z + q.dz * q.long / 2 - z - dz * long / 2) < (q.large + large) * 0.42)) return;
      if (!V) reserver(); const id = L.length, ax = -dz, az = dx, f1 = long * r.entre(0.27, 0.38), f2 = long * r.entre(0.58, 0.7), k1 = r.entre(-0.16, 0.16), k2 = r.entre(-0.16, 0.16), a1 = r.entre(0.1, 0.24), a2 = a1 + r.entre(0.2, 0.38), a3 = r() < 0.55 ? a2 - r.entre(0.45, 0.75) : a2 + r.entre(0.3, 0.55), N = 9, haut = [0, 0, 1], debut = n;
      L.push({ x, z, y, dx, dz, ax, az, long, large, t, f1, f2, k1, k2, a: [a1, a2, a3], debut, fin: debut, pose: false });
      const C = Array.from({ length: 5 }, () => []), dents = Array.from({ length: N + 1 }, () => r.entre(0, 0.34)), bande = Array.from({ length: N + 1 }, () => r.entre(0.1, 0.34));
      for (let j = 0; j <= N; j++) for (let i = 0; i < 5; i++) {
        const bord = j === 0 || j === N, pres = j < 2 ? -1 : j > N - 2 ? 1 : 0, tt = pres ? pres * (large / 2 + (i ? r.entre(-0.14, 0.1) : 0)) + (bord ? 0 : -pres * (0.1 + 0.14 * r())) : (-0.5 + (j - 0.5) / (N - 1)) * large * 0.96;
        C[i][j] = [tt, i === 0 ? 0 : i === 1 ? f1 + k1 * tt : i === 2 ? f2 + k2 * tt : long - dents[j] - (i === 3 ? bande[j] : 0)];
      }
      const monde = q => [x + dx * q[1] + ax * q[0], z + dz * q[1] + az * q[0]], plat = (q, h) => [q[0], q[1], h];
      for (let i = 0; i < 4; i++) for (let j = 0; j < N; j++) {
        const pli = Math.min(i, 2), q = [C[i][j], C[i][j + 1], C[i + 1][j + 1], C[i + 1][j]], arrache = i === 3 || j === 0 || j === N - 1;
        if (arrache) poser(id, pli, haut, q.map(a => plat(a, -0.02)), PALE, clair);
        else {
          poser(id, pli, haut, q.map(a => plat(a, -0.16)), numero('papier'), teinte);   // même couleur dessous : aucune couture ne laisse voir le kraft
          const dessins = peindre?.(q.map(monde)) ?? [];
          if (!dessins.length) poser(id, pli, haut, q.map(a => plat(a, 0)), numero('papier'), teinte);
          for (const P of dessins) poser(id, pli, haut, P.map(v => { const X = v[0] - x, Z = v[1] - z; return [X * ax + Z * az, X * dx + Z * dz, v[2] - y]; }), P.map(v => v[5]), P.map(v => v.slice(7, 10)), P.map(v => [v[3], v[4]]));
        }
        poser(id, pli, [0, 0, -1], q.map(a => plat(a, -EP)), KRAFT, BLANC);
        poser(id, 3, haut, q.map(a => plat(a, 0.05)), KRAFT, BLANC);   // le lit mis à nu, à plat sur le sol
      }
      const chant = (a, b, pli) => { const l = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1, nt = (b[1] - a[1]) / l, ns = -(b[0] - a[0]) / l, sens = nt * (a[0] + b[0]) / 2 + ns * ((a[1] + b[1]) / 2 - long / 2) > 0 ? 1 : -1; poser(id, pli, [nt * sens, ns * sens, 0], [plat(a, -0.02), plat(b, -0.02), plat(b, -EP), plat(a, -EP)], CHANT, BLANC, [[a[0] + a[1], 1], [a[0] + a[1] + l, 1], [a[0] + a[1] + l, 0], [a[0] + a[1], 0]]); };
      for (let j = 0; j < N; j++) chant(C[4][j], C[4][j + 1], 2); for (let i = 0; i < 4; i++) for (const j of [0, N]) chant(C[i][j], C[i + 1][j], Math.min(i, 2));
      L[id].fin = n;
    },
    ouvrir(t) {
      let neuf = n; while (attente.length && attente[0].t < t + 0.3) { this.ajouter(attente.shift()); if (t < 900) break; }
      if (n > neuf) { for (const k of ['uv', 'couche', 'color']) { V[k].addUpdateRange(neuf * V[k].itemSize, (n - neuf) * V[k].itemSize); V[k].needsUpdate = true; } objet.visible = true; objet.geometry.setDrawRange(0, n); }
      for (const q of L) {
        if (q.pose) continue; const p = V.position.array, m = V.normal.array, B = V.brut, o = tirette((t - q.t) / 0.9), c0 = Math.cos(q.a[0] * o), s0 = Math.sin(q.a[0] * o), c1 = Math.cos(q.a[1] * o), s1 = Math.sin(q.a[1] * o), c2 = Math.cos(q.a[2] * o), s2 = Math.sin(q.a[2] * o);
        for (let v = q.debut, i = 7 * v, k = 3 * v; v < q.fin; v++, i += 7, k += 3) {
          if (!o) { p[k] = q.x; p[k + 1] = -50; p[k + 2] = q.z; continue; }
          const pli = B[i], T = B[i + 1], S = B[i + 2], h = B[i + 3], f1 = q.f1 + q.k1 * T, f2 = q.f2 + q.k2 * T, a = pli === 3 ? 0 : pli, c = pli === 3 ? 1 : a ? a > 1 ? c2 : c1 : c0, s = pli === 3 ? 0 : a ? a > 1 ? s2 : s1 : s0;
          const d = (a > 1 ? f1 * c0 + (f2 - f1) * c1 + (S - f2) * c2 : a ? f1 * c0 + (S - f1) * c1 : S * c) - (pli === 3 ? 0 : s1 * h), y = (a > 1 ? f1 * s0 + (f2 - f1) * s1 + (S - f2) * s2 : a ? f1 * s0 + (S - f1) * s1 : S * s) + (pli === 3 ? h : c1 * h + 0.07);   // l'épaisseur suit le pli du milieu : rien ne s'ouvre aux pliures
          const nt = B[i + 4], ns = B[i + 5], nh = B[i + 6], nr = ns * c - nh * s;
          p[k] = q.x + q.dx * d + q.ax * T; p[k + 1] = q.y + y; p[k + 2] = q.z + q.dz * d + q.az * T; m[k] = q.dx * nr + q.ax * nt; m[k + 1] = ns * s + nh * c; m[k + 2] = q.dz * nr + q.az * nt;
        }
        for (const A of [V.position, V.normal]) { A.addUpdateRange(3 * q.debut, 3 * (q.fin - q.debut)); A.needsUpdate = true; } q.pose = t > q.t + 0.95;
      }
    },
  };
}

/** Une déchirure et ses branches : points datés (quand le sol s'ouvre là), fente et feuilles soulevées. */
function faille(matiere) {
  const g = new THREE.BufferGeometry(), pos = new Float32Array(POINTS * 6), fente = new Float32Array(POINTS * 8), travers = new Float32Array(POINTS * 4), normales = new Float32Array(POINTS * 6).map((_, i) => i % 3 === 1 ? 1 : 0);
  for (const [n, t, k] of [['position', pos, 3], ['fente', fente, 4], ['travers', travers, 2], ['normal', normales, 3]]) g.setAttribute(n, new THREE.BufferAttribute(t, k));
  const objet = new THREE.Mesh(g, matiere), levees = plaques(), r2 = hasard('bords soulevés'); objet.frustumCulled = false; objet.visible = false; objet.receiveShadow = true;
  let pts = [];
  return {
    objet, levees, get points() { return pts; },
    tracer({ p, cap, long, large, r, ville, peindre }) {
      pts = []; const sol = (x, z) => ville?.hauteur?.(x, z) ?? 0, terre = (x, z) => ville?.terre?.(x, z) ?? 9, index = [];
      const suivre = (x, z, a, l, w, t0, branche) => {
        let vire = 0, debut = pts.length;
        for (let s = 0; s < l && pts.length < POINTS; s += PAS) {
          if (terre(x, z) < 0.8) break; if (Math.floor(s / PAS) % 3 === 0) vire = r.entre(-0.75, 0.75);
          const d = a + vire * (s ? 1 : 0), u = s / l, ouverture = w * Math.pow(Math.sin(Math.PI * borne(branche ? 0.5 + u * 0.5 : 0.08 + u * 0.92)), 0.6), i = pts.length;
          pts.push({ x, z, y: sol(x, z) + 0.05, s, nx: Math.cos(a), nz: -Math.sin(a), g: ouverture * r.entre(0.75, 1.15), d: ouverture * r.entre(0.75, 1.15), t: t0 + s / DECHIRE, w: ouverture });
          if (i > debut) index.push(2 * i - 2, 2 * i - 1, 2 * i, 2 * i, 2 * i - 1, 2 * i + 1);
          x += Math.sin(d) * PAS; z += Math.cos(d) * PAS;
        }
      };
      suivre(p[0], p[2], cap, long, large, 0.15, false);
      const tronc = pts.slice(); for (let i = 6, cote = 1; i < tronc.length - 5; i += r.entier(7, 12), cote = -cote) suivre(tronc[i].x, tronc[i].z, cap + cote * r.entre(0.6, 1.15), long * r.entre(0.12, 0.26), large * 0.5, tronc[i].t + 0.1, true);
      g.setIndex(index);
      // Peu de plaques, mais grandes : charnière loin de la fente, bord libre relevé. Pas à cheval sur une terrasse.
      levees.vider(); const prevues = [];
      for (let i = 2; i < pts.length; i++) for (const cote of [-1, 1]) {
        if ((i + (cote > 0 ? 2 : 0)) % 4 || r2() < 0.12) continue; const q = pts[i]; if (q.w < 0.3) continue;
        const biais = r2.entre(-0.22, 0.22), ox = (q.nx * Math.cos(biais) - q.nz * Math.sin(biais)) * cote, oz = (q.nz * Math.cos(biais) + q.nx * Math.sin(biais)) * cote, L = borne(1.5 + 0.9 * q.w, 1.5, 2.9) * r2.entre(0.85, 1.2), l = r2.entre(2.6, 4.2), loin = (cote > 0 ? q.d : q.g) * BEANTE + marge(q.w * BEANTE) * 0.5 + L, x = q.x + ox * loin, z = q.z + oz * loin;
        let bas = 1e9, haut = -1e9; for (const a of [0, L]) for (const b of [-l / 2, l / 2]) { const X = x - ox * a - oz * b, Z = z - oz * a + ox * b, y = terre(X, Z) < 0.5 ? 99 : sol(X, Z); bas = Math.min(bas, y); haut = Math.max(haut, y); } if (haut - bas > 0.3) continue;
        prevues.push({ x, z, y: haut, dx: -ox, dz: -oz, long: L, large: l, t: q.t + 0.08, teinte: new THREE.Color(peauDuSol(ville, x, z)).toArray(), peindre, r: r2 });
      }
      objet.visible = true; levees.prevoir(prevues);
    },
    ouvrir(t) {
      for (let i = 0; i < pts.length; i++) {
        const q = pts[i], o = tirette((t - q.t) / 0.8), a = q.g * o * BEANTE, b = q.d * o * BEANTE, m = (b - a) / 2, w = (a + b) / 2, e = marge(w), k = 6 * i, f = 8 * i;
        pos[k] = q.x - q.nx * (a + e); pos[k + 2] = q.z - q.nz * (a + e); pos[k + 3] = q.x + q.nx * (b + e); pos[k + 5] = q.z + q.nz * (b + e); pos[k + 1] = pos[k + 4] = q.y;
        fente[f] = -w - e; fente[f + 4] = w + e; fente[f + 1] = fente[f + 5] = w; fente[f + 2] = fente[f + 6] = q.s; travers[4 * i] = travers[4 * i + 2] = q.nx; travers[4 * i + 1] = travers[4 * i + 3] = q.nz;
      }
      for (const n of ['position', 'fente', 'travers']) g.attributes[n].needsUpdate = true;
      levees.ouvrir(t);
    },
    cacher() { objet.visible = false; levees.vider(); pts = []; },
  };
}

export function fleau(contexte) {
  const { scene, bus, monde, structure, ville } = contexte, r = hasard('séisme'), matiere = matiereFente(), failles = Array.from({ length: GARDEES }, () => faille(matiere)), dalles = feuilles(DALLES), poussiere = bribes(260, r);
  auSol(scene, monde, dalles.objet, poussiere.objet, ...failles.flatMap(f => [f.objet, f.levees.objet]));
  const sol = relief(ville), peindre = peinture(ville);
  for (let i = 0; i < DALLES; i++) dalles.decoupe(i, { bout: 0.1, pied: 0.05, bombe: 0.06, dechire: 1, epaisseur: 0.1, graine: r() });
  let tour = 0, actuelle = null, t = 0, F = FORCES[1], actif = false, arret = Infinity, fin = 0, cadence = 0, centre = [0, 0, 0], carte = [], coups = [], immeubles = new Map();
  /** Heure où l'onde arrive ici et distance à la faille : le chemin le plus rapide depuis un point déjà déchiré. */
  const arrivee = (x, z) => { let a = 1e9, d = 1e9, v = 0; for (const q of actuelle.points) { const l = Math.hypot(q.x - x, q.z - z); if (q.t + l / ONDE < a) { a = q.t + l / ONDE; v = q.t + l / FRISSON; } if (l < d) d = l; } return { a, d, frisson: v }; };
  /** Montée, plein mouvement, puis extinction lente. T = période propre du lieu. */
  const enveloppe = (u, T) => u <= 0 ? 0 : doux(u / (1.3 * T)) * (u < F.duree ? 1 : Math.exp(-(u - F.duree) / (1.6 * T))) * (t > arret ? Math.exp(-(t - arret) / 0.9) : 1);

  function preparer() {
    immeubles = new Map(); coups = []; carte = [];
    for (const m of structure?.immeubles ?? []) {
      const x = lu(m.p, 0), z = lu(m.p, 2), h = m.hauteur ?? 6, R = Math.min(m.rayon ?? 3, 8), o = arrivee(x, z), T = 0.28 + 0.058 * h, d = Math.max(0, o.d - R * 0.6), att = Math.exp(-d / F.portee), ang = Math.atan2(x - centre[0], z - centre[2]) + r.entre(-0.5, 0.5);
      immeubles.set(m, { ...o, T, dx: Math.sin(ang), dz: Math.cos(ang), ampli: 0.018 * h * att * (1 + rang3), ph: r() * 6 });
      // Trois coups au plus, au bout de ses balancements : le haut cède plus tard, et d'autant mieux qu'il est haut.
      const E = F.energie * att * (0.75 + 0.02 * h) * r.entre(0.8, 1.15) * (d < 0.5 ? 1.5 : 1); if (E < 5) continue;
      for (let k = 0; k < 3; k++) { const s = k % 2 ? -1 : 1; coups.push({ t: o.a + T * (1.25 + k * 0.5) + 0.3 * r(), d: { p: [x - Math.sin(ang) * s * R * 0.5, lu(m.p, 1) + h * [0.1, 0.34, 0.2][k], z - Math.cos(ang) * s * R * 0.5], dir: [Math.sin(ang) * s * 0.95, 0.2, Math.cos(ang) * s * 0.95], rayon: Math.min(6, 1.5 + R * 0.6), energie: E * [1, 0.8, 0.6][k] } }); }
    }
    coups.sort((a, b) => a.t - b.t);
    // Dalles de papier que l'onde soulève : cachées sous le sol, elles n'apparaissent qu'au passage.
    for (let R = 4, n = 0; R < F.portee * 1.9 && n < DALLES; R += 4.1) for (let k = 0, m = Math.floor(PI2 * R / 4.6); k < m && n < DALLES; k++) {
      const q = actuelle.points[Math.floor(r() * actuelle.points.length)], a = k / m * PI2 + r.entre(-0.1, 0.1), x = q.x + Math.sin(a) * R, z = q.z + Math.cos(a) * R; if ((ville?.terre?.(x, z) ?? 9) < 2) continue;
      const o = arrivee(x, z); if (o.d < F.large + 2.4) continue; dalles.teindre(n, peauDuSol(ville, x, z)); carte.push({ x, z, y: sol(x, z), ...o, cap: a + r.entre(-0.35, 0.35), L: r.entre(1.5, 3), l: r.entre(1.6, 3.2), att: Math.exp(-o.d / (F.portee * 1.3)) }); n++;
    }
    dalles.montrer(carte.length);
  }
  let rang3 = 1;
  function poserDalles() {
    for (let i = 0; i < carte.length; i++) {
      const q = carte[i], u = t - q.a; let e = 0; if (t < arret) for (const [debut, duree, f] of [[-0.15, 1, 1], [1.5, 0.8, 0.5], [3, 0.7, 0.3]]) { const v = (u - debut) / duree; if (v > 0 && v < 1) e = Math.sin(Math.PI * v) * f; }
      if (e < 0.02) { dalles.cacher(i); continue; } const h = e * q.att * (0.35 + 0.25 * rang3);
      dalles.poser(i, q.x - Math.sin(q.cap) * q.L * 0.4, q.y - 0.3 + 0.24 * Math.min(1, e * 3), q.z - Math.cos(q.cap) * q.L * 0.4, q.cap, 0, 0, q.L, q.l, h * 0.6, -h * 1.5, 0);
    }
    dalles.envoyer();
  }
  function osciller(m, s) {
    s[0] = s[1] = 0; const q = immeubles.get(m); if (!q) return; const u = t - q.a, e = enveloppe(u, q.T) * q.ampli, f = t > q.frisson && t < q.a + 1 ? 0.02 * (1 + rang3) * doux((t - q.frisson) * 3) * Math.sin(t * 46 + q.ph) : 0;
    const a = e * Math.sin(PI2 * u / q.T) + f, b = 0.35 * e * Math.sin(PI2 * u / (q.T * 0.73)); s[0] = q.dx * a - q.dz * b; s[1] = q.dz * a + q.dx * b;
  }
  /** Le sol balance lentement : plus sec, il arracherait les débris à leur place et ils glisseraient sur la route. */
  function secouer(p, v, s) { const A = F.sol * 46 * doux(t / 1.2) * enveloppe(t, 0.9); s[0] = A * Math.sin(t * 7); s[2] = A * 0.7 * Math.sin(t * 5.6 + 1); s[1] = A * 0.3 * Math.sin(t * 9.3 + 2); }
  /** Les choses posées sautent quand l'onde passe sous elles ; au bord de la faille, elles y glissent. */
  function champ(p, v, s) {
    s[0] = s[1] = s[2] = 0; const x = lu(p, 0), y = lu(p, 1), z = lu(p, 2); if (y > sol(x, z) + 1.6) return;
    let a = 1e9, d = 1e9, n = null; const P = actuelle.points; for (let i = 0; i < P.length; i += 3) { const q = P[i], l = Math.hypot(q.x - x, q.z - z); if (q.t + l / ONDE < a) a = q.t + l / ONDE; if (l < d) { d = l; n = q; } }
    const u = t - a; const saut = 24 * Math.exp(-d / F.portee) * (0.6 + 0.3 * rang3); if (u > 0 && u < 0.3 && saut > 14) s[1] = saut;   // un vrai saut ou rien : allégée, une chose posée glisserait
    if (n && t > n.t && d < n.w + 2.5 && d > 0.1) { s[0] = (n.x - x) / d * 5; s[2] = (n.z - z) / d * 5; }
  }
  function saupoudrer(dt) {
    cadence += dt * (40 + 35 * rang3); const P = actuelle.points;
    for (; cadence > 1; cadence--) { // au bord qui se déchire, puis en avant de l'onde : le papier sautille avant le choc
      const q = P[Math.floor(r() * P.length)], neuf = t - q.t; if (neuf > 0 && neuf < 0.5) { poussiere.jeter(q.x, q.y + 0.1, q.z, r.entre(-2.5, 2.5), r.entre(3, 7), r.entre(-2.5, 2.5), r.entre(0.12, 0.45), r.parmi([COULEURS.kraft, COULEURS.kraftClair, COULEURS.bitume, COULEURS.blanc])); continue; }
      if (neuf < 0) continue; const R = neuf * FRISSON, a = r() * PI2, x = q.x + Math.sin(a) * R, z = q.z + Math.cos(a) * R; if (R < F.portee * 2.2 && (ville?.terre?.(x, z) ?? 9) > 1) poussiere.jeter(x, sol(x, z) + 0.1, z, 0, r.entre(1.2, 2.6), 0, r.entre(0.08, 0.2), COULEURS.creme);
    }
  }
  function finir() { actif = false; monde?.secouer?.(null); monde?.champ?.('seisme', null); structure?.osciller?.(null); dalles.montrer(0); coups = []; actuelle?.ouvrir(1e3, 0); bus.dire('fleau', { id: 'seisme', phase: 'fin', p: centre }); }
  function vider() { if (actif) finir(); for (const f of failles) f.cacher(); poussiere.vider(); }
  bus.sur('remise', vider);

  return {
    id: 'seisme', nom: 'Séisme', touche: '3', geste: 'trace', portee: f => FORCES[rang(f)].portee,
    get actif() { return actif; },
    /** `vers` est le bout du tracé. Sans lui, la faille file vers le cœur de la ville. */
    lancer({ p, vers, force } = {}) {
      if (actif || !p) return false;
      F = FORCES[rang(force)]; rang3 = rang(force) + 1; centre = [lu(p, 0), lu(p, 1) ?? 0, lu(p, 2)]; const but = vers ? [lu(vers, 0), 0, lu(vers, 2)] : [4, 0, -6], dx = but[0] - centre[0], dz = but[2] - centre[2], l = Math.hypot(dx, dz);
      const f = failles[tour++ % GARDEES], cap = l > 3 ? Math.atan2(dx, dz) : r.entre(0, PI2); f.cacher(); f.tracer({ p: centre, cap, long: vers && l > 3 ? borne(l, 10, 75) : F.long, large: F.large, r, ville, peindre });
      if (!f.points.length) { f.cacher(); return false; }   // en pleine mer, rien à déchirer
      actuelle = f; t = 0; arret = Infinity; cadence = 0; preparer(); fin = Math.max(...f.points.map(q => q.t)) + F.portee / ONDE + F.duree + 3.5; actif = true;
      monde?.secouer?.(secouer); monde?.champ?.('seisme', champ); structure?.osciller?.(osciller); f.ouvrir(0, 0); poserDalles(); bus.dire('fleau', { id: 'seisme', phase: 'debut', p: centre }); return true;
    },
    avancer(dt) {
      poussiere.avancer(dt, sol); if (!actif) return; t += dt;
      actuelle.ouvrir(t, enveloppe(t, 1)); poserDalles(); if (t < arret) saupoudrer(dt);
      if (coups.length && coups[0].t <= t) { const c = coups.shift(); structure?.frapper?.(c.d); }   // un immeuble par image au plus
      if (t > fin || t > arret + 3) finir();
    },
    /** Le mouvement s'éteint en trois secondes ; ce qui est déchiré le reste. */
    arreter() { if (actif && t < arret) { arret = t; coups = []; } },
    vider,
  };
}
