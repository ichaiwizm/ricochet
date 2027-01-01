/* La poussière de la ville en papier : de la ouate blanche et kraft.
   Chaque flocon est un vrai volume de fibres, parcouru par le rayon de l'œil. Il jaillit de la fente ou du point
   touché, s'étire dans son élan, se troue, s'effiloche, puis disparaît par ses trous ; quelques touffes retombent et restent.
   Ce qui s'écrase au sol chasse une couronne basse, à l'endroit et à l'instant où ça touche, dosée par l'énergie de la chute.
   Rien ne part d'une annonce : `effondrement` dit seulement la hauteur, donc l'ampleur des couronnes à venir.
   Un seul appel de dessin, un seul pour l'ombre. effets(contexte) → { avancer(dt,t), vider(), trier(camera), objet, etat() } */
import * as THREE from 'three';
import { COULEURS, hasard } from '../socle/commun.js';
import { relief } from './relief.js';

const NOMBRE = 220, POSEES = 56, PAR_IMAGE = 14, ATTENTES = 32, PIEDS = 6, CALME = [0, 0, 0], PAS_MAX = 7e7;   // pas de rayon par image

/* ---------- Le dessin des fibres : un cube de bruit qui se répète ---------- */
function fibres() {
  const N = 64, r = hasard('ouate'), T = new Uint8Array(N * N * N * 4);
  const grille = n => {
    const g = Float32Array.from({ length: n * n * n * 3 }, () => r() * 2 - 1);
    const i0 = new Int32Array(N), i1 = new Int32Array(N), f = new Float32Array(N), s = new Float32Array(N);
    for (let x = 0; x < N; x++) { const a = x * n / N; i0[x] = Math.floor(a); i1[x] = (i0[x] + 1) % n; f[x] = a - i0[x]; s[x] = f[x] ** 3 * (f[x] * (f[x] * 6 - 15) + 10); }
    // Une rangée à la fois : seules quatre arêtes dépendent de x, le reste est déjà mêlé.
    const S = new Float32Array(N * N * N), P = new Float32Array(n), K = new Float32Array(n);
    for (let z = 0, o = 0; z < N; z++) for (let y = 0; y < N; y++) {
      P.fill(0); K.fill(0);
      for (let c = 0; c < 4; c++) { const b = c & 1, d = c >> 1, w = (b ? s[y] : 1 - s[y]) * (d ? s[z] : 1 - s[z]), q = ((d ? i1[z] : i0[z]) * n + (b ? i1[y] : i0[y])) * n * 3; for (let i = 0; i < n; i++) { P[i] += g[q + i * 3] * w; K[i] += (g[q + i * 3 + 1] * (f[y] - b) + g[q + i * 3 + 2] * (f[z] - d)) * w; } }
      for (let x = 0; x < N; x++, o++) { const a = i0[x], b = i1[x], m = P[a] * f[x] + K[a]; S[o] = m + (P[b] * (f[x] - 1) + K[b] - m) * s[x]; }
    }
    return S;
  };
  const g = [3, 6, 3, 5, 5, 9, 9].map(grille), octet = v => Math.max(0, Math.min(255, Math.round(v * 255)));
  for (let i = 0, o = 0; i < N * N * N; i++, o += 4) {
    const a = g[3][i], b = g[4][i], c = g[5][i], d = g[6][i];
    T[o] = octet(0.5 + 0.75 * (g[0][i] + 0.5 * g[1][i]));
    T[o + 1] = octet(Math.exp(-(a * a + b * b) * 34));   // deux nappes qui se croisent : une mèche
    T[o + 2] = octet(Math.exp(-(c * c + d * d) * 22));   // la même chose en fin : un fil
    T[o + 3] = octet(0.5 + 0.8 * g[2][i]);
  }
  const t = new THREE.Data3DTexture(T, N, N, N);
  t.wrapS = t.wrapT = t.wrapR = THREE.RepeatWrapping; t.minFilter = THREE.LinearMipmapLinearFilter; t.magFilter = THREE.LinearFilter; t.generateMipmaps = true; t.needsUpdate = true;
  return t;
}

