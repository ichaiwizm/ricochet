/* Le feu de papier : languettes de papier de soie, papier qui noircit et se recroqueville, cendres, fumée d'ouate.

   effets(contexte) → { avancer(dt, t), vider(), allumer(p, rayon), foyers }
   Écoute `feu {p, rayon, phase:'debut'}` (allumer) et `remise`. Dit `feu {p, rayon, phase:'vif'|'fin', nombre, source:'feu'}`
   deux fois par seconde pour tout l'incendie, et `impact` quand une pièce `explosif` a trop chauffé.
   Un foyer tient à un corps : il le suit, l'affaiblit par structure.bruler, gagne la matière voisine et meurt sans elle.
   Tout le mouvement est calculé par la puce à partir de l'heure t : rien ne dépend du nombre d'images. */
import * as THREE from 'three';
import { mergeGeometries, mergeVertices } from 'three/addons/utils/BufferGeometryUtils.js';
import { COULEURS, hasard } from '../socle/commun.js';
import { matiere } from '../style/matiere.js';

const FOYERS = 48, GERBES = 4, LANGUES = 12, BRULURES = 160, CENDRES = 320, OUATES = 96;
const VIE_OUATE = 5, VIE_CENDRE = 7, CHAUFFE = 4, TIC = 0.25;
/** Ce que fait chaque matière au feu : ardeur de la propagation, durée en secondes. Le reste ne prend pas. */
const COMBUSTIBLE = { soie: [1.7, 5], ouate: [1.5, 4], papier: [1.25, 8], froisse: [1.25, 7], carton: [1, 12], ondule: [0.8, 16] };
const VENT = [0.45, 0, 0.12];

/* ---------- Formes découpées ---------- */
/** Une languette : bande pliée sur son axe, facettes franches, pointe coupée en biais. */
function languette(r, { x = 0, pied = 0, haut = 1, large = 0.5, courbe = 0, z = 0 }) {
  const n = 7, p = [], uv = [], f = [], du = r() * 3;
  for (let i = 0; i <= n; i++) {
    const u = i / n, l = large * (i === n ? 0.02 : (0.5 + 0.75 * Math.sin(Math.PI * Math.min(1, u * 1.45 + 0.12))) * (1 - u ** 2.2)) * r.entre(0.92, 1.08);
    const cx = x + courbe * u * u + (i % 2 ? 1 : -1) * 0.035 * large * 2 * (i < n ? 1 : 0), y = pied + haut * u;
    for (const [k, c] of [[-0.5, 0], [r.entre(-0.1, 0.1), 0.16 * large], [0.5, 0]]) { p.push(cx + k * l, y + (k ? k * courbe * 0.25 : 0), z + c); uv.push(du + cx + k * l, y * 1.6); }
    if (i) { const a = 3 * i - 3; for (const k of [0, 1]) f.push(a + k, a + k + 1, a + k + 3, a + k + 1, a + k + 4, a + k + 3); }
  }
  return geo(p, uv, f);
}
function geo(p, uv, f) {
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(p, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2)); g.setIndex(f); g.computeVertexNormals();
  return g;
}
/** Trois découpes de flamme : une grande pointe et ses pointes de côté, d'une seule feuille. */
const flammes = r => [
  [{ large: 0.72, courbe: 0.1 }, { x: 0.2, pied: 0.04, haut: 0.62, large: 0.42, courbe: 0.3, z: -0.03 }, { x: -0.22, pied: 0.02, haut: 0.44, large: 0.36, courbe: -0.24, z: 0.03 }],
  [{ large: 0.66, courbe: -0.22 }, { x: 0.18, pied: 0.03, haut: 0.5, large: 0.46, courbe: 0.26, z: 0.03 }],
  [{ x: -0.1, large: 0.56, courbe: 0.2 }, { x: 0.2, pied: 0, haut: 0.74, large: 0.44, courbe: 0.06, z: 0.04 }, { x: -0.24, pied: 0.03, haut: 0.36, large: 0.3, courbe: -0.22, z: -0.03 }],
].map(l => mergeGeometries(l.map(o => languette(r, o))));
/** Feuille brûlée : position = (cosinus, sinus, rayon de 0 à 1) ; la puce lui donne sa taille et son bord. */
function feuilleBrulee() {
  const p = [0, 0, 0], uv = [0, 0], f = [], A = 26, R = [0.4, 0.68, 0.86, 1];
  R.forEach((r, j) => { for (let i = 0; i < A; i++) { const a = i / A * 2 * Math.PI; p.push(Math.cos(a), Math.sin(a), r); uv.push(r * Math.cos(a), r * Math.sin(a));
    const k = (i + 1) % A, b = 1 + j * A; if (!j) f.push(0, b + i, b + k); else f.push(b - A + i, b + i, b + k, b - A + i, b + k, b - A + k); } });
  return geo(p, uv, f);
}
/** Flocon d'ouate : une masse à lobes inégaux, pas une boule. */
function flocon(r) {
  let g = new THREE.IcosahedronGeometry(1, 5); g.deleteAttribute('uv'); g.deleteAttribute('normal'); g = mergeVertices(g, 1e-4);
  const lobes = Array.from({ length: 9 }, () => [new THREE.Vector3(r() - 0.5, r() - 0.5, r() - 0.5).normalize(), r.entre(0.15, 0.5), r.entre(3, 9)]), v = new THREE.Vector3(), q = g.attributes.position, uv = [];
  for (let i = 0; i < q.count; i++) { v.fromBufferAttribute(q, i).normalize(); let k = 0.62; for (const [d, a, s] of lobes) k += a * Math.exp(s * (v.dot(d) - 1)); v.multiplyScalar(k); q.setXYZ(i, v.x, v.y, v.z); uv.push(v.x * 0.9 + v.z * 0.6, v.y * 0.9 + v.z * 0.4); }
  g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2)); g.computeVertexNormals();
  return g;
}

