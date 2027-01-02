import * as T from 'three';
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js';
import * as REEL from './nuanceurs.js';
import * as TRAIT from './trait.js';
import { deplier } from './pli.js';
// Dans Ricochet, l'application choisit le rendu, garde ses propres boutons et reçoit l'état de la scène.
const Q = new URLSearchParams(location.search), app = window.webkit?.messageHandlers?.ricochet;
if (Q.has('rendu')) document.documentElement.dataset.rendu = Q.get('rendu');
const auTrait = document.documentElement.dataset.rendu === 'trait', N = auTrait ? { ...REEL, ...TRAIT } : REEL;
const nb = (k, d) => Q.has(k) ? +Q.get(k) : d, fige = Q.has('fige');
const mot = document.getElementById('mot'), toile = document.getElementById('vue');
const pause = () => new Promise(r => setTimeout(r, 0));

// ---------- bruits qui se répètent sans couture ----------
let graine = 7; const alea = () => { graine = (graine * 16807) % 2147483647; return graine / 2147483647; };
const doux = t => t * t * t * (t * (t * 6 - 15) + 10);
function nappe(n, cel, oct) { const v = new Float32Array(n * n); let a = 1;
  for (let o = 0; o < oct; o++, a *= .52, cel *= 2) { const g = Float32Array.from({ length: cel * cel }, alea);
    for (let y = 0; y < n; y++) { const fy = y / n * cel, j = fy | 0, v_ = doux(fy - j), J = (j + 1) % cel;
      for (let x = 0; x < n; x++) { const fx = x / n * cel, i = fx | 0, u = doux(fx - i), I = (i + 1) % cel;
        v[y * n + x] += a * ((g[j * cel + i] * (1 - u) + g[j * cel + I] * u) * (1 - v_) + (g[J * cel + i] * (1 - u) + g[J * cel + I] * u) * v_); } } }
  return egaliser(v); }
function egaliser(v) { let m = 0, s = 0; for (const x of v) m += x; m /= v.length; for (const x of v) s += (x - m) ** 2; s = Math.sqrt(s / v.length);
  for (let i = 0; i < v.length; i++) v[i] = Math.min(1, Math.max(0, .5 + (v[i] - m) / s * .17)); return v; }
function bruit2() { const n = 512, a = nappe(n, 8, 5), b = nappe(n, 11, 5), d = new Uint16Array(n * n * 4), h = T.DataUtils.toHalfFloat;
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) { const i = y * n + x, g = 9;
    d[i * 4] = h(a[i]); d[i * 4 + 1] = h(b[i]); d[i * 4 + 2] = h(.5 + g * (a[y * n + (x + 1) % n] - a[y * n + (x + n - 1) % n])); d[i * 4 + 3] = h(.5 + g * (a[((y + 1) % n) * n + x] - a[((y + n - 1) % n) * n + x])); }
  const t = new T.DataTexture(d, n, n, T.RGBAFormat, T.HalfFloatType); t.wrapS = t.wrapT = T.RepeatWrapping; t.minFilter = T.LinearMipmapLinearFilter; t.magFilter = T.LinearFilter; t.generateMipmaps = true; t.anisotropy = 4; t.needsUpdate = true; return t; }
function bruit3() { const n = 64, d = new Uint8Array(n ** 3 * 2);
  for (let c = 0; c < 2; c++) { const v = new Float32Array(n ** 3); let a = 1;
    for (let cel = 8; cel <= 32; cel *= 2, a *= .5) { const g = Float32Array.from({ length: cel ** 3 }, alea), k = [], K = [], f = [];
      for (let i = 0; i < n; i++) { const x = i / n * cel; k[i] = x | 0; K[i] = (k[i] + 1) % cel; f[i] = doux(x - k[i]); }
      let q = 0; for (let z = 0; z < n; z++) for (let y = 0; y < n; y++) { const p = [k[z], K[z]].flatMap(Z => [k[y], K[y]].map(Y => (Z * cel + Y) * cel)), w = [(1 - f[z]) * (1 - f[y]), (1 - f[z]) * f[y], f[z] * (1 - f[y]), f[z] * f[y]];
        for (let x = 0; x < n; x++, q++) for (let m = 0; m < 4; m++) v[q] += a * w[m] * (g[p[m] + k[x]] * (1 - f[x]) + g[p[m] + K[x]] * f[x]); } }
    egaliser(v); for (let i = 0; i < v.length; i++) d[i * 2 + c] = v[i] * 255; }
  const t = new T.Data3DTexture(d, n, n, n); t.format = T.RGFormat; t.wrapS = t.wrapT = t.wrapR = T.RepeatWrapping; t.minFilter = T.LinearMipmapLinearFilter; t.magFilter = T.LinearFilter; t.generateMipmaps = true; t.unpackAlignment = 1; t.needsUpdate = true; return t; }

