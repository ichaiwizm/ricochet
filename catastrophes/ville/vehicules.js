/* Le papier qui bouge : les moules dessinés en un appel chacun, et la circulation.
   moules() → { <nom>: geometrie }, dessinés dans outils/carton/vie. Lot : tous les exemplaires d'un moule.
   circulation(options) → { vehicules, avancer(dt, t), alerter(p), calmer(), boucher(x, z), vider() } : des chiffres, aucun dessin. */
import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { COULEURS } from '../socle/commun.js';
import { commune, numero } from '../style/matiere.js';

const { hypot, min, max, sin, cos, atan2, PI } = Math;
/* ---------- Dessin ---------- */
const COUCHE = ['papier', 'papier', 'tranche-ondule', 'carton', 'ondule'];   // l'ordre des modes de papier.py
export async function moules() {
  const lire = new GLTFLoader(), s = {};
  for (const f of ['vehicules', 'rue']) (await lire.loadAsync(new URL(`../formes/vie-${f}.glb`, import.meta.url).href)).scene.traverse(o => {
    if (!o.isMesh) return;
    const g = o.geometry, mode = g.attributes._teinte, couche = new Float32Array(mode.count * 2), teinte = new Float32Array(mode.count);
    for (let i = 0; i < mode.count; i++) { couche[2 * i] = numero(COUCHE[mode.getX(i)]); teinte[i] = mode.getX(i) === 1 ? 1 : 0; }
    g.setAttribute('couche', new THREE.BufferAttribute(couche, 2)); g.setAttribute('_teinte', new THREE.BufferAttribute(teinte, 1)); g.userData.plages = o.userData.plages; s[o.name] = g;   // près, loin, ombre : trois plages du même index
  });
  return s;
}
/* Par exemplaire, `geste` : angle de roue ou d'aile, écrasement 0 à 1, sorte montrée, lampe allumée. Par sommet, `_mobile` : ce qui bouge, axe, sorte. */
const TETE = `#include <common>
attribute vec4 _mobile; attribute vec4 geste;
mat2 tour(float a) { float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }
vec3 plier(vec3 p) {
  if (_mobile.x == 1.0) p.yz = _mobile.yz + tour(geste.x) * (p.yz - _mobile.yz);
  else if (_mobile.x == 2.0) p.xy = _mobile.zy + tour(geste.x * sign(_mobile.z)) * (p.xy - _mobile.zy);
  float e = geste.y;
  if (e > 0.0) { vec3 b = sin(p.zxy * 7.3 + p.yzx * 4.1 + instanceMatrix[3].x); p += b * vec3(0.10, 0.05, 0.10) * e; p.y *= 1.0 - 0.66 * e; p.xz *= 1.0 + 0.1 * e; }
  return abs(_mobile.w - geste.z) < 0.5 ? p : vec3(0.0);
}`;
const PLACE = '#include <begin_vertex>\ntransformed = plier(transformed);';
let papier, ombre;
function matieres() {
  if (papier) return;
  const base = commune({ sommets: true });
  papier = base.clone(); papier.defines = { ...base.defines }; papier.name = 'vie';
  papier.onBeforeCompile = (s, r) => {
    base.onBeforeCompile(s, r);
    s.vertexShader = s.vertexShader.replace('#include <common>', TETE + '\nattribute float _teinte;').replace('#include <begin_vertex>', PLACE)
      .replace('#include <beginnormal_vertex>', `#include <beginnormal_vertex>
if (_mobile.x == 1.0) objectNormal.yz = tour(geste.x) * objectNormal.yz; else if (_mobile.x == 2.0) objectNormal.xy = tour(geste.x * sign(_mobile.z)) * objectNormal.xy;
if (geste.y > 0.0) objectNormal = normalize(objectNormal + 0.55 * geste.y * sin(position.yzx * 9.0 + position.zxy * 5.0));`)
      .replace('#include <color_vertex>', `vColor = vec4(color.rgb * mix(vec3(1.0), instanceColor.rgb, _teinte), 1.0);
if (_mobile.x > 2.5) vColor.rgb *= abs(_mobile.x - 3.0 - geste.w) < 0.5 ? 1.7 : 0.22;`);
  };
  papier.customProgramCacheKey = () => 'carton-vie';
  ombre = new THREE.MeshDepthMaterial();
  ombre.onBeforeCompile = s => { s.vertexShader = s.vertexShader.replace('#include <common>', TETE).replace('#include <begin_vertex>', PLACE); };
  ombre.customProgramCacheKey = () => 'carton-vie-ombre';
}
const C = new THREE.Color();
/** Même matière et mêmes sommets, mais un tracé et des exemplaires à soi. */
function toile(moule, n, plage) {
  const g = new THREE.BufferGeometry(); for (const [nom, a] of Object.entries(moule.attributes)) g.setAttribute(nom, a); g.setIndex(moule.index); g.setDrawRange(plage[0], plage[1] - plage[0]);
  const geste = new THREE.InstancedBufferAttribute(new Float32Array(n * 4), 4).setUsage(THREE.DynamicDrawUsage); g.setAttribute('geste', geste);
  const m = new THREE.InstancedMesh(g, papier, n); m.instanceMatrix.setUsage(THREE.DynamicDrawUsage); m.customDepthMaterial = ombre; m.castShadow = false; m.receiveShadow = true; m.frustumCulled = false; m.count = 0;
  m.instanceColor = new THREE.InstancedBufferAttribute(new Float32Array(n * 3).fill(1), 3); return m;
}
// Enveloppe dans le repère du moule. Une roue ou une aile reste à la même
// distance de son axe pendant toute sa rotation, quelle que soit sa vitesse.
function rayonDuMoule(g) {
  const { position: p, _mobile: m } = g.attributes;
  let r = 0;
  for (let i = 0; i < p.count; i++) {
    const x = p.getX(i), y = p.getY(i), z = p.getZ(i), mobile = m.getX(i);
    if (mobile === 1) r = max(r, hypot(x, hypot(m.getY(i), m.getZ(i)) + hypot(y - m.getY(i), z - m.getZ(i))));
    else if (mobile === 2) r = max(r, hypot(z, hypot(m.getZ(i), m.getY(i)) + hypot(x - m.getZ(i), y - m.getY(i))));
    else r = max(r, hypot(x, y, z));
  }
  return r + .03;
}
function copier(source, i, cible, j) {
  const n = source.itemSize, src = source.array, dst = cible.array;
  let change = false;
  for (let k = 0, a = i * n, b = j * n; k < n; k++, a++, b++) {
    if (src[a] === dst[b]) continue;
    dst[b] = src[a]; change = true;
  }
  return change;
}
// Conserver le même ordre de dessin et les mêmes gestes (roues, ailes et feux).
// Seule la vue de la caméra est compactée. La lumière prend toujours le lot entier.
const enveloppe = new THREE.Sphere(), transformation = new THREE.Matrix4();
function retenir(source, vue, rayon, champ) {
  const geste = source.geometry.attributes.geste, mouvement = vue.geometry.attributes.geste;
  let n = 0, poses = false, couleurs = false, gestes = false;
  for (let i = 0; i < source.count; i++) {
    // Une tôle froissée sort de la forme du moule.
    if (!geste.getY(i)) {
      transformation.fromArray(source.instanceMatrix.array, i * 16);
      enveloppe.center.set(0, 0, 0); enveloppe.radius = rayon;
      if (!champ.intersectsSphere(enveloppe.applyMatrix4(transformation))) continue;
    }
    if (copier(source.instanceMatrix, i, vue.instanceMatrix, n)) poses = true;
    if (copier(source.instanceColor, i, vue.instanceColor, n)) couleurs = true;
    if (copier(geste, i, mouvement, n)) gestes = true;
    n++;
  }
  if (poses) vue.instanceMatrix.needsUpdate = true;
  if (couleurs) vue.instanceColor.needsUpdate = true;
  if (gestes) mouvement.needsUpdate = true;
  vue.count = n; vue.visible = n > 0;
}