const TETE = `
attribute vec4 aLieu, aTour, aTaille, aFibre;
varying vec3 vOeil, vPoint; varying vec4 vLieu, vTaille, vFibre, vTour;
vec3 tourner(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }`;
const SOMMET = `#include <fog_pars_vertex>
${TETE}
void main() {
  vLieu = aLieu; vTaille = aTaille; vFibre = aFibre; vTour = aTour;
  vPoint = position; vOeil = tourner(vec4(-aTour.xyz, aTour.w), cameraPosition - aLieu.xyz) / aTaille.xyz;
  vec4 mvPosition = viewMatrix * vec4(aLieu.xyz + tourner(aTour, position * aTaille.xyz), 1.0);
  gl_Position = projectionMatrix * mvPosition;
  #include <fog_vertex>
}`;
const IMAGE = `precision highp float; precision highp sampler3D;
#include <common>
#include <fog_pars_fragment>
uniform mat4 projectionMatrix; uniform sampler3D uFibres; uniform vec3 uBlanc, uKraft, uSoleil, uLumiere, uCiel, uTerre; uniform float uPixel, uPas;
varying vec3 vOeil, vPoint; varying vec4 vLieu, vTaille, vFibre, vTour;
vec3 tourner(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
// Repère du flocon : sphère de rayon 1. Le motif suit sa taille de départ, donc les fibres s'étirent avec lui.
float masse(vec3 p, out vec3 m) {
  m = p * (0.2 + 0.1 * vFibre.x) + vLieu.w;      // une touffe a autant de bosses inégales qu'une grosse
  vec4 a = textureLod(uFibres, m, 0.0);
  m += (a.raa - 0.5) * 0.10;
  float l = length(p);                              // le bord de la sphère ne doit jamais se voir
  p += vec3(a.r - 0.5, a.a - 0.5, a.a - a.r) * 1.1;      // la silhouette se tord, ce n'est plus un oeuf
  return 0.80 - length(p) - 1.3 * smoothstep(0.62, 1.0, l) + (a.r - 0.5) * 1.75 + (a.a - 0.5) * 0.75 - vTaille.w * 1.05;
}
void main() {
  vec3 d = vPoint - vOeil; float A = dot(d, d), B = dot(vOeil, d), C = dot(vOeil, vOeil) - 1.0, D = B * B - A * C;
  if (D <= 0.0) discard;
  D = sqrt(D); float t0 = max((-B - D) / A, 0.0), t1 = (-B + D) / A;
  if (t1 <= t0) discard;
  float loin = length(d * vTaille.xyz), vu = vFibre.x * uPixel / max(loin, 0.1);             // rayon en pixels
  int pas = int(max(5.0, clamp(8.0 + vu * 0.10, 9.0, 24.0) * uPas)); float h = (t1 - t0) / float(pas), long_ = h * loin;
  float flou = clamp(log2(64.0 * 0.9 / max(uPixel / max(loin, 0.1), 1.0)), 0.0, 4.0);
  vec3 soleil = tourner(vec4(-vTour.xyz, vTour.w), uSoleil), haut = tourner(vec4(-vTour.xyz, vTour.w), vec3(0.0, 1.0, 0.0));
  float t = t0 + h * (0.25 + 0.5 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))));
  float reste = 1.0, touche = -1.0; vec3 somme = vec3(0.0), m, n; vec3 teinte = mix(uBlanc, uKraft, vFibre.z);
  for (int i = 0; i < pas; i++, t += h) {
    vec3 p = vOeil + d * t; float e = masse(p, m);
    if (e < -0.34) continue;
    float y = vLieu.y + dot(haut, p * vTaille.xyz) - vFibre.w;                                // au-dessus du sol
    if (y < 0.0) continue;
    vec4 f = textureLod(uFibres, m * 2.3 + 0.37, flou), g = textureLod(uFibres, m * 5.1 + 0.11, flou + 1.0);
    float brin = f.g * 0.75 + g.b * 0.65 + f.b * 0.35;
    // Coeur : bourre serrée mais creusée. Bord : seules les mèches dépassent.
    float q = smoothstep(0.0, 0.42, e) * (0.30 + 0.9 * brin) + smoothstep(-0.34, 0.06, e) * smoothstep(0.38, 0.95, brin) * 0.45;
    q *= smoothstep(0.0, 0.12, y);
    if (q < 0.004) continue;
    float a = 1.0 - exp(-q * vFibre.y * long_);
    float ombre = max(masse(p + soleil * 0.30, n), 0.0) + 0.6 * max(e, 0.0);
    float passe = exp(-ombre * 2.1), ciel = 0.5 + 0.5 * clamp(dot(haut, p) * 1.1 + 0.15 - e * 0.5, -1.0, 1.0);
    vec3 recu = uLumiere * (0.20 + 0.80 * passe) + mix(uTerre, uCiel, ciel) * (1.0 - 0.35 * max(e, 0.0));
    somme += reste * a * teinte * (0.66 + 0.46 * min(brin, 1.0)) * recu * RECIPROCAL_PI;
    reste *= 1.0 - a;
    if (touche < 0.0 && reste < 0.72) touche = t;
    if (reste < 0.03) break;
  }
  float plein = 1.0 - reste; if (plein < 0.006) discard;
  // La profondeur est celle où la ouate devient épaisse : un mur devant la cache, un mur derrière s'y voile.
  if (touche < 0.0) touche = 0.5 * (t0 + t1);
  vec4 c = projectionMatrix * viewMatrix * vec4(vLieu.xyz + tourner(vTour, (vOeil + d * touche) * vTaille.xyz), 1.0);
  gl_FragDepth = clamp(c.z / c.w * 0.5 + 0.5, 0.0, 1.0);
  gl_FragColor = vec4(somme / plein, plein);
  #include <tonemapping_fragment>
  #include <colorspace_fragment>
  #include <fog_fragment>
}`;