// ---------- quatre motifs : rameau, bouquet, lierre, fleur ----------
function motifs() { const n = 256, c = document.createElement('canvas'); c.width = n * 4; c.height = n; const x = c.getContext('2d');
  const feuille = (l, w, ton) => { x.fillStyle = `rgb(${ton},${ton},${ton})`; x.beginPath(); x.moveTo(0, 0); x.quadraticCurveTo(w, -l * .45, 0, -l); x.quadraticCurveTo(-w, -l * .45, 0, 0); x.fill(); x.strokeStyle = `rgba(255,255,255,.22)`; x.lineWidth = 1; x.beginPath(); x.moveTo(0, 0); x.lineTo(0, -l * .9); x.stroke(); };
  const petales = (r, k, ton) => { for (let i = 0; i < k; i++) { x.save(); x.rotate(i / k * 6.283); x.fillStyle = `rgb(${ton},${ton},${ton})`; x.beginPath(); x.ellipse(0, -r * .56, r * .37, r * .5, 0, 0, 7); x.fill(); x.restore(); } x.fillStyle = 'rgb(200,165,120)'; x.beginPath(); x.arc(0, 0, r * .16, 0, 7); x.fill(); };
  for (let i = 0; i < 44; i++) { const a = alea() * 6.283, r = Math.sqrt(alea()) * 88; x.save(); x.translate(128 + Math.cos(a) * r, 128 + Math.sin(a) * r); x.rotate(a + 1.57 + (alea() - .5) * 1.6); feuille(30 + alea() * 14, 13, 150 + alea() * 105 | 0); x.restore(); }
  for (let i = 0; i < 34; i++) { const a = alea() * 6.283, r = Math.sqrt(alea()) * 96; x.save(); x.translate(384 + Math.cos(a) * r, 128 + Math.sin(a) * r); x.rotate(alea() * 6); petales(15 + alea() * 9, 5, 185 + alea() * 70 | 0); x.restore(); }
  for (let i = 0; i < 7; i++) { const a = i / 7 * 6.283, r = 62; x.save(); x.translate(640 + Math.cos(a) * r, 128 + Math.sin(a) * r); x.rotate(a + 1.57 + (alea() - .5)); feuille(60, 40, 160 + alea() * 95 | 0); x.restore(); }
  x.save(); x.translate(896, 128); petales(104, 6, 245); x.restore();
  // étendre la couleur sous le vide, pour des bords propres
  const im = x.getImageData(0, 0, n * 4, n); for (let i = 0; i < im.data.length; i += 4) if (im.data[i + 3] < 8) im.data[i] = im.data[i + 1] = im.data[i + 2] = 190;
  const t = new T.DataTexture(new Uint8Array(im.data.buffer), n * 4, n); t.minFilter = T.LinearMipmapLinearFilter; t.magFilter = T.LinearFilter; t.generateMipmaps = true; t.anisotropy = 4; t.needsUpdate = true; return t; }

const NIV = 4.65;
const lire = async (u, f) => { const r = await fetch(u); if (!r.ok) throw new Error(u); return r[f](); };
// Les deux gros fichiers disent leur avance. La barre suit les octets reçus.
const arrivee = new Map();
const lireLourd = async u => { const r = await fetch(u); if (!r.ok) throw new Error(u); arrivee.set(u, [0, Number(r.headers.get('content-length')) || 1]);
  return (await deplier(r, { avancer: (part, recu) => { const e = arrivee.get(u); e[0] = Math.min(recu, e[1]); let a = 0, b = 0; for (const [x, y] of arrivee.values()) { a += x; b += y; } mot.style.setProperty('--part', a / b); } })).buffer; };