/** Tous les exemplaires d'un moule. La toile « près » les porte tous, les proches d'abord ; la toile « loin » les porte tous, les lointains d'abord.
    Chacune n'en dessine que le début, et l'ombre les prend tous d'un coup sur la première, en forme simple. */
export class Lot {
  constructor(moule, n, { ombres = true, lointain = true } = {}) {
    matieres(); const fin = moule.index.count, [a, b, c, d] = moule.userData.plages ?? [0, fin, 0, fin], pres = toile(moule, n, [a, b]), g = pres.geometry; let k = 0;
    this.n = n; this.toiles = lointain ? [pres, toile(moule, n, moule.userData.plages ? [b, c] : [0, fin])] : [pres]; this.objet = new THREE.Group(); this.objet.add(...this.toiles); this.place = Int32Array.from({ length: n }, (_, i) => i); this.qui = this.place.slice(); this.pres = pres.count = n;
    pres.castShadow = ombres; pres.onBeforeShadow = () => { k = pres.count; pres.count = n; g.setDrawRange(c, d - c); }; pres.onAfterShadow = () => { pres.count = k; g.setDrawRange(a, b - a); };
    // Éviter un appel de dessin vide pour la caméra sans changer le nombre lu par les lumières.
    pres.onBeforeRender = () => { if (this.cadre) pres.count = 0; };
    pres.onAfterRender = () => { pres.count = this.pres; };
    this.cadre = false; this.vues = null; this.rayon = rayonDuMoule(moule);
  }
  cadrer(champ) {
    if (!champ && !this.cadre) return;
    if (!this.vues) this.vues = this.toiles.map(m => {
      const { start, count } = m.geometry.drawRange, vue = toile(m.geometry, this.n, [start, start + count]);
      // Three ordonne les moules qui partagent la matière selon le centre de leur sphère.
      // Si ce centre dépend des exemplaires visibles, deux surfaces jointes peuvent changer de priorité.
      if (m.boundingSphere === null) m.computeBoundingSphere();
      vue.boundingSphere = m.boundingSphere;
      vue.name = m.name; vue.instanceColor.setUsage(THREE.DynamicDrawUsage); this.objet.add(vue); return vue;
    });
    this.cadre = !!champ;
    for (let i = 0; i < this.toiles.length; i++) {
      const source = this.toiles[i], vue = this.vues[i];
      source.visible = !champ || source.castShadow;
      if (champ) retenir(source, vue, this.rayon, champ);
      else vue.visible = false;
    }
  }
  nommer(nom) { this.toiles.forEach((m, i) => { m.name = i ? nom + ' de loin' : nom; }); return this.objet; }
  ou(i, t) { return t ? this.n - 1 - this.place[i] : this.place[i]; }
  estPres(i) { return this.place[i] < this.pres; }
  /** L'exemplaire i passe de près à loin, ou revient : il échange sa place avec celui qui borde la limite. */
  changer(i) {
    const p = this.place[i], q = p < this.pres ? --this.pres : this.pres++, j = this.qui[q]; this.place[i] = q; this.place[j] = p; this.qui[q] = i; this.qui[p] = j;
    this.toiles.forEach((m, t) => {
      if (p !== q) for (const a of [m.instanceMatrix, m.instanceColor, m.geometry.attributes.geste]) { const s = a.itemSize, x = (t ? this.n - 1 - p : p) * s, y = (t ? this.n - 1 - q : q) * s; for (let k = 0; k < s; k++) { const v = a.array[x + k]; a.array[x + k] = a.array[y + k]; a.array[y + k] = v; } a.needsUpdate = true; }
      m.count = t ? this.n - this.pres : this.pres;
    });
  }
  teindre(i, couleur, brule = 0) { C.set(COULEURS[couleur] ?? couleur).multiplyScalar(1 - 0.85 * brule); this.toiles.forEach((m, t) => { m.setColorAt(this.ou(i, t), C); m.instanceColor.needsUpdate = true; }); }
  placer(i, matrice) { for (let t = 0; t < this.toiles.length; t++) { const m = this.toiles[t]; m.setMatrixAt(this.ou(i, t), matrice); m.instanceMatrix.needsUpdate = true; } }
  gester(i, k, x) { for (let t = 0; t < this.toiles.length; t++) { const a = this.toiles[t].geometry.attributes.geste, j = 4 * this.ou(i, t) + k; if (a.array[j] !== x) { a.array[j] = x; a.needsUpdate = true; } } }
}