/* ---------- Matières : celles du papier, plus un mouvement ---------- */
/** Ouate simple : sans dessin collé, tout son grain vient de sa position. */
const NUE = new THREE.MeshStandardMaterial({ roughness: 1 });
function adapter(nom, cle, uniformes, { tete = '', sommet, teinte = '', lueur = '', ...reglages }) {
  const base = nom ? matiere(nom) : NUE, m = base.clone(); m.defines = { ...base.defines }; Object.assign(m, { side: THREE.DoubleSide, flatShading: true }, reglages);
  m.onBeforeCompile = (s, r) => {
    base.onBeforeCompile(s, r); Object.assign(s.uniforms, uniformes);
    s.vertexShader = s.vertexShader.replace('#include <common>', `#include <common>\nuniform float uT;\n${tete}`).replace('#include <begin_vertex>', `#include <begin_vertex>\n${sommet}`);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nuniform float uT;\n${tete.replace(/attribute [^;]*;/g, '')}`)
      .replace('#include <metalnessmap_fragment>', `${teinte}\n#include <metalnessmap_fragment>`).replace('#include <emissivemap_fragment>', `#include <emissivemap_fragment>\n${lueur}`);
  };
  m.customProgramCacheKey = () => base.customProgramCacheKey() + cle;
  return m;
}
const rvb = (c, k = 1) => { const q = new THREE.Color(c).multiplyScalar(k); return `vec3(${[q.r, q.g, q.b].map(x => x.toFixed(4)).join(',')})`; };
const BRUIT = `float grain3(vec3 p){ return fract(sin(dot(p, vec3(127.1,311.7,74.7)))*43758.5453); }
float bruit3(vec3 p){ vec3 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
 return mix(mix(mix(grain3(i),grain3(i+vec3(1,0,0)),f.x),mix(grain3(i+vec3(0,1,0)),grain3(i+vec3(1,1,0)),f.x),f.y),mix(mix(grain3(i+vec3(0,0,1)),grain3(i+vec3(1,0,1)),f.x),mix(grain3(i+vec3(0,1,1)),grain3(i+vec3(1,1,1)),f.x),f.y),f.z); }`;