async function demarrer() {
  if (!fige) { mot.className = 'arrive'; mot.textContent = window.ricochetLangue.t('arrivee'); }
  const [vf, vb, fiche, plan, bin, img] = await Promise.all([auTrait ? null : lire('ville.json', 'json'), auTrait ? null : lireLourd('ville.bin'), lire('cube.json', 'json'), lire('naissance.json', 'json'), lireLourd('cube.bin'), auTrait ? null : lire('ciel.webp', 'blob').then(b => createImageBitmap(b, { imageOrientation: 'flipY', colorSpaceConversion: 'none' }))]);
  const extrait = (f, d) => k => { const e = f.index[k], C = { int16: Int16Array, int8: Int8Array, uint32: Uint32Array, float32: Float32Array, uint8: Uint8Array }[e.t]; return new C(d, e.o, e.n * e.c); };
  const tab = extrait(fiche, bin), tabV = vf && extrait(vf, vb);
  const rendu = new T.WebGLRenderer({ canvas: toile, antialias: false, powerPreference: 'high-performance', preserveDrawingBuffer: fige }); rendu.autoClear = false; rendu.sortObjects = false;
  const cam = new T.PerspectiveCamera(30, 1, .4, 120);
  const ciel = new T.Texture(img); ciel.wrapS = T.RepeatWrapping; ciel.minFilter = ciel.magFilter = T.LinearFilter; ciel.generateMipmaps = false; ciel.flipY = false; ciel.needsUpdate = !auTrait;
  await pause(); const b2 = bruit2(); await pause(); const b3 = bruit3(); await pause();

  // lumière
  const sol = (auTrait ? new T.Vector3(.33, .585, .74) : new T.Vector3(-.45, .42, .79)).normalize(), oc = new T.OrthographicCamera(-11.5, 11.5, 11.5, -11.5, 1, 50); oc.position.copy(sol).multiplyScalar(25); oc.lookAt(0, 0, 0); oc.updateMatrixWorld(); oc.updateProjectionMatrix();
  const mo = new T.Matrix4().multiplyMatrices(oc.projectionMatrix, oc.matrixWorldInverse);
  const rtO = new T.WebGLRenderTarget(2048, 2048, { depthTexture: new T.DepthTexture(2048, 2048, T.UnsignedIntType) }); rtO.depthTexture.compareFunction = T.LessEqualCompare; rtO.depthTexture.minFilter = rtO.depthTexture.magFilter = T.LinearFilter;

  // la construction : piles de blocs bruts, puis palais, terre, arbres, eau
  const TC = N.TC, FIN = 9.4, FINI = 1e3, passeT = r => TC + 1.75 + r / plan.rangs * 2.9, rubT = plan.rubans.map(r => new T.Vector2(passeT(r), .55)), nR = rubT.length / 2;
  const chocT = fiche.chocs.map(c => { let m = 1e9, t = 0, d = 0; fiche.rubans.forEach((r, i) => { d += r.n; const z = tab('rubans').subarray((d - 1) * 11, (d - 1) * 11 + 3), e = Math.hypot(z[0] - c[0], z[1] - c[1], z[2] - c[2]); if (e < m) { m = e; t = rubT[i].x + rubT[i].y; } }); return t; });
  const pieds = [[-3.35, 4.7, -3.3, 1.0], [3.75, 4.7, -3.7, 1.35], [-3.9, 4.7, 3.55, 1.5], [4.05, 4.7, 4.0, 1.7], [3.5, -4.7, 3.45, 1.0], [-3.6, -4.7, 3.7, 1.3], [3.7, -4.7, -3.6, 1.3], [-3.6, -4.7, -3.6, 1.1], ...plan.arbres.map((a, i) => [...a, 1.6 + (i % 7) * .08])];
  const arbreDe = (x, y, z) => { let m = 1e9, k = 0; const bout = Math.abs(y) > 4.45 && Math.max(Math.abs(x), Math.abs(z)) < 6.4; pieds.forEach((p, i) => { if ((i < 8) !== bout || i < 8 && p[1] * y < 0) return; const e = Math.hypot(x - p[0], (y - p[1]) * (i < 8 ? .3 : 1), z - p[2]); if (e < m) { m = e; k = i; } }); return k; };
  const eclot = (x, y, z, plus) => { const p = pieds[arbreDe(x, y, z)]; return TC + p[3] + Math.hypot(x - p[0], y - p[1], z - p[2]) / 3.6 + plus; };
  const u = { uNe: { value: fige ? FINI : 0 }, uRubT: { value: rubT }, uImpT: { value: chocT }, uSoleil: { value: sol }, uCSoleil: { value: auTrait ? new T.Vector3(3.25, 2.72, 2.12) : new T.Vector3(4.5, 1.92, .50) }, uOeil: { value: cam.position }, uTemps: { value: nb('t', 20) }, uOmbre: { value: rtO.depthTexture }, uMatOmbre: { value: mo }, uProjOmbre: { value: mo }, uB2: { value: b2 }, uB3: { value: b3 }, uCiel: { value: auTrait ? null : ciel }, uNuit: { value: nb('nuit', 0) },
    uImp: { value: fiche.chocs.map(c => new T.Vector4(c[0], c[1], c[2], c[6])) }, uImpN: { value: fiche.chocs.map(c => new T.Vector3(c[3], c[4], c[5])) }, uVP: { value: new T.Matrix4() }, uInv: { value: new T.Matrix4() }, uTaille: { value: new T.Vector2() }, uPlans: { value: new T.Vector2(.4, 120) }, uAvant: { value: new T.Vector3() }, uOpaque: { value: null }, uProf: { value: null }, uFeuilles: { value: motifs() } };
  const oc3 = new T.Data3DTexture((tabV || tab)('recoins'), 128, 128, 128); oc3.format = T.RGFormat; oc3.minFilter = oc3.magFilter = T.LinearFilter; oc3.unpackAlignment = 1; oc3.needsUpdate = true; u.uRecoins = { value: oc3 };
  const mat = (v, f, o = {}, plus = {}) => new T.RawShaderMaterial({ glslVersion: T.GLSL3, vertexShader: v, fragmentShader: f, uniforms: { ...u, ...plus }, ...o });
  const at = (a, n, norm = false) => new T.BufferAttribute(a, n, norm), ia = (a, n) => new T.InstancedBufferAttribute(a, n);
  const pose = (sc, g, m, ordre = 0) => { const o = new T.Mesh(g, m); o.frustumCulled = false; o.renderOrder = ordre; sc.add(o); return o; };
  const plein = new T.BufferGeometry(); plein.setAttribute('position', at(new Float32Array([-1, -1, 0, 3, -1, 0, -1, 3, 0]), 3));

  // décor
  const opaque = new T.Scene(), eau = new T.Scene(), ombres = new T.Scene();
  pose(opaque, plein, auTrait ? mat(N.fondV, N.fondF, { depthTest: false, depthWrite: false }) : mat(N.cielV, N.cielF, { depthTest: false, depthWrite: false }), -9);
  { const n0 = fiche.index.palais_p.n, G = 6, nB = G ** 3, n = n0 + nB * 24, pP = new Int16Array(n * 4), pN = new Int8Array(n * 4), C = new Float32Array(n * 4), D = new Float32Array(n * 4), I0 = tab('palais_i'), I = new Uint32Array(I0.length + nB * 36);
    pP.set(tab('palais_p')); pN.set(tab('palais_n')); I.set(I0); let o = 0;
    for (const [nb_, x, y, z, a, b, c, w, grand] of plan.pieces) { const mur = grand > 8.5 && w === 0, t = mur && grand > 8.9 ? TC : Math.max(1.45 + (y + 4.4) / 8.8 * 1.9, grand > 8 ? TC : 0) + .15 + w * .55 + alea() * .4, l = 1.1 + alea() * .9;
      for (let i = 0; i < nb_; i++, o++) { C.set([x, y, z, t], o * 4); D.set([a * l, b * l, c * l, t === TC ? -1 : 0], o * 4); } }
    let q = I0.length; const lx = 9 / G, ly = 8.84 / G, faces = [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]];
    for (let i = 0; i < G; i++) for (let k = 0; k < G; k++) { const col = alea() * .95 + .1 * Math.hypot(i - 2.5, k - 2.5); for (let j = 0; j < G; j++) { const c = [(i + .5) * lx - 4.5, (j + .5) * ly - 4.42, (k + .5) * lx - 4.5], t = .1 + j * .27 + Math.min(1.1, col) + alea() * .06;
      for (const f of faces) { const a = f[0] ? [0, 1, 0] : [1, 0, 0], b = [f[1] * a[2] - f[2] * a[1], f[2] * a[0] - f[0] * a[2], f[0] * a[1] - f[1] * a[0]], h = [lx / 2 - .004, ly / 2 - .004, lx / 2 - .004];
        for (const [s1, s2] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) { const v_ = [0, 1, 2].map(m => c[m] + h[m] * (f[m] + a[m] * s1 + b[m] * s2)); pP.set([...v_.map(x => Math.round(x / 9 * 32767)), 0], o * 4); pN.set([...f.map(x => x * 127), 0], o * 4); C.set([...c, t], o * 4); D.set([0, 2.1, 0, TC], o * 4); o++; }
        I.set([o - 4, o - 3, o - 2, o - 4, o - 2, o - 1], q); q += 6; } } }
    const g = new T.BufferGeometry(); g.setAttribute('aP', at(pP, 4, true)); g.setAttribute('aN', at(pN, 4, true)); g.setAttribute('aC', at(C, 4)); g.setAttribute('aW', at(D, 4)); g.setIndex(at(I, 1)); pose(opaque, g, mat(N.palaisV, N.palaisF)); pose(ombres, g, mat(N.palaisO, N.ombreF, { side: T.DoubleSide })); }
  if (tabV) {      // la ville : maisons bloc par bloc, puis la niche et sa statue
    const B = tabV('blocs'), n = B.length / 11, O = new Float32Array(n * 3), S = new Float32Array(n * 3), F = new Float32Array(n * 4), D = new Float32Array(n), Z = new Float32Array(n);
    for (let i = 0; i < n; i++) { const b = B.subarray(i * 11, i * 11 + 11); O.set(b.subarray(0, 3), i * 3); S.set(b.subarray(3, 6), i * 3); F.set(b.subarray(6, 10), i * 4); D[i] = b[10]; Z[i] = TC + .7 + (b[1] + 4.4) / 8.8 * 1.3 + b[10] * 1.5 + b[9] * .45; }
    const P = [], M = [], I = []; for (const [f, a, c] of [[[1, 0, 0], [0, 1, 0], [0, 0, 1]], [[-1, 0, 0], [0, -1, 0], [0, 0, 1]], [[0, 1, 0], [-1, 0, 0], [0, 0, 1]], [[0, -1, 0], [1, 0, 0], [0, 0, 1]], [[0, 0, 1], [1, 0, 0], [0, 1, 0]]]) { const o = P.length / 3; for (const [s, t] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) { const v = [0, 1, 2].map(k => f[k] + a[k] * s + c[k] * t); P.push(v[0], v[1], (v[2] + 1) / 2); M.push(...f); } I.push(o, o + 1, o + 2, o, o + 2, o + 3); }
    const g = new T.InstancedBufferGeometry(); g.setAttribute('position', at(new Float32Array(P), 3)); g.setAttribute('aM', at(new Float32Array(M), 3)); g.setIndex(I); for (const [k, a, c] of [['aO', O, 3], ['aS', S, 3], ['aF', F, 4], ['aD', D, 1], ['aT', Z, 1]]) g.setAttribute(k, ia(a, c)); g.instanceCount = n;
    pose(opaque, g, mat(N.villeV, N.villeF)); pose(ombres, g, mat(N.villeO, N.ombreF, { side: T.DoubleSide }));
    const h = new T.BufferGeometry(), m = tabV('grand_p').length / 4, C = new Float32Array(m * 4), W = new Float32Array(m * 4); let o = 0; for (const [k, x, y, z, t] of vf.pieces) for (let i = 0; i < k; i++, o++) { C.set([x, y, z, TC + t], o * 4); W.set([0, k > 9000 ? -1.2 : 0, k > 9000 ? 0 : Math.sign(z) * 1.6, 0], o * 4); }
    h.setAttribute('aP', at(tabV('grand_p'), 4, true)); h.setAttribute('aN', at(tabV('grand_n'), 4, true)); h.setAttribute('aC', at(C, 4)); h.setAttribute('aW', at(W, 4)); h.setIndex(at(tabV('grand_i'), 1)); pose(opaque, h, mat(N.palaisV, N.palaisF)); pose(ombres, h, mat(N.palaisO, N.ombreF, { side: T.DoubleSide }));
    const Fe = new T.InstancedInterleavedBuffer(tabV('feuilles'), 10), nF = Fe.count, a = new T.InstancedBufferGeometry(); a.setAttribute('position', at(new Float32Array([-.5, -.5, 0, .5, -.5, 0, .5, .5, 0, -.5, .5, 0]), 3)); a.setIndex([0, 1, 2, 0, 2, 3]);
    for (const [k, c, d] of [['aO', 3, 0], ['aN', 3, 3], ['aD', 4, 6]]) a.setAttribute(k, new T.InterleavedBufferAttribute(Fe, c, d)); a.setAttribute('aT', ia(Float32Array.from({ length: nF }, (_, i) => TC + 2.1 + (Fe.array[i * 10 + 1] + 4.4) / 8.8 * 1.1 + Fe.array[i * 10 + 8] * .5), 1)); a.instanceCount = nF;
    pose(opaque, a, mat(N.feuilleV, N.feuilleF, { side: T.DoubleSide, alphaToCoverage: true }, { uEnOmbre: { value: 0 } })); pose(ombres, a, mat(N.feuilleV, N.feuilleOmbreF, { side: T.DoubleSide }, { uEnOmbre: { value: 1 } })); }
  for (const [k, f] of [['roche', N.rocheF], ['bois', N.boisF]]) { const g = new T.BufferGeometry(), p = tab(k + '_p'); g.setAttribute('aP', at(p, 4, true)); g.setAttribute('aN', at(tab(k + '_n'), 4, true)); g.setIndex(at(tab(k + '_i'), 1));
    if (k === 'bois') { const n = p.length / 4, C = new Float32Array(n * 4), e = 9 / 32767; for (let i = 0; i < n; i++) { const a = pieds[arbreDe(p[i * 4] * e, p[i * 4 + 1] * e, p[i * 4 + 2] * e)]; C.set([a[0], a[1], a[2], TC + a[3]], i * 4); } g.setAttribute('aC', at(C, 4)); }
    pose(opaque, g, mat(N[k + 'V'], f)); pose(ombres, g, mat(N[k + 'O'], k === 'bois' ? N.boisOF : N.ombreF, { side: T.DoubleSide })); }
  if (auTrait) { const H = tab('houppes'), n = H.length / 9, O = new Float32Array(n * 3), A = new Float32Array(n * 3), D = new Float32Array(n * 3); for (let i = 0; i < n; i++) { const j = i * 9; O.set(H.subarray(j, j + 3), i * 3); A.set(H.subarray(j + 3, j + 6), i * 3); D.set([H[j + 6] * 1.27, H[j + 7], H[j + 8]], i * 3); }
    const b = new T.IcosahedronGeometry(1, 11), g = new T.InstancedBufferGeometry(); g.setAttribute('position', b.getAttribute('position')); g.setAttribute('aO', ia(O, 3)); g.setAttribute('aN', ia(A, 3)); g.setAttribute('aD', ia(D, 3)); g.setAttribute('aT', ia(Float32Array.from({ length: n }, (_, i) => eclot(O[i * 3], O[i * 3 + 1], O[i * 3 + 2], alea() * .25)), 1)); g.instanceCount = n;
    pose(opaque, g, mat(N.houppeV, N.houppeF, { side: T.DoubleSide }, { uEnOmbre: { value: 0 } })); pose(ombres, g, mat(N.houppeV, N.houppeOmbreF, { side: T.DoubleSide }, { uEnOmbre: { value: 1 } })); }
  { const F = auTrait ? new Float32Array(0) : tab('feuilles'), L = tab('lierre'), W = tab('fleurs'), nF = F.length / 10, nL = L.length / 8, nW = W.length / 5, n = nF + nL + nW, O = new Float32Array(n * 3), A = new Float32Array(n * 3), D = new Float32Array(n * 4);
    for (let i = 0; i < nF; i++) { const j = i * 10; O.set([F[j], F[j + 1], F[j + 2]], i * 3); A.set([F[j + 3], F[j + 4], F[j + 5]], i * 3); D.set([F[j + 6], F[j + 7], F[j + 8], F[j + 9]], i * 4); }
    for (let i = 0; i < nL; i++) { const j = i * 8, k = nF + i; O.set([L[j], L[j + 1], L[j + 2]], k * 3); A.set([L[j + 3], L[j + 4], L[j + 5]], k * 3); D.set([.13 + .1 * L[j + 6], 2, L[j + 6], .8], k * 4); }
    for (let i = 0; i < nW; i++) { const j = i * 5, k = nF + nL + i; O.set([W[j], W[j + 1] + W[j + 4] * (.09 + .08 * W[j + 3]), W[j + 2]], k * 3); A.set([0, W[j + 4], 0], k * 3); D.set([.055 + .04 * W[j + 3], 3, W[j + 3], 1], k * 4); }
    const g = new T.InstancedBufferGeometry(); g.setAttribute('position', at(new Float32Array([-.5, -.5, 0, 0, -.5, 0, .5, -.5, 0, -.5, 0, 0, 0, 0, 0, .5, 0, 0, -.5, .5, 0, 0, .5, 0, .5, .5, 0]), 3)); g.setIndex([0, 1, 4, 0, 4, 3, 1, 2, 5, 1, 5, 4, 3, 4, 7, 3, 7, 6, 4, 5, 8, 4, 8, 7]);
    g.setAttribute('aO', ia(O, 3)); g.setAttribute('aN', ia(A, 3)); g.setAttribute('aD', ia(D, 4)); g.setAttribute('aT', ia(Float32Array.from({ length: n }, (_, i) => { const x = O[i * 3], y = O[i * 3 + 1], z = O[i * 3 + 2]; return i < nF ? eclot(x, y, z, D[i * 4 + 2] * .3) : i < nF + nL ? TC + 1.2 + D[i * 4 + 2] * 1.3 : TC + 1.5 + .13 * Math.hypot(x, z) + D[i * 4 + 2] * .8; }), 1)); g.instanceCount = n;
    pose(opaque, g, mat(N.feuilleV, N.feuilleF, { side: T.DoubleSide, alphaToCoverage: !auTrait }, { uEnOmbre: { value: 0 } }));
    pose(ombres, g, mat(N.feuilleV, N.feuilleOmbreF, { side: T.DoubleSide }, { uEnOmbre: { value: 1 } })); }
  if (!auTrait) { const H = tab('herbe'), n = H.length / 5, O = new Float32Array(n * 4), S = new Float32Array(n); for (let i = 0; i < n; i++) { O.set(H.subarray(i * 5, i * 5 + 4), i * 4); S[i] = H[i * 5 + 4]; }
    const P = [], I = []; for (let b = 0; b < 6; b++) { const o = P.length / 3; P.push(-1, 0, b, 1, 0, b, -.75, .5, b, .75, .5, b, 0, 1, b); I.push(o, o + 1, o + 3, o, o + 3, o + 2, o + 2, o + 3, o + 4); }
    const g = new T.InstancedBufferGeometry(); g.setAttribute('position', at(new Float32Array(P), 3)); g.setIndex(I); g.setAttribute('aO', ia(O, 4)); g.setAttribute('aS', ia(S, 1)); g.instanceCount = n; pose(opaque, g, mat(N.herbeV, N.herbeF, { side: T.DoubleSide })); }

  // eau
  const verre = { transparent: true, depthWrite: false, side: T.DoubleSide };
  { const g = new T.BufferGeometry(), e = 5.05, P = []; for (const y of [NIV, -NIV]) P.push(-e, y, -e, e, y, -e, e, y, e, -e, y, -e, e, y, e, -e, y, e); g.setAttribute('position', at(new Float32Array(P), 3)); pose(eau, g, mat(N.lacV, N.lacF, verre), 0); }
  { const g = new T.BufferGeometry(); for (const [a, k, c] of [['aP', 'nappe_p', 3], ['aN', 'nappe_n', 3], ['aL', 'nappe_l', 3], ['aU', 'nappe_u', 4]]) g.setAttribute(a, at(tab(k), c)); g.setAttribute('aT', at(Float32Array.from({ length: plan.nappes.length * 4 }, (_, i) => passeT(plan.nappes[i >> 2])), 1)); g.setIndex(at(tab('nappe_i'), 1)); pose(eau, g, mat(N.nappeV, N.nappeF, verre), 0); }
  const Z = tab('rubans'); { const P = [], No = [], La = [], U = [], G = [], Q_ = [], I = [], nr = fiche.rubans.length, tx = new Float32Array(256 * nr * 3 * 4), poids = []; let d = 0;
    fiche.rubans.forEach((r, ir) => { const col = 24, o = P.length / 3, z = (i, k) => Z[(d + i) * 11 + k], fin = z(r.n - 1, 9); r.fin = fin;
      for (let i = 0; i < r.n; i++) { const k = i / (r.n - 1), e = r.larg / 2 * (1 + r.evase * k); for (let j = 0; j <= col; j++) { const l = (j / col - .5) * 2 * e; P.push(z(i, 0) + z(i, 6) * l, z(i, 1) + z(i, 7) * l, z(i, 2) + z(i, 8) * l); No.push(z(i, 3), z(i, 4), z(i, 5)); La.push(z(i, 6), z(i, 7), z(i, 8)); U.push(l, k, z(i, 9), e); G.push(ir * .137 + .05, z(i, 10)); Q_.push(rubT[ir].x, rubT[ir].y); } }
      for (let i = 0; i < r.n - 1; i++) for (let j = 0; j < col; j++) { const q = o + i * (col + 1) + j, w = q + col + 1; I.push(q, q + 1, w, w, q + 1, w + 1); }
      let c = 0; for (let x = 0; x < 256; x++) { const t = x / 255 * fin; while (c < r.n - 2 && z(c + 1, 9) < t) c++; const f = Math.min(1, Math.max(0, (t - z(c, 9)) / Math.max(1e-5, z(c + 1, 9) - z(c, 9)))), m = k => z(c, k) * (1 - f) + z(c + 1, k) * f;
        tx.set([m(0), m(1), m(2), m(10)], (ir * 3 * 256 + x) * 4); tx.set([m(3), m(4), m(5), 0], ((ir * 3 + 1) * 256 + x) * 4); tx.set([m(6), m(7), m(8), 0], ((ir * 3 + 2) * 256 + x) * 4); }
      for (let i = 0; i < Math.round(r.gouttes * r.n / 8); i++) poids.push(ir); d += r.n; });
    const g = new T.BufferGeometry(); g.setAttribute('aP', at(new Float32Array(P), 3)); g.setAttribute('aN', at(new Float32Array(No), 3)); g.setAttribute('aL', at(new Float32Array(La), 3)); g.setAttribute('aU', at(new Float32Array(U), 4)); g.setAttribute('aG', at(new Float32Array(G), 2)); g.setAttribute('aT', at(new Float32Array(Q_), 2)); g.setIndex(at(new Uint32Array(I), 1)); pose(eau, g, mat(N.chuteV, N.chuteF, verre), 1);
    const n = auTrait ? 5000 : 24000, A = new Float32Array(n * 4), B = new Float32Array(n * 4).map(alea), C = new Float32Array(n * 2);
    for (let i = 0; i < n; i++) { if (alea() < .68) { const r = poids[alea() * poids.length | 0]; A.set([r, alea(), 0, fiche.rubans[r].fin], i * 4); C[i * 2] = fiche.rubans[r].larg; } else A.set([alea() * 8 | 0, alea(), 1, .9 + .5 * alea()], i * 4); }
    const te = new T.DataTexture(tx, 256, nr * 3, T.RGBAFormat, T.FloatType); te.needsUpdate = true; const gg = new T.InstancedBufferGeometry(); gg.setAttribute('position', at(new Float32Array([-1, -1, 1, -1, 1, 1, -1, 1]), 2)); gg.setIndex([0, 1, 2, 0, 2, 3]); gg.setAttribute('aA', ia(A, 4)); gg.setAttribute('aB', ia(B, 4)); gg.setAttribute('aC', ia(C, 2)); gg.instanceCount = n;
    pose(eau, gg, mat(N.goutteV, N.goutteF, verre, { uTrajet: { value: te } }), 2); }

  // passes
  const passe = (f, plus) => { const s = new T.Scene(), m = mat(N.pleinV, f, { depthTest: false, depthWrite: false, blending: T.NoBlending }, plus); pose(s, plein, m); return { s, u: m.uniforms }; };
  const v = x => ({ value: x }), copie = passe(N.copieF, { uImage: v() }), brume = passe(N.brumeF, {}), melange = passe(N.melangeF, { uImage: v(), uBrume: v(), uPas: v(new T.Vector2()) }), reduire = passe(N.reduireF, { uImage: v(), uPas: v(new T.Vector2()), uSeuil: v(0) }), agrandir = passe(N.agrandirF, { uImage: v(), uFin2: v(), uPas: v(new T.Vector2()) }), encrer = auTrait && passe(N.traitF, { uImage: v(), uTrait: v(), uFin: v(1) }), final = passe(N.finalF, { uImage: v(), uHalo: v(), uExpo: v(nb('expo', auTrait ? .80 : .70)), uVoile: v(fige ? 1 : 0) });
  let R = null; const demi = { type: T.HalfFloatType, depthBuffer: false };
  function tailler(w, h) { if (R) Object.values(R).flat().forEach(r => r.dispose()); const c = (k, o = demi) => new T.WebGLRenderTarget(Math.max(2, w / k | 0), Math.max(2, h / k | 0), o);
    R = { net: c(1, { type: T.HalfFloatType, count: auTrait ? 2 : 1, samples: nb('ech', 4), depthTexture: new T.DepthTexture(w, h, T.UnsignedIntType) }), encre: c(auTrait ? 1 : 64), plat: c(1), brume: c(2), tout: c(1), bas: [2, 4, 8, 16, 32].map(k => c(k)), haut: [2, 4, 8, 16].map(k => c(k)) };
    u.uTaille.value.set(w, h); u.uOpaque.value = auTrait ? R.encre.texture : R.net.texture; u.uProf.value = R.net.depthTexture; }
  const vers = (p, r) => { rendu.setRenderTarget(r); rendu.render(p.s, cam); };

  const reg = new OrbitControls(cam, toile); Object.assign(reg, { enableDamping: true, dampingFactor: .05, enablePan: false, minDistance: 11, maxDistance: 80, minPolarAngle: .12, maxPolarAngle: 3.02, rotateSpeed: .6, autoRotate: !fige, autoRotateSpeed: .28 });
  function manipuler() {
    reg.autoRotate = false;
    mot.style.opacity = 0;
  }
  reg.addEventListener('start', manipuler);
  let ech = 1, dpr = 1, W = 0, H = 0;
  function cadrer(placer) { W = innerWidth; H = innerHeight; dpr = Math.min(devicePixelRatio || 1, 1.5); const w = Math.round(W * dpr * ech), h = Math.round(H * dpr * ech); rendu.setPixelRatio(1); rendu.setSize(w, h, false); cam.aspect = W / H; cam.updateProjectionMatrix(); tailler(w, h);
    if (placer) placerA({}); }
  function placerA(o) { const az = (o.az ?? 45) * Math.PI / 180, el = (o.el ?? 13) * Math.PI / 180, d = o.d ?? 44 * Math.max(1, .80 / cam.aspect); reg.target.set(o.cx ?? 0, o.cy ?? .8, o.cz ?? 0); cam.position.set(Math.cos(el) * Math.sin(az), Math.sin(el), Math.cos(el) * Math.cos(az)).multiplyScalar(d).add(reg.target); cam.lookAt(reg.target); if (!fige) reg.update(); }
  cadrer(true); let minuterie; addEventListener('resize', () => { clearTimeout(minuterie); minuterie = setTimeout(() => cadrer(false), 120); });

  const rayons = fiche.chocs.map(c => c[6]), ombrer = () => { rendu.setRenderTarget(rtO); rendu.clear(); rendu.render(ombres, oc); };
  const batir = t => { u.uNe.value = t; u.uImp.value.forEach((v, i) => { v.w = rayons[i] * Math.min(1, Math.max(.001, (t - chocT[i]) / .8)); }); ombrer(); };
  batir(u.uNe.value);
  function dessiner() {
    cam.updateMatrixWorld(); u.uVP.value.multiplyMatrices(cam.projectionMatrix, cam.matrixWorldInverse); u.uInv.value.copy(u.uVP.value).invert(); cam.getWorldDirection(u.uAvant.value);
    rendu.setRenderTarget(R.net); rendu.clear(); rendu.render(opaque, cam);
    if (auTrait) { encrer.u.uImage.value = R.net.textures[0]; encrer.u.uTrait.value = R.net.textures[1]; encrer.u.uFin.value = Math.max(.75, Math.min(1.8, R.net.height / 820)); vers(encrer, R.encre); copie.u.uImage.value = R.encre.texture; vers(copie, R.tout); rendu.render(eau, cam); }
    else { copie.u.uImage.value = R.net.texture; vers(copie, R.plat); rendu.render(eau, cam); vers(brume, R.brume);
    melange.u.uImage.value = R.plat.texture; melange.u.uBrume.value = R.brume.texture; melange.u.uPas.value.set(1 / R.brume.width, 1 / R.brume.height); vers(melange, R.tout); }
    let s = R.tout; R.bas.forEach((b, i) => { reduire.u.uImage.value = s.texture; reduire.u.uPas.value.set(.5 / s.width, .5 / s.height); reduire.u.uSeuil.value = i ? 0 : auTrait ? .97 : .85; vers(reduire, b); s = b; });
    for (let i = 3; i >= 0; i--) { agrandir.u.uImage.value = s.texture; agrandir.u.uFin2.value = R.bas[i].texture; agrandir.u.uPas.value.set(1 / s.width, 1 / s.height); vers(agrandir, R.haut[i]); s = R.haut[i]; }
    final.u.uImage.value = R.tout.texture; final.u.uHalo.value = s.texture; vers(final, null); }
  if (fige) { mot.remove(); window.__pret = true; window.__voir = o => { u.uTemps.value = o.t ?? 20; u.uNuit.value = o.nuit ?? 0; batir(o.ne ?? FINI); placerA(o); dessiner(); rendu.getContext().finish(); }; return; }

  mot.className = ''; mot.textContent = window.ricochetLangue.t('consigne');
  const refaire = document.getElementById('refaire'); const calme = matchMedia('(prefers-reduced-motion: reduce)').matches; if (calme) batir(FINI);
  const construire = () => { reg.autoRotate = true; batir(0); }; if (refaire) refaire.onclick = construire;
  const avancer = dt => { if (u.uNe.value >= FINI) return; const t = u.uNe.value + dt; batir(t > FIN ? FINI : t); if (t > FIN) { depuis = avant; cumul = 0; } };
  let nuit = 0; const heure = document.getElementById('heure'), passer = n => { nuit = n ? 1 : 0; document.documentElement.classList.toggle('nuit', !!nuit); if (heure) heure.textContent = nuit ? 'Jour' : 'Nuit'; }; if (heure) heure.onclick = () => passer(!nuit);
  let avant = performance.now(), cumul = 0, nbi = 0, depuis = avant; const debut = avant;
  const image = m => { if (m - avant > 1000) { depuis = m; cumul = 0; } const reel = Math.max(0, m - avant) / 1000, dt = Math.min(.05, reel); avant = m; u.uTemps.value += dt; u.uNuit.value += (nuit - u.uNuit.value) * Math.min(1, dt * 2.2); reg.update(dt); avancer(reel > .2 ? Math.min(1.5, reel) : dt);   // très lent : l’île se construit au temps réel
     // La finesse se règle avant le dessin : changer la taille de l’image l’efface.
     cumul++; if (m - depuis > 1500) { const ips = cumul * 1000 / (m - depuis); cumul = 0; depuis = m; if (document.visibilityState === 'visible' && m - debut > 3000 && u.uNe.value >= FINI) { const n = ips < 40 ? Math.max(.45, ech * .84) : ips > 57 && nbi < 3 && ech < 1 ? Math.min(1, ech * 1.1) : ech; if (Math.abs(n - ech) > .02) { if (n > ech) nbi++; ech = n; cadrer(false); } } }
     final.u.uVoile.value = Math.min(1, (m - debut) / 500); dessiner(); };
  // le pincement du pavé tactile, tel que Safari et l'application le donnent
  let pince = 0; toile.addEventListener('gesturestart', e => { e.preventDefault(); manipuler(); pince = cam.position.distanceTo(reg.target); app?.postMessage({ etat: 'geste' }); });
  toile.addEventListener('gesturechange', e => { e.preventDefault(); if (pince) cam.position.sub(reg.target).setLength(Math.min(reg.maxDistance, Math.max(reg.minDistance, pince / e.scale))).add(reg.target); });
  reg.addEventListener('start', () => app?.postMessage({ etat: 'geste' }));
  toile.addEventListener('webglcontextlost', () => app?.postMessage({ etat: 'erreur' }));
  window.__scene = { nuit: passer, construire, recentrer: () => { placerA({}); reg.autoRotate = true; }, pause: oui => { if (!oui) avant = depuis = performance.now(), cumul = 0; rendu.setAnimationLoop(oui ? null : image); } };
  rendu.setAnimationLoop(image); window.__pret = true; app?.postMessage({ etat: 'pret' });
}
demarrer().catch(e => { console.error(e); mot.className = ''; app?.postMessage({ etat: 'erreur' }); mot.textContent = window.ricochetLangue.t('panne'); });