/** Préparer le bon regard avant l’envoi des matrices et les relevés d’ombre. */
export function suivreLesLots(scene, objet, lots) {
  const champ = new THREE.Frustum(), projection = new THREE.Matrix4(), identite = new THREE.Matrix4();
  const reglages = { cadrer: true }, avant = scene?.onBeforeRender;
  let actif = true;
  function cadrer(rendu, s, camera) {
    avant.apply(this, arguments);
    if (!actif || !objet.visible) return;
    const vue = reglages.cadrer && camera.isPerspectiveCamera && !camera.isArrayCamera && objet.matrixWorld.equals(identite);
    if (vue) champ.setFromProjectionMatrix(projection.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse));
    for (const lot of lots) lot.cadrer(vue ? champ : null);
  }
  if (scene) scene.onBeforeRender = cadrer;
  return { reglages, fermer() {
    actif = false;
    if (scene?.onBeforeRender === cadrer) scene.onBeforeRender = avant;
    for (const lot of lots) lot.cadrer(null);
  } };
}

/* ---------- Circulation ---------- */
/** demi : moitié de la longueur. essieu : des roues au milieu. vite : m/s dans la rue. */
export const GENRES = {
  voiture: { demi: 1.13, essieu: 0.66, rayon: 0.215, vite: 4.6, masse: 25, boite: [1.06, 1.03, 2.2] },
  camionnette: { demi: 1.38, essieu: 0.84, rayon: 0.24, vite: 3.9, masse: 38, boite: [1.3, 1.67, 2.7] },
  bus: { demi: 2.38, essieu: 1.33, rayon: 0.26, vite: 3.3, masse: 80, boite: [1.36, 1.85, 4.66] },
  tram: { demi: 1.9, essieu: 0.94, rayon: 0.19, vite: 3.6, masse: 75, boite: [1.32, 1.9, 3.6] },
};
const RAME = 3.66, PAS = 0.75, CASE = 1.5;
const TEINTES = { voiture: ['rouge', 'bleu', 'turquoise', 'corail', 'vert', 'violet', 'rose', 'jaune', 'orange'], camionnette: ['bleu', 'rouge', 'vertFonce', 'orange', 'violet'], bus: ['rouge', 'vert', 'turquoise'], tram: ['jaune'] };