const matFlamme = u => adapter('soie', 'flamme', u, {
  tete: 'attribute float aPhase; varying float vH;',
  sommet: `float h = position.y, k = h * h; vH = h;
transformed.y *= 1.0 + 0.15 * sin(uT * 5.3 + aPhase) + 0.09 * sin(uT * 8.9 + aPhase * 2.3);
transformed.x += k * (0.24 * sin(uT * 4.3 + aPhase - h * 2.6) + 0.10 * sin(uT * 9.7 + aPhase * 1.7 - h * 6.0));
transformed.z += k * (0.26 * sin(uT * 3.7 + aPhase * 1.3 - h * 3.0) + 0.10 * sin(uT * 8.1 + aPhase - h * 7.0));`,
  // Le papier de soie est éclairé du dedans : plus clair au pied, plus dense à la pointe.
  lueur: 'totalEmissiveRadiance += diffuseColor.rgb * mix(0.42, 0.2, smoothstep(0.0, 0.9, vH));',
});
const matBrulure = u => adapter('papier', 'brulure', u, {
  tete: 'attribute vec4 aBord; attribute vec3 aEtat; varying float vR; varying float vBraise;',
  sommet: `vec2 d = position.xy; float r = position.z, an = atan(d.y, d.x), g = aEtat.z;
float libre = aEtat.x * (1.0 + 0.2 * sin(3.0 * an + g) + 0.13 * sin(7.0 * an + 2.0 * g) + 0.08 * sin(12.0 * an + 3.0 * g));
vec2 b = vec2(d.x > 0.0 ? aBord.x : aBord.y, d.y > 0.0 ? aBord.z : aBord.w) / max(abs(d), vec2(0.001));
float bord = min(libre, min(b.x, b.y)), roule = smoothstep(0.66, 1.0, r) * (0.55 + 0.45 * sin(5.0 * an + g));
transformed = vec3(d * bord * r * (1.0 - 0.13 * roule), 0.025 + 0.2 * aEtat.x * roule * roule);
vR = r; vBraise = aEtat.y;`,
  teinte: `float cendre = feuille.b * 1.25 - 1.0, rb = vR + cendre * 0.5;
diffuseColor.rgb = mix(mix(${rvb(COULEURS.bitume, 0.42)}, ${rvb(COULEURS.bitume, 0.16)}, smoothstep(0.1, 0.55, rb)), ${rvb(COULEURS.kraft, 0.42)}, smoothstep(0.84, 1.0, rb)) * (1.0 + cendre);`,
  lueur: `totalEmissiveRadiance += ${rvb(COULEURS.braise, 1.5)} * vBraise * smoothstep(0.74, 0.86, rb) * (1.0 - smoothstep(0.9, 0.99, rb)) * (0.65 + 0.35 * sin(uT * 2.3 + vMetres.x * 9.0 + vMetres.y * 7.0));`,
});
const GRAINS = 'attribute vec4 aDepart; attribute vec4 aVitesse; attribute vec4 aSorte; varying vec3 vGrain; varying vec3 vLocal;'; // départ et heure ; vitesse et graine ; taille, vie, ton, sol
const matCendre = u => adapter('papier', 'cendre', u, {
  tete: GRAINS,
  sommet: `float age = uT - aDepart.w, vie = age / aSorte.y, g = aVitesse.w; vGrain = vec3(vie, aSorte.z, g);
if (vie < 0.0 || vie >= 1.0) transformed = vec3(0.0); else {
 float frein = (1.0 - exp(-1.4 * age)) / 1.4, a = g * 6.3 + age * (1.2 + 2.0 * fract(g * 7.0)), c = cos(a), s = sin(a), c2 = cos(a * 0.7 + g), s2 = sin(a * 0.7 + g);
 vec3 q = position * aSorte.x * (1.0 - smoothstep(0.85, 1.0, vie)); q = vec3(c * q.x - s * q.z, q.y, s * q.x + c * q.z); q = vec3(q.x, c2 * q.y - s2 * q.z, s2 * q.y + c2 * q.z);
 vec3 o = aDepart.xyz + aVitesse.xyz * frein + vec3(${VENT.join(',')}) * age * 1.3 - vec3(0.0, 0.42 * max(0.0, age - 0.6), 0.0);
 o.xz += 0.3 * vec2(sin(age * 1.9 + g * 20.0), cos(age * 1.5 + g * 31.0)) * min(age, 1.0); o.y = max(o.y, aSorte.w + 0.03); transformed = o + q; }`,
  teinte: `float chaud = vGrain.y * (1.0 - smoothstep(0.08, 0.3, vGrain.x)); diffuseColor.rgb *= mix(${rvb(COULEURS.gris)} * mix(0.35, 1.25, fract(vGrain.z * 13.0)), ${rvb(COULEURS.orange)}, chaud);`,
  lueur: 'totalEmissiveRadiance += diffuseColor.rgb * chaud;',
});
const matOuate = u => adapter(null, 'fumee', u, {
  flatShading: false, side: THREE.FrontSide, tete: GRAINS + BRUIT,
  sommet: `float age = uT - aDepart.w, vie = age / aSorte.y, g = aVitesse.w; vGrain = vec3(vie, aSorte.z, g); vLocal = position;
if (vie < 0.0 || vie >= 1.0) transformed = vec3(0.0); else {
 float a = g * 6.3, c = cos(a), s = sin(a), t = aSorte.x * (0.3 + 1.0 * (1.0 - exp(-0.9 * age))); vec3 q = vec3(c * position.x - s * position.y, s * position.x + c * position.y, position.z);
 vec3 forme = vec3(1.0 + 0.3 * sin(g * 40.0), 1.15 + 0.35 * sin(g * 23.0), 1.0 + 0.25 * sin(g * 57.0));
 transformed = aDepart.xyz + aVitesse.xyz * (1.0 - exp(-0.8 * age)) / 0.8 + vec3(${VENT.join(',')}) * age * (0.6 + 0.25 * age) + q * t * forme;
 transformed.xz += 0.25 * age * vec2(sin(g * 30.0 + age * 0.8), cos(g * 50.0 + age * 0.7)); }`,
  // Des brins dépassent au bord, puis la masse se troue au lieu de pâlir.
  teinte: `vec3 lieu = vLocal + vGrain.z * 9.0; float creux = bruit3(lieu * 3.1), brin = 1.0 - abs(2.0 * bruit3(lieu * vec3(9.0, 15.0, 11.0) + creux * 4.0) - 1.0), fil = 1.0 - abs(2.0 * bruit3(lieu * 27.0 + brin * 2.0) - 1.0);
float face = dot(normalize(vNormal), normalize(vViewPosition)), point = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
if (face * 1.7 < 0.15 + 0.55 * (1.0 - brin * fil) + 0.35 * point || 0.6 * creux + 0.4 * brin * fil < smoothstep(0.3, 1.0, vGrain.x) * 0.8 + 0.1 * point * vGrain.x) discard;
diffuseColor.rgb *= mix(${rvb(COULEURS.bitume, 0.9)}, ${rvb(COULEURS.gris, 1.15)}, clamp(vGrain.y + vGrain.x * 0.8, 0.0, 1.0)) * (0.5 + 0.55 * creux + 0.34 * brin * fil);`,
  lueur: `totalEmissiveRadiance += diffuseColor.rgb * 0.22 + ${rvb(COULEURS.orange, 0.35)} * (1.0 - smoothstep(0.0, 0.14, vGrain.x)) * smoothstep(0.1, -0.7, vLocal.y);`,
});