/** Une vitesse arrive en nombre ou en vecteur, selon qui parle. */
const allure = v => Array.isArray(v) ? Math.hypot(v[0], v[1], v[2]) : +v || 0;
const lisse = (a, b, x) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); };

export function effets(contexte) {
  const { scene, bus, ville, monde } = contexte, r = hasard('ouate qui vole'), sol = relief(ville);

  /* ---------- Réserve fixe et dessin ---------- */
  const boule = new THREE.IcosahedronGeometry(1.27, 1), g = new THREE.InstancedBufferGeometry();
  g.setAttribute('position', boule.attributes.position); if (boule.index) g.setIndex(boule.index);
  const voie = nom => { const a = new THREE.InstancedBufferAttribute(new Float32Array(NOMBRE * 4), 4).setUsage(THREE.DynamicDrawUsage); g.setAttribute(nom, a); return a; };
  const aLieu = voie('aLieu'), aTour = voie('aTour'), aTaille = voie('aTaille'), aFibre = voie('aFibre'); g.instanceCount = 0;
  const u = { uFibres: { value: fibres() }, uBlanc: { value: new THREE.Color(COULEURS.blanc).lerp(new THREE.Color('#ffffff'), 0.6) }, uKraft: { value: new THREE.Color(COULEURS.kraftClair) },
    uSoleil: { value: new THREE.Vector3(-0.45, 0.76, 0.45) }, uLumiere: { value: new THREE.Color(3, 2.8, 2.5) }, uCiel: { value: new THREE.Color(1.5, 1.6, 1.7) }, uTerre: { value: new THREE.Color(0.9, 0.7, 0.5) }, uPixel: { value: 900 }, uPas: { value: 1 } };
  const m = new THREE.ShaderMaterial({ uniforms: { ...THREE.UniformsUtils.clone(THREE.UniformsLib.fog), ...u }, vertexShader: SOMMET, fragmentShader: IMAGE, transparent: true, depthWrite: false, side: THREE.BackSide, fog: true });
  const objet = new THREE.Mesh(g, m); objet.name = 'ouate'; objet.frustumCulled = false; objet.renderOrder = 6; objet.castShadow = true;
  // Ombre légère : le flocon plein, percé au même dosage que lui.
  const o = new THREE.MeshDepthMaterial({ side: THREE.DoubleSide });
  o.onBeforeCompile = s => {
    s.vertexShader = s.vertexShader.replace('#include <common>', `#include <common>\n${TETE.replace(/varying[^;]*;( varying[^;]*;)*/, 'varying float vClair; varying vec3 vOu;')}`)
      .replace('#include <begin_vertex>', 'vec3 transformed = aLieu.xyz + tourner(aTour, position * aTaille.xyz * 0.62); vOu = position * aFibre.x * 2.0 + aLieu.w; vClair = clamp(0.30 + aTaille.w * 1.1, 0.0, 1.0);');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying float vClair; varying vec3 vOu;')
      .replace('void main() {', 'void main() { if (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 0.7 + 0.15 * (sin(vOu.x * 3.1) + sin(vOu.y * 2.7 + vOu.z)) + 0.15 < vClair) discard;');
  };
  objet.customDepthMaterial = o; scene.add(objet);

  const F = Array.from({ length: NOMBRE }, () => ({ vif: false, pose: false, touffe: false, age: 0, vie: 1, ne: 0, x: 0, y: 0, z: 0, vx: 0, vy: 0, vz: 0, r0: 1, large: 1, plat: 1, etire: 0, frein: 2, chute: 0, dense: 3, kraft: 0, graine: 0, sol: 0, loin: 0, q: new THREE.Quaternion() }));
  const ordre = new Int32Array(NOMBRE); let vivants = 0, temps = 0, naissances = 0, pires = 0;
  const X = new THREE.Vector3(1, 0, 0), V = new THREE.Vector3(), Q = new THREE.Quaternion(), P3 = [0, 0, 0], V3 = [0, 0, 0], S3 = [0, 0, 0];

  function place(touffe) {
    let libre = null, vieux = null, touffes = 0, aine = null;
    for (const f of F) {
      if (!f.vif) { libre ??= f; continue; }
      if (f.touffe) { touffes++; if (!aine || f.ne < aine.ne) aine = f; } else if (!vieux || f.age / f.vie > vieux.age / vieux.vie) vieux = f;
    }
    if (touffe && touffes >= POSEES) return aine;
    return libre ?? (vieux && vieux.age / vieux.vie > 0.6 ? vieux : touffe ? aine : null);   // jamais une ouate fraîche retirée en plein vol
  }
  function naitre(x, y, z, vx, vy, vz, r0, vie, kraft, { touffe = false, large = 1, frein = 2.2, chute = 0.25, dense = 1 } = {}) {
    const f = place(touffe); if (!f) return;
    f.vif = true; f.pose = false; f.touffe = touffe; f.age = 0; f.vie = vie; f.ne = ++naissances; f.x = x; f.y = y; f.z = z; f.vx = vx; f.vy = vy; f.vz = vz; f.r0 = r0; f.large = large; f.plat = 1; f.etire = 0;
    f.frein = frein; f.chute = chute; f.dense = dense * 4.2 / Math.sqrt(r0); f.kraft = kraft; f.graine = r() * 7; f.sol = sol(x, z);
    V.set(vx, vy, vz); if (V.lengthSq() < 1e-6) V.set(r() - 0.5, 0.2, r() - 0.5); f.q.setFromUnitVectors(X, V.normalize()); Q.setFromAxisAngle(X, r() * 6.28); f.q.multiply(Q); if (touffe) { f.etire = r.entre(0.1, 0.7); f.plat = r.entre(0.6, 1); }
  }

  /* ---------- Ce qui s'est passé : réuni par lieu, puis étalé sur les images ---------- */
  const A = Array.from({ length: ATTENTES }, () => ({ n: 0, x: 0, y: 0, z: 0, nx: 0, ny: 0, nz: 0, v: 0, r: 0, kraft: 0, poids: 0 }));
  // Un pied : là où un tas se forme. `plein` retient ce qui vient de partir, pour qu'un écroulement entier reste une couronne et non un mur.
  const R = Array.from({ length: PIEDS }, () => ({ vu: -99, x: 0, z: 0, n: 0, e: 0, plein: 0, h: 0, grand: -99, tour: 0 }));
  const estKraft = mat => mat === 'carton' || mat === 'ondule' ? 0.62 : mat === 'soie' || mat === 'papier' ? 0.08 : 0.25;
  function attendre(p, nx, ny, nz, v, rayon, dose, kraft) {
    let c = null, vide = null;
    for (const a of A) { if (a.poids <= 0) { vide ??= a; continue; } const dx = a.x - p[0], dy = a.y - p[1], dz = a.z - p[2]; if (dx * dx + dy * dy + dz * dz < 2.6) { c = a; break; } }
    if (!c) { if (!vide) return; c = vide; c.n = c.poids = 0; c.x = p[0]; c.y = p[1]; c.z = p[2]; c.nx = nx; c.ny = ny; c.nz = nz; c.v = v; c.r = rayon; c.kraft = kraft; }
    const k = dose / (c.poids + dose); c.nx += (nx - c.nx) * k; c.ny += (ny - c.ny) * k; c.nz += (nz - c.nz) * k; c.kraft += (kraft - c.kraft) * k; c.v = Math.max(c.v, v); c.r = Math.max(c.r, rayon); c.poids += dose; c.n = Math.min(20, c.n + dose);
  }
  const quitter = [
    bus.sur('impact', ({ p, dir = [0, -1, 0], rayon = 1, energie = 10 }) => {
      // La ouate ressort par où le coup est entré.
      const R0 = 0.35 + 0.17 * Math.sqrt(energie); attendre(p, -dir[0], -dir[1] + 0.25, -dir[2], 7 + 1.0 * Math.sqrt(energie), Math.min(R0, 0.6 * rayon + 0.5), 2 + energie * 0.11, 0.3);
    }),
    bus.sur('rupture', ({ p, n = [0, 1, 0], aire = 1, vitesse = 3, matiere }) => {
      const v = allure(vitesse), dose = Math.min(2, 0.1 + aire * (0.16 + v * 0.02)); attendre(p, n[0], n[1], n[2], 6 + Math.min(v, 14) * 0.5, 0.45 + 0.25 * Math.sqrt(Math.min(aire, 9)), dose, estKraft(matiere));
    }),
    bus.sur('chute', ({ p, masse = 1, vitesse = 0, energie, matiere }) => {
      const e = energie ?? 0.5 * masse * allure(vitesse) ** 2; if (e < 30) return;
      if (p[1] - sol(p[0], p[2]) < 2.5) { if (e > 60) pied(p, e); return; }
      attendre(p, 0, 0.5, 0, 3 + Math.min(5, Math.cbrt(e) * 0.4), Math.min(1.1, 0.3 + 0.07 * Math.cbrt(e)), Math.min(1, Math.sqrt(e / 700)), estKraft(matiere) * 0.7);
    }),
    bus.sur('effondrement', ({ p, hauteur = 8 }) => { const a = trouver(p, 7); a.h = hauteur; a.grand = temps; }),
    bus.sur('remise', () => vider()),
  ];

  function trouver(p, rayon) {
    let a = null, vieux = R[0];
    for (const b of R) { if (temps - b.vu < 10 && Math.hypot(b.x - p[0], b.z - p[2]) < rayon) a ??= b; if (b.vu < vieux.vu) vieux = b; }
    if (!a) { a = vieux; a.x = p[0]; a.z = p[2]; a.n = a.e = a.plein = a.h = 0; a.grand = -99; a.tour = r() * 6.28; }
    a.vu = temps; return a;
  }
  /** Ce qui s'écrase chasse l'air sous lui : la ouate part du point touché, vers le dehors du tas. */
  function pied(p, e) {
    const a = trouver(p, 7), k = Math.cbrt(e), large = temps - a.grand < 12 ? 1 + Math.min(a.h, 30) * 0.02 : 1, place = Math.max(0, 1 - a.plein / 20); let n = Math.min(6, 0.35 + k * 0.28) * place * large; a.x += (p[0] - a.x) * 0.06; a.z += (p[2] - a.z) * 0.06;
    while (n > 0) {
      if (r() > n) return; n--; a.plein++; a.tour += 2.39996;
      let dx = p[0] - a.x, dz = p[2] - a.z; const d = Math.hypot(dx, dz), m = Math.min(1, d / 3); dx = dx / (d || 1) * m + Math.cos(a.tour) * (1.15 - m); dz = dz / (d || 1) * m + Math.sin(a.tour) * (1.15 - m); const l = 1 / (Math.hypot(dx, dz) || 1); dx *= l; dz *= l;
      const v = (3 + k * 0.55) * r.entre(0.7, 1.25), t = Math.min(1.75, 0.42 + k * 0.075) * large * (0.6 + 0.75 * r() * r()), kraft = r() < 0.4 ? r.entre(0.45, 0.85) : r.entre(0.05, 0.3), y = sol(p[0], p[2]), genre = r();
      if (genre < 0.16) naitre(p[0], y + 0.4, p[2], dx * v * 0.8, v * 0.5, dz * v * 0.8, r.entre(0.3, 0.7), 1, kraft * 0.5, { touffe: true, frein: 1.1, chute: 2.2 });
      else if (genre < 0.34) naitre(p[0], y + t * 0.5, p[2], dx * v * 0.3, v * r.entre(0.35, 0.6), dz * v * 0.3, t * 0.9, r.entre(1.7, 2.5), kraft, { frein: 2.1, dense: 0.9 });
      else naitre(p[0] + dx * 0.5, y + t * 0.35, p[2] + dz * 0.5, dx * v, v * 0.06, dz * v, t, r.entre(1.8, 2.8), kraft, { large: r.entre(1.3, 2.1), frein: 1.5, chute: 0.1 });
    }
  }
  /** Le coup est souvent au coeur de l'immeuble : il faut assez d'élan, surtout de côté, pour que la ouate sorte par les façades. */
  function jaillir(a) {
    const u1 = r(), k = 0.62 + 0.75 * u1 * u1, l = 1.25, v = a.v * r.entre(0.55, 1.35), rd = a.r * k;
    const dx = a.nx + r.entre(-l, l), dy = a.ny + r.entre(-l, l) * 0.8 + 0.1, dz = a.nz + r.entre(-l, l), n = 1 / (Math.hypot(dx, dy, dz) || 1);
    const touffe = r() < 0.16;
    if (touffe) naitre(a.x, a.y, a.z, dx * n * v, dy * n * v + 1, dz * n * v, Math.min(0.65, 0.22 + rd * 0.4), 1, a.kraft * 0.5, { touffe, frein: 1.0, chute: 2.2 });
    else naitre(a.x + dx * n * rd * 0.4, a.y + dy * n * rd * 0.4, a.z + dz * n * rd * 0.4, dx * n * v, dy * n * v, dz * n * v, rd, r.entre(1.9, 3.2) + Math.min(rd, 2) * 0.3, Math.min(1, a.kraft * r.entre(0.3, 1.5)), { frein: r.entre(1.7, 2.6) });
  }

  /* ---------- Lumière : celle du ciel de la scène, relue à chaque image ---------- */
  let soleil = null, voute = null, cherche = 0; const dir = new THREE.Vector3();
  function eclairer(dt) {
    cherche -= dt;
    if (cherche <= 0 || (soleil && !soleil.parent)) { cherche = soleil ? 5 : 0.5; soleil = voute = null; scene.traverse(x => { if (x.isDirectionalLight && (!soleil || x.intensity > soleil.intensity)) soleil = x; else if (x.isHemisphereLight) voute = x; }); }
    if (soleil) { soleil.updateMatrixWorld(); dir.setFromMatrixPosition(soleil.matrixWorld); V.setFromMatrixPosition(soleil.target.matrixWorld); u.uSoleil.value.copy(dir.sub(V).lengthSq() > 1e-6 ? dir.normalize() : u.uSoleil.value); u.uLumiere.value.copy(soleil.color).multiplyScalar(soleil.intensity); }
    if (voute) { u.uCiel.value.copy(voute.color).multiplyScalar(voute.intensity); u.uTerre.value.copy(voute.groundColor).multiplyScalar(voute.intensity); }
  }

  function bouger(f, dt) {
    f.age += dt;
    if (f.pose) { f.plat += (0.62 - f.plat) * Math.min(1, dt * 5); return; }
    const air = Math.exp(-f.frein * dt); let ax = 0, ay = -f.chute * f.frein, az = 0;
    if (monde?.air) { P3[0] = f.x; P3[1] = f.y; P3[2] = f.z; V3[0] = f.vx; V3[1] = f.vy; V3[2] = f.vz; S3[0] = S3[1] = S3[2] = 0; monde.air(P3, V3, S3); ax += S3[0]; ay += S3[1]; az += S3[2]; }
    const W = monde?.vent ?? CALME;
    f.vx = W[0] + (f.vx - W[0]) * air + ax * dt; f.vy = W[1] + (f.vy - W[1]) * air + ay * dt; f.vz = W[2] + (f.vz - W[2]) * air + az * dt;
    f.x += f.vx * dt; f.y += f.vy * dt; f.z += f.vz * dt; f.sol = sol(f.x, f.z);
    const v = Math.hypot(f.vx, f.vy, f.vz); f.etire = f.touffe ? f.etire : Math.min(0.9, f.etire + v * dt / (f.r0 * 3.2));
    const bas = f.sol + f.r0 * (f.touffe ? 0.4 : 0.3);
    if (f.y < bas) { f.y = bas; f.vy = Math.max(0, f.vy); if (f.touffe) { f.vx *= 0.8; f.vz *= 0.8; if (v < 0.5 || f.age > 9) f.pose = true; } }
    if (!f.touffe && f.age >= f.vie) f.vif = false;
  }
  /** Du plus loin au plus près. L'ordre change peu d'une image à l'autre : un tri par insertion suffit. */
  function trier(camera) {
    vivants = 0; for (let i = 0; i < NOMBRE; i++) { const k = ordreGarde[i]; if (F[k].vif) ordre[vivants++] = k; }
    let n = vivants; for (let i = 0; i < NOMBRE; i++) if (!F[ordreGarde[i]].vif) ordre[n++] = ordreGarde[i];
    const e = camera?.matrixWorld.elements;
    for (let i = 0; i < vivants; i++) { const f = F[ordre[i]]; f.loin = e ? (f.x - e[12]) ** 2 + (f.y - e[13]) ** 2 + (f.z - e[14]) ** 2 : 0; }
    for (let i = 1; i < vivants; i++) { const k = ordre[i], d = F[k].loin; let j = i - 1; while (j >= 0 && F[ordre[j]].loin < d) { ordre[j + 1] = ordre[j]; j--; } ordre[j + 1] = k; }
    ordreGarde.set(ordre);
    if (e) u.uPixel.value = camera.projectionMatrix.elements[5] * (contexte.rendu?.domElement.height ?? 900) / 2;
    let charge = 0; const ecran = ((contexte.rendu?.domElement.height ?? 900) ** 2) * 1.6;
    for (let i = 0, o = 0; i < vivants; i++, o += 4) {
      const f = F[ordre[i]], a = f.touffe ? 1 : f.age / f.vie, gonfle = f.touffe ? 1 : 0.42 + 0.58 * (1 - Math.exp(-f.age * 7)) + 0.30 * a, l = f.r0 * gonfle, e1 = 1 + f.etire, fin = 1 / Math.sqrt(1 + 0.45 * f.etire);
      aLieu.array[o] = f.x; aLieu.array[o + 1] = f.y; aLieu.array[o + 2] = f.z; aLieu.array[o + 3] = f.graine;
      aTour.array[o] = f.q.x; aTour.array[o + 1] = f.q.y; aTour.array[o + 2] = f.q.z; aTour.array[o + 3] = f.q.w;
      aTaille.array[o] = l * (f.large > 1 ? 1 + f.etire * 0.35 : e1); aTaille.array[o + 1] = l * fin * f.plat; aTaille.array[o + 2] = l * fin * f.large * (f.large > 1 ? 1 + 0.5 * f.etire : 1);
      // Les trous gagnent, ils ne pâlissent pas : un seuil monte dans le bruit.
      aTaille.array[o + 3] = f.touffe ? 0.05 : 0.06 * a + 0.95 * lisse(0.3, 1, a);
      aFibre.array[o] = f.r0; aFibre.array[o + 1] = f.dense * (f.touffe ? 1.5 : 1 - 0.55 * a); aFibre.array[o + 2] = f.kraft; aFibre.array[o + 3] = f.sol;
      const vu = l * u.uPixel.value / Math.sqrt(f.loin + 0.25); charge += Math.min(3.14 * vu * vu, ecran) * Math.min(24, 8 + vu * 0.1);
    }
    // L'oeil dans le nuage : moins de pas par rayon, pour que le pire instant reste borné.
    u.uPas.value = Math.min(1, PAS_MAX / Math.max(charge, 1));
    g.instanceCount = vivants; objet.visible = vivants > 0; for (const a of voies) { a.clearUpdateRanges(); a.addUpdateRange(0, vivants * 4); a.needsUpdate = true; }
  }
  const voies = [aLieu, aTour, aTaille, aFibre], ordreGarde = Int32Array.from({ length: NOMBRE }, (_, i) => i);

  function avancer(dt, t) {
    temps = t ?? temps + dt; let reste = PAR_IMAGE;
    for (const a of R) a.plein *= Math.exp(-dt / 1.6);
    for (const a of A) {
      if (a.poids <= 0) continue;
      while (a.n >= 1 && reste > 0) { jaillir(a); a.n--; reste--; }
      if (a.n < 1) { if (a.n > 0 && reste > 0 && r() < a.n) { jaillir(a); reste--; } a.n = a.poids = 0; }
    }
    for (const f of F) if (f.vif) bouger(f, dt);
    eclairer(dt); trier(contexte.camera); pires = Math.max(pires, vivants);
  }
  function vider() { for (const f of F) f.vif = false; for (const a of A) a.n = a.poids = 0; for (const a of R) a.vu = a.grand = -99; vivants = 0; g.instanceCount = 0; objet.visible = false; }
  vider();
  return { avancer, vider, trier, objet, etat: () => ({ vivants, nes: naissances, pires, touffes: F.filter(f => f.vif && f.touffe).length }),
    liberer() { quitter.forEach(f => f()); scene.remove(objet); g.dispose(); m.dispose(); o.dispose(); u.uFibres.value.dispose(); } };
}