/** Une boucle rééchantillonnée à pas constant, avec sa hauteur : la rue ne se relit plus ensuite. */
function rail({ genre = 'voiture', points }, hauteur) {
  const n = points.length, l = [0]; for (let i = 0; i < n; i++) { const a = points[i], b = points[(i + 1) % n]; l.push(l[i] + hypot(b[0] - a[0], b[1] - a[1])); }
  const long = l[n], m = Math.round(long / PAS), P = new Float32Array(m * 3);
  for (let k = 0, i = 0; k < m; k++) { const s = k / m * long; while (l[i + 1] < s) i++; const a = points[i % n], b = points[(i + 1) % n], u = (s - l[i]) / (l[i + 1] - l[i] || 1), x = a[0] + (b[0] - a[0]) * u, z = a[1] + (b[1] - a[1]) * u; P.set([x, hauteur(x, z), z], 3 * k); }
  const lu = (s, d) => { let q = (s / long % 1 + 1) % 1 * m, i = Math.floor(q); q -= i; i %= m; const j = (i + 1) % m; for (let k = 0; k < 3; k++) d[k] = P[3 * i + k] * (1 - q) + P[3 * j + k] * q; return d; };
  return { genre, long, lu, arrets: [] };
}
const A = [0, 0, 0], B = [0, 0, 0], D = [0, 0, 0];