/** Réserve tournante de grains : un départ écrit une fois, la puce fait le reste. */
function reserve(scene, geometrie, materiau, nombre) {
  const g = new THREE.InstancedBufferGeometry(); g.index = geometrie.index; Object.assign(g.attributes, geometrie.attributes); g.instanceCount = nombre;
  const a = ['aDepart', 'aVitesse', 'aSorte'].map(n => { const b = new THREE.InstancedBufferAttribute(new Float32Array(nombre * 4), 4).setUsage(THREE.DynamicDrawUsage); g.setAttribute(n, b); return b; });
  a[0].array.fill(-1e6); a[2].array.fill(1);
  const m = new THREE.Mesh(g, materiau); m.frustumCulled = false; m.visible = false; scene.add(m);
  let i = 0, fin = -1;
  return {
    poser(x, y, z, t, vx, vy, vz, graine, taille, vie, ton, sol) {
      a[0].setXYZW(i, x, y, z, t); a[1].setXYZW(i, vx, vy, vz, graine); a[2].setXYZW(i, taille, vie, ton, sol); i = (i + 1) % nombre; fin = Math.max(fin, t + vie);
      for (const b of a) b.needsUpdate = true;
    },
    avancer(t) { m.visible = t < fin; }, vider() { a[0].array.fill(-1e6); a[0].needsUpdate = true; fin = -1; }, objet: m,
  };
}

export function effets(contexte) {
  const { scene, bus, ville } = contexte, r = hasard('feu de papier'), uT = { value: 0 }, u = { uT };
  const V = () => new THREE.Vector3(), a1 = V(), a2 = V(), a3 = V(), o = V(), d = V(), haut = new THREE.Vector3(0, 1, 0), M = new THREE.Matrix4(), q = new THREE.Quaternion();
  const TEINTES = ['rouge', 'orange', 'jaune'].map(n => new THREE.Color(COULEURS[n])), TOTAL = FOYERS + GERBES, PAR = LANGUES / 3;
  const mf = matFlamme(u), feuilles = flammes(r).map(g => {
    const m = new THREE.InstancedMesh(g, mf, TOTAL * PAR), ph = new Float32Array(TOTAL * PAR).map(() => r() * 6.283); g.setAttribute('aPhase', new THREE.InstancedBufferAttribute(ph, 1));
    m.instanceMatrix.setUsage(THREE.DynamicDrawUsage); m.setColorAt(0, TEINTES[0]); m.frustumCulled = false; m.count = 0; scene.add(m); return m;
  });
  const gb = feuilleBrulee(), bord = new THREE.InstancedBufferAttribute(new Float32Array(BRULURES * 4), 4), etat = new THREE.InstancedBufferAttribute(new Float32Array(BRULURES * 3), 3);
  gb.setAttribute('aBord', bord); gb.setAttribute('aEtat', etat);
  const mb = new THREE.InstancedMesh(gb, matBrulure(u), BRULURES); mb.receiveShadow = true; mb.frustumCulled = false; mb.count = 0; scene.add(mb);
  const cendres = reserve(scene, geo([-0.5, -0.3, 0, 0.35, -0.5, 0.1, 0.55, 0.15, 0, 0.05, 0.5, 0.14, -0.45, 0.25, 0.05], [0, 0, 0.1, 0, 0.1, 0.1, 0, 0.1, 0, 0.05], [0, 1, 2, 0, 2, 3, 0, 3, 4]), matCendre(u), CENDRES);
  const ouates = reserve(scene, flocon(r), matOuate(u), OUATES);
  const lampes = [0, 1].map(i => { const l = new THREE.PointLight(COULEURS.orange, 0, 16, 1.6); l.position.set(i * 20 - 10, 3, 0); scene.add(l); return { l, x: 0, y: 0, z: 0, n: 0 }; });

  /** Un support est une matière où s'accrocher : une pièce (ou rien), un point et trois axes gardés dans son repère. */
  const support = () => ({ im: null, id: null, prise: null, pl: V(), nl: V(), tl: V(), p: V(), n: V(), t: V(), b: V() });
  const foyers = Array.from({ length: TOTAL }, () => ({ ...support(), vivant: false })), brulures = Array.from({ length: BRULURES }, () => ({ ...support(), taille: 0, foyer: null, vivante: false }));
  let chauffe = new Map(), brule = new Map(), suivante = 0, t = 0, dire = 0, nombre = 0, rayon; const chocs = [], departs = [];

  /* ---------- Toucher la ville ---------- */
  function viser(p, dir) {
    rayon ??= new contexte.monde.RAPIER.Ray({ x: 0, y: 0, z: 0 }, { x: 0, y: 1, z: 0 }); const a = rayon.origin, b = rayon.dir; a.x = p.x; a.y = p.y; a.z = p.z; b.x = dir.x; b.y = dir.y; b.z = dir.z;
  }
  function lancer(p, dir, loin) {
    const m = contexte.monde; if (!m?.w) return null;
    viser(p, dir);     const h = m.w.castRayAndGetNormal(rayon, loin, false); return h && h.timeOfImpact > 1e-4 ? h : null;
  }
  /** La pièce touchée, dite par la structure. Un décor fixe n'en a pas : il ne prend pas. */
  const piece = c => contexte.structure?.piece?.(c) ?? null;
  function combustible(c) { const k = piece(c); return k && (COMBUSTIBLE[k.matiere] ?? (k.piece?.explosif ? COMBUSTIBLE.carton : null)); }
  function accrocher(s, prise, p, n) {
    s.prise = prise; s.p.copy(p); s.n.copy(n).normalize();
    s.t.crossVectors(Math.abs(s.n.y) > 0.75 ? a1.set(0, 0, 1) : haut, s.n).normalize(); s.b.crossVectors(s.n, s.t);
    s.im = s.id = null;
    if (prise) { const c = prise.translation(ou), w = prise.rotation(tourne), k = piece(prise); q.set(w.x, w.y, w.z, w.w).invert(); s.pl.copy(s.p).sub(c).applyQuaternion(q); s.nl.copy(s.n).applyQuaternion(q); s.tl.copy(s.t).applyQuaternion(q); if (k) { s.im = k.immeuble; s.id = k.id; } }
  }
  const ou = { x: 0, y: 0, z: 0 }, tourne = { x: 0, y: 0, z: 0, w: 1 }, vue = { p: [0, 0, 0], q: [0, 0, 0, 1] };
  /** Le point dans le monde physique. Il s'écarte de ce qu'on voit quand un immeuble plie. */
  function solide(s, sortie) { if (!s.prise?.isValid()) return sortie.copy(s.p); const c = s.prise.translation(ou), w = s.prise.rotation(tourne); q.set(w.x, w.y, w.z, w.w); return sortie.copy(s.pl).applyQuaternion(q).add(c); }
  /** Suit la pièce telle qu'elle est dessinée. Rend faux quand la matière a disparu et qu'aucun morceau n'est resté à portée. */
  function suivre(s) {
    if (!s.prise) return true;
    if (!s.prise.isValid()) {
      const h = lancer(o.copy(s.p).addScaledVector(s.n, 0.7), d.copy(s.n).negate(), 1.5); if (!h) return false;
      a2.copy(o).addScaledVector(d, h.timeOfImpact); a3.copy(h.normal); accrocher(s, h.collider, a2, a3); return true;
    }
    const v = s.im?.pose?.(s.id, vue);
    if (v) { q.set(v.q[0], v.q[1], v.q[2], v.q[3]); s.p.copy(s.pl).applyQuaternion(q); s.p.x += v.p[0]; s.p.y += v.p[1]; s.p.z += v.p[2]; } else solide(s, s.p);
    s.n.copy(s.nl).applyQuaternion(q); s.t.copy(s.tl).applyQuaternion(q); s.b.crossVectors(s.n, s.t); return true;
  }

  /* ---------- Naissance, propagation, éclatement ---------- */
  function libre(p, ecart) { for (const b of brulures) if (b.vivante && b.p.distanceToSquared(p) < ecart * ecart) return false; return true; }
  function foyer(prise, p, n, vigueur, options) {
    const debut = options?.gerbe ? FOYERS : 0, fin = options?.gerbe ? TOTAL : FOYERS; let f; for (let i = debut; i < fin && !f; i++) if (!foyers[i].vivant) f = foyers[i]; if (!f) return null;
    const c = prise && combustible(prise); accrocher(f, prise, p, n);
    Object.assign(f, { vivant: true, age: 0, duree: c ? c[1] * r.entre(0.8, 1.25) : 2.6, ardeur: c ? c[0] : 0, vigueur, taille: r.entre(1, 1.6) * (0.55 + 0.45 * vigueur), graine: r() * 6.283, gerbe: false, tic: r() * TIC, gagne: r.entre(1, 1.8), fume: 0, cendre: 0, sol: ville?.hauteur?.(p.x, p.z) ?? 0 }, options);
    f.langues ??= Array.from({ length: LANGUES }, (_, i) => ({ sorte: 'rroorororojj'.charAt(i) === 'r' ? 0 : i > 9 ? 2 : 1, an: 0 }));
    f.langues.forEach((l, i) => { const k = l.sorte; l.an = (i * 0.382 + r() * 0.06) * 6.283; l.r = [0.22, 0.4, 0.55][k] * r.entre(0.7, 1.2); l.h = [2, 1.4, 0.85][k] * r.entre(0.75, 1.2); l.l = [0.82, 0.68, 0.42][k] * r.entre(0.8, 1.2); l.lacet = r.entre(-0.6, 0.6); l.penche = [0.1, 0.2, 0.3][k] * r.entre(0.4, 1.4); });
    if (!f.gerbe) marquer(f);
    return f;
  }
  function marquer(f) {
    const i = suivante, b = brulures[i]; suivante = (suivante + 1) % BRULURES; if (b.foyer) b.foyer.trace = null;
    accrocher(b, f.prise, f.p, f.n); b.vivante = true; b.foyer = f; b.taille = 0.1; f.trace = b;
    // Jusqu'où va la matière de chaque côté : la feuille noircie ne dépasse pas dans le vide.
    [[b.t, 1], [b.t, -1], [b.b, 1], [b.b, -1]].forEach(([axe, s], k) => { let e = 1.2; if (f.prise) for (e = 0.3; e < 1.2; e += 0.3) if (!lancer(o.copy(f.p).addScaledVector(f.n, 0.2).addScaledVector(axe, s * (e + 0.1)), d.copy(f.n).negate(), 0.35)) break; bord.setComponent(i, k, e); });
    bord.needsUpdate = true; etat.setXYZ(i, 0.1, 1, f.graine); mb.count = Math.max(mb.count, i + 1);
  }
  /** Le feu préfère la face qui regarde la rue : ailleurs, les murs le cachent. */
  const deb = V(), dv = V(), dehors = (p, n, im) => { const h = lancer(deb.copy(p).addScaledVector(n, 0.15), dv.copy(n).addScaledVector(haut, 0.15).normalize(), 14); return !h || piece(h.collider)?.immeuble !== im; };
  /** Ce qu'une pièce peut nourrir, éclats compris : un foyer par demi-mètre carré. Après, elle est cendre. */
  const nourrit = k => { const [x, y, z] = [...k.taille, k.taille[0]].slice(0, 3).sort((i, j) => j - i); return 1 + x * y / 0.5; };
  /** `feu` est l'incendie : ses foyers se partagent une réserve, si bien qu'un seul éclair ne rase pas le quartier. */
  function prendre(h, origine, dir, vigueur, ecart, feu) {
    if (!h || feu.reste <= 0 || !combustible(h.collider)) return null;
    const vu = piece(h.collider), k = vu.piece, deja = brule.get(k) ?? 0; if (k && deja > nourrit(k)) return null;
    a3.copy(h.normal); if (r() < 0.93 && !dehors(a2.copy(origine).addScaledVector(dir, h.timeOfImpact), a3, vu.immeuble)) return null;
    a2.copy(origine).addScaledVector(dir, h.timeOfImpact); if (!libre(a2, ecart)) return null;
    a3.copy(h.normal); const f = foyer(h.collider, a2, a3, vigueur, { feu }); if (f) { feu.reste--; brule.set(k, deja + 1); } return f;
  }
  const ici = V(), pas = V(), de = V(), vers = V();
  /** Un essai de proche en proche : la même face, puis le mur d'en face, puis l'autre côté de l'arête. */
  function gagner(f) {
    const v = f.vigueur * 0.91, mur = Math.abs(f.n.y) < 0.75, a = mur ? Math.PI / 2 + r.entre(-1, 1) ** 3 * Math.PI : r() * 6.283, l = r.entre(1, 1.5); if (v < 0.35) return;
    pas.copy(f.t).multiplyScalar(Math.cos(a)).addScaledVector(mur && f.b.y < 0 ? a1.copy(f.b).negate() : f.b, Math.sin(a));
    solide(f, ici); de.copy(ici).addScaledVector(f.n, 0.3).addScaledVector(pas, l); vers.copy(f.n).negate();
    let h = lancer(de, vers, 0.75); if (h) { prendre(h, de, vers, v, 0.95, f.feu); return; }
    de.copy(ici).addScaledVector(f.n, 0.3); h = lancer(de, pas, 1.7); if (h) { prendre(h, de, pas, v, 0.95, f.feu); return; }
    de.addScaledVector(pas, l).addScaledVector(f.n, -0.85); vers.copy(pas).negate(); prendre(lancer(de, vers, l + 0.3), de, vers, v, 0.8, f.feu);
  }
  /** Allume ce qui se trouve autour d'un point, vu du dehors. Le sol nu garde une trace et s'éteint. */
  function allumer(p, large = 1) {
    const c = new THREE.Vector3(...p), voulu = Math.min(5, 1 + Math.round(large * 1.5)), feu = { reste: Math.min(44, Math.round(12 + 14 * large)) }; let n = 0;
    for (let i = 0; i < 40 && n < voulu; i++) {
      vers.set(r.entre(-1, 1), i ? r.entre(-0.5, 1) : 1, r.entre(-1, 1)); if (!i) vers.set(0.01, 1, 0.01); vers.normalize(); de.copy(c).addScaledVector(vers, large + 0.8); vers.negate();
      const h = lancer(de, vers, large + 1.6); if (prendre(h, de, vers, 1, 0.8, feu)) n++; else if (h && !i) { a2.copy(de).addScaledVector(vers, h.timeOfImpact); a3.copy(h.normal); if (libre(a2, 0.5)) foyer(h.collider, a2, a3, 0.3); }
    }
    if (!n && !contexte.monde?.w) foyer(null, c, haut, 1);
    return n;
  }
  /** Un choc vient de refaire les corps : on attend le pas suivant pour les retrouver. */
  function prevoir(p, large) { if (departs.length < 24) departs.push({ p: [...p], large, quand: t + 0.05 }); }
  function eclater(p, { id, explosif: energie }) {
    const sol = ville?.hauteur?.(p.x, p.z) ?? 0, g = 1 + energie / 40; foyer(null, p, haut, 1, { gerbe: true, duree: 0.75, taille: 1.5 * g });
    for (let i = 0; i < 46; i++) { const a = r() * 6.283, v = r.entre(3, 11) * g; cendres.poser(p.x, p.y, p.z, t, Math.cos(a) * v, r.entre(2, 9) * g, Math.sin(a) * v, r(), r.entre(0.12, 0.34), r.entre(3, VIE_CENDRE), i % 3 ? 1 : 0, sol); }
    for (let i = 0; i < 16; i++) { const a = i * 2.4, v = r.entre(1, 3.2) * g; ouates.poser(p.x, p.y, p.z, t + 0.1 + 0.02 * i, Math.cos(a) * v, r.entre(0.5, 4) * g, Math.sin(a) * v, r(), r.entre(0.4, 1.05) * g, r.entre(2.6, VIE_OUATE), r() * 0.3, 0); }
    const coup = { p: p.toArray(), dir: [0, 1, 0], rayon: 1.5 + energie * 0.05, energie, source: 'explosion', piece: id }; contexte.structure?.frapper?.(coup); bus.dire('impact', coup); prevoir(p.toArray(), 1.5 * g);
  }
  /** Quatre fois par seconde : la chaleur entre dans la matière. */
  function chauffer(f) {
    contexte.structure?.bruler?.(f.p.toArray(), 0.4 + 0.3 * f.taille, Math.min(1, f.vif * f.ardeur * 0.1));
    // La charge est souvent derrière la paroi qui brûle : le rayon traverse.
    if (!contexte.monde?.w || !f.prise) return;
    trouvee = null; viser(solide(f, o).addScaledVector(f.n, 0.2), d.copy(f.n).negate()); contexte.monde.w.intersectionsWithRay(rayon, 1.8, true, chercherCharge);
    if (trouvee) { const c = (chauffe.get(trouvee) ?? 0) + TIC * f.vif; chauffe.set(trouvee, c); if (c > CHAUFFE && c < 1e6) { chauffe.set(trouvee, 1e9); eclater(f.p.clone().addScaledVector(f.n, 0.3), trouvee); } }
  }
  let trouvee = null; const chercherCharge = h => { const k = piece(h.collider)?.piece; if (k?.explosif) { trouvee = k; return false; } return true; };
  /** Une charge crevée par un choc saute un instant après : les réservoirs s'entraînent l'un l'autre. */
  function crever(c) {
    const m = contexte.monde, l = []; if (!m?.w) return;
    m.w.intersectionsWithShape({ x: c.p[0], y: c.p[1], z: c.p[2] }, { x: 0, y: 0, z: 0, w: 1 }, new m.RAPIER.Ball(c.rayon), k => { const q = piece(k)?.piece; if (q?.explosif && !(chauffe.get(q) > 1e6)) { chauffe.set(q, 1e9); const x = k.translation(); l.push([new THREE.Vector3(x.x, x.y, x.z), q]); } return true; });
    for (const [p, e] of l) eclater(p, e);
  }

  /* ---------- Dessin des languettes ---------- */
  function dessiner(f, rangs) {
    const plat = f.n.y > 0.6, g = f.gerbe, force = f.vif * f.taille;
    for (const l of f.langues) {
      const c = Math.cos(l.an), s = Math.sin(l.an), m = feuilles[rangs.i++ % 3], n = m.count; if (n >= m.instanceMatrix.count) continue;
      // À plat ou en gerbe : une couronne. Sur un mur : des rangs, le plus court devant.
      if (plat || g) { d.copy(f.t).multiplyScalar(c).addScaledVector(f.b, s); o.copy(f.p).addScaledVector(d, l.r * f.taille); } else { o.copy(f.p).addScaledVector(f.t, c * l.r * 1.25 * f.taille).addScaledVector(f.b, (s * 0.35 - 0.1) * f.taille * Math.sign(f.b.y || 1)).addScaledVector(f.n, (0.1 + 0.12 * l.sorte) * f.taille); d.copy(f.n).addScaledVector(f.t, c * 0.5).normalize(); }
      if (!g) o.y -= 0.08 * f.taille;
      a2.copy(haut).addScaledVector(d, g ? 0.5 + l.penche * 4 : plat ? l.penche : l.penche * 0.6).normalize();                // vers la pointe
      a3.copy(d).applyAxisAngle(haut, l.lacet).addScaledVector(a2, -a3.dot(a2)).normalize(); a1.crossVectors(a2, a3).normalize(); a3.crossVectors(a1, a2);
      const large = l.l * f.taille * Math.min(1, 0.12 + 0.9 * f.vif); M.makeBasis(a1.multiplyScalar(large), a2.multiplyScalar(l.h * force), a3.multiplyScalar(large)).setPosition(o);
      m.setMatrixAt(n, M); m.setColorAt(n, TEINTES[l.sorte]); m.count = n + 1;
    }
  }
  const rangs = { i: 0 };
  function avancer(dt, heure) {
    t = heure; uT.value = t; const avant = nombre; nombre = 0; rangs.i = 0; for (const m of feuilles) m.count = 0; for (const l of lampes) { l.x = l.y = l.z = l.n = 0; }
    while (chocs.length && chocs[0].quand <= t) crever(chocs.shift());
    while (departs.length && departs[0].quand <= t) { const k = departs.shift(); allumer(k.p, k.large); }
    let vifs = 0; for (const f of foyers) if (f.vivant) vifs++;
    for (const f of foyers) {
      if (!f.vivant) continue;
      if (!suivre(f)) { f.prise = null; f.age = Math.max(f.age, f.duree - 0.6); }          // plus rien à brûler ici
      f.age += dt; if (f.age >= f.duree) { f.vivant = false; if (f.trace) { f.trace.foyer = null; f.trace = null; } continue; }
      const reste = f.duree - f.age, x = Math.min(1, f.age / (f.gerbe ? 0.12 : 1.1)); f.vif = x * (1.5 - 0.5 * x) * Math.min(1, reste / (f.gerbe ? 0.55 : Math.min(2.5, f.duree * 0.4)));
      if (f.trace) f.trace.taille = Math.max(f.trace.taille, 0.15 + 0.62 * f.taille * Math.min(1, f.age / 5));
      dessiner(f, rangs); nombre++;
      if (!f.gerbe) {
        if ((f.tic -= dt) <= 0) { f.tic += TIC; chauffer(f); }
        if ((f.gagne -= dt) <= 0) { f.gagne = r.entre(1, 2) / Math.max(0.3, f.ardeur); if (f.ardeur && f.vif > 0.5) gagner(f); }
        if ((f.fume += dt * Math.min(1.3, OUATES / VIE_OUATE / vifs)) > 1) { f.fume -= 1 + r() * 0.3; const h = f.taille * f.vif; ouates.poser(f.p.x + f.n.x * 0.3 + r.entre(-0.2, 0.2), f.p.y + 1.3 * h, f.p.z + f.n.z * 0.3 + r.entre(-0.2, 0.2), t, f.n.x * 0.4, r.entre(1.9, 2.9), f.n.z * 0.4, r(), r.entre(0.35, 0.85), r.entre(3.4, VIE_OUATE), r() * 0.35, 0); }
        if ((f.cendre += dt * Math.min(5, CENDRES / VIE_CENDRE / vifs)) > 1) { f.cendre -= 1; cendres.poser(f.p.x + f.n.x * 0.2 + r.entre(-0.4, 0.4), f.p.y + 0.4, f.p.z + f.n.z * 0.2 + r.entre(-0.4, 0.4), t, r.entre(-0.8, 0.8) + f.n.x, r.entre(2, 5), r.entre(-0.8, 0.8) + f.n.z, r(), r.entre(0.07, 0.2), r.entre(4, VIE_CENDRE), r() < 0.35 ? 1 : 0, f.sol); }
      }
      const k = f.p.distanceToSquared(lampes[0].l.position) <= f.p.distanceToSquared(lampes[1].l.position) ? lampes[0] : lampes[1], w = f.vif * f.taille; k.x += w * (f.p.x + 1.6 * f.n.x); k.y += w * (f.p.y + 0.9); k.z += w * (f.p.z + 1.6 * f.n.z); k.n += w;
    }
    for (const m of feuilles) { m.visible = m.count > 0; if (m.visible) { m.instanceMatrix.needsUpdate = true; m.instanceColor.needsUpdate = true; } }
    for (let i = 0; i < mb.count; i++) {
      const b = brulures[i]; if (b.vivante && !suivre(b)) { b.vivante = false; b.taille = 0; }
      etat.setX(i, b.taille); etat.setY(i, b.foyer ? 1 : Math.max(0, etat.getY(i) - dt * 0.4)); mb.setMatrixAt(i, M.makeBasis(b.t, b.b, b.n).setPosition(b.p));
    }
    mb.visible = mb.count > 0; if (mb.visible) { mb.instanceMatrix.needsUpdate = true; etat.needsUpdate = true; }
    cendres.avancer(t); ouates.avancer(t);
    lampes.forEach((k, i) => { const but = k.n && 11 * Math.sqrt(k.n) * (0.9 + 0.07 * Math.sin(t * 7.1 + i) + 0.05 * Math.sin(t * 11.3)); k.l.intensity += (but - k.l.intensity) * Math.min(1, dt * 6); if (k.n) k.l.position.lerp(o.set(k.x / k.n, k.y / k.n, k.z / k.n), Math.min(1, k.l.intensity < 1 ? 1 : dt * 3)); });
    if ((dire -= dt) <= 0 && nombre || avant && !nombre) { dire = 0.5; const l = lampes[0].n >= lampes[1].n ? lampes[0] : lampes[1]; bus.dire('feu', { p: l.l.position.toArray(), rayon: 0.8 * Math.sqrt(nombre), phase: nombre ? 'vif' : 'fin', nombre, source: 'feu' }); }
  }
  function vider() {
    for (const f of foyers) { f.vivant = false; f.trace = f.prise = f.im = null; } for (const b of brulures) { b.vivante = false; b.taille = 0; b.foyer = b.prise = b.im = null; }
    const brulait = nombre; for (const m of feuilles) { m.count = 0; m.visible = false; } mb.count = suivante = nombre = 0; mb.visible = false; chauffe = new Map(); brule = new Map(); chocs.length = departs.length = 0; cendres.vider(); ouates.vider(); for (const k of lampes) k.l.intensity = 0;
    if (brulait) bus.dire('feu', { p: [0, 0, 0], rayon: 0, phase: 'fin', nombre: 0, source: 'feu' });
  }
  const finir = [bus.sur('feu', e => { if (e.source !== 'feu' && (e.phase ?? 'debut') === 'debut') prevoir(e.p, e.rayon); }), bus.sur('impact', e => { if (e.energie >= 8 && chocs.length < 12) chocs.push({ p: [...e.p], rayon: e.rayon, quand: t + 0.18 }); }), bus.sur('remise', vider)];
  return { avancer, vider, allumer, liberer() { vider(); finir.forEach(f => f()); }, get foyers() { return nombre; } };
}