/** Cherche les boucles, y répartit les véhicules. Un véhicule : { genre, teinte, p, cap, pente, roulis, roue, v, libre, rame }. */
export function circulation({ chemins = [], feux = [], hauteur = () => 0, r, densite = 1 }) {
  const voies = chemins.filter(c => c.points?.length > 2).map(c => rail(c, hauteur)), vehicules = [], bouchons = new Set();
  const cle = (x, z) => Math.round(x / CASE) * 4096 + Math.round(z / CASE);
  // Un feu commande la voie qui vient vers lui, juste à sa hauteur.
  for (const c of voies) feux.forEach(([x, z, cap], i) => {
    let d = 2.8, ou = -1;
    for (let s = 0; s < c.long; s += 0.5) { c.lu(s, A); const e = hypot(A[0] - x, A[2] - z); if (e < d) { c.lu(s + 0.5, B); if ((B[0] - A[0]) * sin(cap) + (B[2] - A[2]) * cos(cap) < -0.3) { d = e; ou = s; } } }
    if (ou >= 0) c.arrets.push({ s: ou, groupe: Math.abs(sin(cap)) > 0.7 ? 1 : 0, i });
  });
  const phase = (groupe, t) => { const u = (t + groupe * 9) % 18; return u < 7.5 ? 2 : u < 9 ? 1 : 0; };   // vert, orange, rouge
  const situer = e => {
    const g = GENRES[e.genre]; e.voie.lu(e.s + g.essieu, A); e.voie.lu(e.s - g.essieu, B); const dx = A[0] - B[0], dz = A[2] - B[2];
    e.p[0] = (A[0] + B[0]) / 2; e.p[1] = (A[1] + B[1]) / 2; e.p[2] = (A[2] + B[2]) / 2; e.cap = atan2(dx, dz) + (e.retourne ? PI : 0); e.ux = dx / (2 * g.essieu); e.uz = dz / (2 * g.essieu); e.pente = Math.atan((A[1] - B[1]) / hypot(dx, dz)) * (e.retourne ? -1 : 1);
  };
  const ajouter = (genre, voie, s, plus) => { const e = { genre, voie, s, s0: s, p: [0, 0, 0], ux: 0, uz: 1, cap: 0, pente: 0, piquer: 0, roulis: 0, roue: 0, v: 0, allure: r.entre(0.86, 1.14), attente: 0, passe: 0, peur: 0, reprise: 0, libre: false, teinte: r.parmi(TEINTES[genre]), no: vehicules.length, ...plus }; situer(e); vehicules.push(e); return e; };
  const proche = (x, z, d) => vehicules.some(e => hypot(e.p[0] - x, e.p[2] - z) < d + GENRES[e.genre].demi);
  for (const c of [...voies].sort((a, b) => (b.genre === 'tram') - (a.genre === 'tram'))) {
    const tram = c.genre === 'tram', n = max(1, Math.round(c.long / (tram ? 85 : 13) * densite));
    for (let k = 0; k < n; k++) {
      const s = (k + r.entre(0.1, 0.7)) / n * c.long, genre = tram ? 'tram' : k % 7 === 3 ? 'bus' : k % 4 === 1 ? 'camionnette' : 'voiture'; c.lu(s, A);
      if (proche(A[0], A[2], tram ? 6 : GENRES[genre].demi + 1)) continue;
      const e = ajouter(genre, c, s); if (tram) { e.suite = ajouter(genre, c, s - RAME, { retourne: true, tete: e }); }
    }
  }
  /** Rien devant ? Rend la distance libre, à `loin` près. */
  function libreDevant(e, t) {
    const g = GENRES[e.genre], c = e.voie; let d = 99;
    for (const a of c.arrets) { const ecart = ((a.s - e.s - g.demi) % c.long + c.long) % c.long, f = phase(a.groupe, t); if (ecart < 7 && (f === 0 || f === 1 && ecart > 2.5) && !e.peur) d = min(d, ecart); }
    for (const loin of [0.9, 2.1, 3.3]) {
      c.lu(e.s + g.demi + loin, D); if (bouchons.size && bouchons.has(cle(D[0], D[2]))) return max(0, min(d, loin - 0.9));
      if (e.passe > 0) continue;
      for (const o of vehicules) {
        if (o === e || o === e.suite || o.parti) continue; const q = o.pose?.p ?? o.p, x = D[0] - q[0], z = D[2] - q[2], l = GENRES[o.genre].demi; if (x * x + z * z > (l + 1) ** 2) continue;
        const k = max(-l, min(l, x * o.ux + z * o.uz)); if (hypot(x - o.ux * k, z - o.uz * k) < 0.95) return max(0, min(d, loin - 0.9));
      }
    }
    return d;
  }
  let image = 0, alerte = false;
  return {
    vehicules, phase,
    avancer(dt, t) {
      image++;
      for (const e of vehicules) {
        if (e.libre || e.tete) continue; const g = GENRES[e.genre];
        if (e.reprise > 0 && !alerte) { e.reprise -= dt; if (e.reprise <= 0) e.peur = 0; }
        if (e.passe > 0) e.passe -= dt;
        if ((image + e.no) % 3 === 0 || e.devant === undefined) e.devant = e.peur < 0 || e.suite?.libre ? 0 : libreDevant(e, t);
        const voulue = min(g.vite * e.allure * (e.peur > 0 ? 2.1 : 1), e.devant * 2.2), a = max(e.peur < 0 ? -11 : -8, min(2.6 + 2 * max(0, e.peur), (voulue - e.v) * 5)), v0 = e.v;
        e.v = max(0, e.v + a * dt); if (e.v < 0.02 && voulue < 0.05) e.v = 0;
        if (e.v < 0.1 && e.devant < 0.3 && !e.peur) { e.attente += dt; if (e.attente > 6 + e.no % 5) { e.attente = 0; e.passe = 1.6; } } else if (e.v > 0.5) e.attente = 0;
        e.piquer += ((v0 - e.v) / dt * 0.012 - e.piquer) * min(1, dt * 7);      // le nez plonge au freinage
        for (const w of [e, e.suite]) if (w) { const pas = e.v * dt; w.s += pas; w.roue += pas / g.rayon * (w.retourne ? -1 : 1); if (pas) situer(w); w.v = e.v; w.roulis = e.v > 0.1 ? sin(w.s * 2.3 + w.no) * 0.012 : w.roulis * 0.9; w.piquerVu = w.retourne ? -e.piquer : e.piquer; }
      }
    },
    /** Un fléau commence en p : qui s'en éloigne accélère, qui y va freine. */
    alerter(p) { alerte = true; for (const e of vehicules) { const x = e.p[0] - p[0], z = e.p[2] - p[2], d = hypot(x, z) || 1; e.reprise = r.entre(3, 7); e.peur = d > 70 ? 0 : (x * e.ux + z * e.uz) / d > -0.25 ? 1 : -1; } },
    calmer() { alerte = false; },
    boucher(x, z) { bouchons.add(cle(x, z)); },
    vider() { bouchons.clear(); alerte = false; for (const e of vehicules) { e.s = e.s0; e.v = e.peur = e.reprise = e.attente = e.passe = e.piquer = e.roulis = 0; e.libre = e.parti = false; e.pose = null; e.devant = undefined; situer(e); } },
  };
}
