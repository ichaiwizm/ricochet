/* Le dessin des météores : boules en grands pans de papier froissé (formes/meteores.json), entières ou abîmées par le choc, bandes déchirées, morceaux, ombre au sol.
   dessin(scene) → { boules: {boule0, boule1, casse0, casse1, petite}, morceaux: [4], bandes, ombres, lampe } ; FACES : le côté abîmé de chaque boule
   Un lot est une InstancedMesh ; l'attribut `chaleur` dit combien l'instance luit du dedans (0 éteinte, 1 en vol). */
import * as THREE from 'three';
import { COULEURS, hasard } from '../socle/commun.js';
import { matiere } from '../style/matiere.js';

const FORMES = await (await fetch(new URL('../formes/meteores.json', import.meta.url))).json();
const lin = (a, b = a, t = 0) => new THREE.Color(COULEURS[a]).lerp(new THREE.Color(COULEURS[b]), t);
// Même ordre que forme.py : cœur, orange, rouge, orange clair, bord déchiré. Trois couleurs franches, une par pan.
const TEINTES = [lin('rouge', 'bitume', 0.28), lin('orange', 'braise', 0.45), lin('rouge', 'braise', 0.06), lin('orange', 'jaune', 0.5), lin('creme', 'orange', 0.22)];
const SOIE = [lin('orange', 'braise', 0.35), lin('rouge', 'braise', 0.12), lin('orange', 'jaune', 0.22), lin('corail', 'braise', 0.5)];
/** Teintes des bandes, du plus fréquent au plus rare. */
export const BANDES = [SOIE[0], SOIE[1], SOIE[2], SOIE[0], SOIE[3], SOIE[0], SOIE[1], SOIE[2]];

const BLANC = new THREE.Color(1, 1, 1);
/** Triangles détachés : chaque facette est un pli. uv en mètres, posées selon l'axe le plus franc de la facette. */
function geometrie(f, echelle, blanche) {
  const n = f.i.length, p = new Float32Array(n * 3), c = new Float32Array(n * 3), l = new Float32Array(n), uv = new Float32Array(n * 2), N = new Float32Array(n * 3);
  const a = new THREE.Vector3(), b = new THREE.Vector3(), d = new THREE.Vector3();
  for (let i = 0; i < n; i++) { const s = f.i[i], t = blanche ? BLANC : TEINTES[f.t[s]]; for (let k = 0; k < 3; k++) p[3 * i + k] = f.p[3 * s + k] / 8000; c[3 * i] = t.r; c[3 * i + 1] = t.g; c[3 * i + 2] = t.b; l[i] = f.l[s] / 255; }
  for (let i = 0; i < n; i += 3) {
    a.fromArray(p, 3 * i); b.fromArray(p, 3 * i + 3).sub(a); d.fromArray(p, 3 * i + 6).sub(a); b.cross(d).normalize();
    const x = Math.abs(b.x), y = Math.abs(b.y), z = Math.abs(b.z), u = x > y && x > z ? 1 : 0, v = z > x && z > y ? 1 : 2;
    const nuance = blanche ? 1 : 1 + 0.13 * Math.sin(b.x * 17 + b.y * 29 + b.z * 41);   // chaque facette prend la lumière à sa façon
    for (let k = i; k < i + 3; k++) { for (let j = 0; j < 3; j++) c[3 * k + j] *= nuance; uv[2 * k] = p[3 * k + u] * echelle; uv[2 * k + 1] = p[3 * k + v] * echelle; b.toArray(N, 3 * k); }
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.BufferAttribute(p, 3)); g.setAttribute('normal', new THREE.BufferAttribute(N, 3)); g.setAttribute('uv', new THREE.BufferAttribute(uv, 2));
  g.setAttribute('color', new THREE.BufferAttribute(c, 3)); g.setAttribute('creux', new THREE.BufferAttribute(l, 1)); return g;
}

const LUEUR = `#include <emissivemap_fragment>
{ float face = clamp(dot(normal, normalize(vViewPosition)), 0.0, 1.0), coeur = face * sqrt(face);
  vec3 teinte = diffuseColor.rgb; float clair = vFeu.y * vFeu.y;
  totalEmissiveRadiance += vFeu.x * teinte * (0.07 + 0.45 * coeur * (0.35 + 0.65 * clair)) + vFeu.x * uBraise * 0.16 * coeur * clair;
  float fond = smoothstep(0.05, 0.6, vFeu.y); diffuseColor.rgb *= mix(vec3(0.62, 0.4, 0.34), vec3(1.0), fond); }`;
/** Les boules : la lueur reste faible, pour que les facettes se lisent ; l'ombre des plis est cuite dans la forme. */
const PLIS = `#include <emissivemap_fragment>
{ float jour = smoothstep(0.08, 0.85, vFeu.y); totalEmissiveRadiance += vFeu.x * diffuseColor.rgb * (0.05 + 0.13 * jour);
  diffuseColor.rgb *= mix(vec3(0.4, 0.2, 0.17), vec3(1.0), jour); }`;
/** La soie commune, éclairée de l'intérieur. `deforme` : code de sommet des bandes. */
function soie(nom, sommet, options = {}, lueur = LUEUR) {
  const base = matiere('soie'), m = base.clone(), avant = base.onBeforeCompile, braise = { value: lin('jaune', 'braise', 0.3) };
  m.defines = { ...base.defines }; Object.assign(m, { flatShading: true, side: THREE.DoubleSide, vertexColors: true }, options);
  m.onBeforeCompile = (s, r) => {
    avant.call(m, s, r); s.uniforms.uBraise = braise;
    s.vertexShader = s.vertexShader.replace('#include <common>', `#include <common>\nvarying vec2 vFeu;\n${sommet.tete}`).replace('#include <project_vertex>', `${sommet.corps}\n#include <project_vertex>`);
    if (sommet.place) s.vertexShader = s.vertexShader.replace('#include <project_vertex>', 'vec4 mvPosition = viewMatrix * vec4(transformed, 1.0);\ngl_Position = projectionMatrix * mvPosition;').replace('#include <worldpos_vertex>', '#if defined(USE_ENVMAP) || defined(DISTANCE) || defined(USE_SHADOWMAP) || NUM_SPOT_LIGHT_COORDS > 0\nvec4 worldPosition = vec4(transformed, 1.0);\n#endif');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec2 vFeu; uniform vec3 uBraise;').replace('#include <emissivemap_fragment>', lueur)
      .replace('#include <lights_fragment_begin>', () => THREE.ShaderChunk.lights_fragment_begin.replace(/#if \( NUM_POINT_LIGHTS > 0 \)/, '#if 0'));   // sa propre lampe est dedans : elle brûlerait son papier
  };
  m.customProgramCacheKey = () => 'carton-meteore-' + nom; m.name = 'soie ' + nom; return m;
}

/* ---------- Bandes ----------
   Une bande suit le chemin déjà fait par la boule, calculé depuis sa vitesse et sa pesanteur : jamais d'historique.
   tete : tête (monde), heure. vit : vitesse, courbure. forme : longueur, largeur, rayon d'attache, angle.
   etat : graine, battement, chaleur, mode (0 à 1 : en vol, de serrée à ouverte ; 2 : détachée, `tete` est son milieu et `vit` son axe). */
const BANDE = {
  tete: `attribute vec4 tete, vit, forme, etat;
float alea(float n) { return fract(sin(n * 12.9898 + etat.x * 78.233) * 43758.5453); }
float plisse(float x) { float i = floor(x), f = x - i; return mix(alea(i), alea(i + 1.0), f) * 2.0 - 1.0; }
float dent(float x) { return abs(fract(x) - 0.5) * 4.0 - 1.0; }`,
  corps: `{ float s = position.x, u = position.y, rang = floor(s * 44.0 + 0.5), cote = u < 0.0 ? 57.0 : 311.0;
  float L = forme.x, R = forme.z, T = tete.w, libre = step(1.5, etat.w), ouvre = etat.w * (1.0 - libre);
  // Largeur : étranglée à l'attache, pleine, puis une pointe ; les bords sont arrachés, chacun à sa façon.
  float large = forme.y * (0.55 + 0.45 * smoothstep(0.0, 0.2, s)) * pow(max(0.0, 1.0 - s), 0.62 + 0.5 * alea(3.0));
  if (libre > 0.5) large = forme.y * pow(max(0.0, 1.0 - s), 0.55) * smoothstep(-0.12, 0.16, s);
  large *= 1.0 + step(0.6, abs(u)) * (0.3 * (alea(rang + cote) - 0.55) + 0.22 * plisse(s * 9.0 + cote));
  float d = s * L, pli = (0.8 * dent(u * 1.1 + 0.5 * plisse(s * 5.0 + 20.0)) + 0.3 * plisse(rang * 0.27 + 90.0 + floor(u * 2.5 + 2.5) * 13.0)) * large * 0.34;
  vec3 c, axe, e, w;
  if (libre < 0.5) {
    d += R * 0.3; float v = max(1.0, length(vit.xyz)), tau = d / v, k = 6.2832 / (1.5 * R + 0.28 * L), h = T * v * 0.85;
    c = tete.xyz - vit.xyz * tau; c.y -= 0.5 * vit.w * tau * tau;
    axe = normalize(vit.xyz + vec3(0.0, vit.w * tau, 0.0));
    vec3 a = normalize(cross(axe, abs(axe.y) > 0.95 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0))), b = cross(axe, a);
    float fouet = etat.y * R * pow(s, 1.35), f1 = k * d - k * h + alea(1.0) * 6.283, f2 = k * 2.3 * d - k * 2.3 * h * 0.93 + alea(2.0) * 6.283;
    float an = forme.w + 0.55 * s * sin(f1 * 0.5 + 1.7) + (alea(5.0) - 0.5) * 1.4 * s, vrille = s * (1.5 * (alea(6.0) - 0.5) + 0.9 * sin(f1 - 0.9));
    e = a * cos(an) + b * sin(an); w = cross(axe, e);
    // Contre la boule d'abord, puis le faisceau se resserre derrière elle.
    float colle = sqrt(max(0.0, 1.0 - min(1.0, d * d / (R * R)))) * 1.0 + 0.02, serre = mix(0.84, 0.12 + 0.62 * alea(4.0), smoothstep(0.0, 0.9, s)), loin = R * mix(max(colle, serre), serre, smoothstep(0.7, 1.5, d / R));
    loin += R * max(0.0, alea(8.0) - 0.62) * 1.9 * s;   // quelques pointes s'écartent, comme des flammèches
    loin += ouvre * (R * 1.3 + 0.35 * d) * smoothstep(0.0, 0.5, s + ouvre * 0.3);
    float x = large * u, tour = x / max(0.45 * R, loin), courbe = (1.0 - smoothstep(0.25, 0.8, s));
    c += e * (loin + fouet * (0.75 * sin(f1) + 0.3 * sin(f2)) - courbe * loin * (1.0 - cos(tour)));
    c += w * fouet * 0.7 * sin(f1 * 0.77 + 2.1);
    vec3 w2 = w * cos(vrille) + e * sin(vrille), e2 = e * cos(vrille) - w * sin(vrille);
    c += w2 * mix(x, sin(tour) * loin, courbe) + e2 * (pli * (0.45 + 0.55 * s) + 0.03 * R);
  } else {
    axe = normalize(vit.xyz); d -= 0.5 * L; w = normalize(cross(axe, vec3(0.0, 1.0, 0.0)) + vec3(1e-4, 0.0, 0.0)); e = cross(w, axe); if (e.y < 0.0) e = -e;
    float mou = etat.y, x = large * u, r = 0.22 * L, an = d / r * mou * 0.55, onde = sin(d * 5.0 / L + T * 7.0 + alea(1.0) * 6.283), v = (alea(6.0) - 0.5) * 2.4 * s * (0.25 + mou) + mou * 0.8 * onde;
    vec3 w2 = w * cos(v) + e * sin(v), e2 = e * cos(v) - w * sin(v);
    c = tete.xyz + axe * mix(d, sin(an) * r / max(0.02, mou * 0.55), step(0.04, mou)) + e * ((cos(an) - 1.0) * r * 1.2 + mou * 0.12 * L * onde) + w * plisse(s * 3.0 + 7.0) * 0.1 * L;
    c += w2 * x + e2 * (abs(pli) * 1.5) + e * 0.05;
  }
  transformed = c; vFeu = vec2(etat.z * (1.0 - 0.75 * s), 0.55 + 0.35 * plisse(rang * 0.5 + 33.0)); vMetres = vec2(s * L, u * forme.y) * 0.8 + etat.x * 3.0;
}`, place: true };

function bandes(scene, n) {
  const A = 44, B = 6, v = [], i = [], g = new THREE.BufferGeometry();
  for (let a = 0; a <= A; a++) for (let b = 0; b <= B; b++) { v.push(a / A, b / B * 2 - 1, 0); if (a < A && b < B) { const o = a * (B + 1) + b, q = o + B + 1; (a + b) % 2 ? i.push(o, q, o + 1, o + 1, q, q + 1) : i.push(o, q, q + 1, o, q + 1, o + 1); } }
  g.setAttribute('position', new THREE.Float32BufferAttribute(v, 3)); g.setAttribute('normal', new THREE.Float32BufferAttribute(v.map((_, k) => k % 3 === 2 ? 1 : 0), 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(v.filter((_, k) => k % 3 < 2), 2)); g.setIndex(i);
  const noms = ['tete', 'vit', 'forme', 'etat'], t = {};
  for (const k of noms) { t[k] = new Float32Array(n * 4); g.setAttribute(k, new THREE.InstancedBufferAttribute(t[k], 4).setUsage(THREE.DynamicDrawUsage)); }
  const m = new THREE.InstancedMesh(g, soie('bande', BANDE, { vertexColors: false }), n), unite = new THREE.Matrix4();
  for (let k = 0; k < n; k++) { m.setMatrixAt(k, unite); m.setColorAt(k, BANDES[0]); }
  m.frustumCulled = false; m.receiveShadow = true; m.visible = false; scene.add(m);
  return { ...t, m, n, teindre(k, c) { m.setColorAt(k, c); m.instanceColor.needsUpdate = true; }, cacher(k) { t.forme[4 * k] = t.forme[4 * k + 1] = 0; t.tete[4 * k + 1] = -900; }, envoyer(haut) { m.count = haut; m.visible = haut > 0; if (haut) for (const k of noms) g.attributes[k].needsUpdate = true; } };
}

/* ---------- Boules et morceaux ---------- */
const BOULE = { tete: 'attribute float creux, chaleur;', corps: 'vFeu = vec2(chaleur, creux);' };
function lot(scene, nom, n, echelle, ombre, mat, blanche) {
  const g = geometrie(FORMES[nom], echelle, blanche), chaleur = new Float32Array(n), a = new THREE.InstancedBufferAttribute(chaleur, 1).setUsage(THREE.DynamicDrawUsage); g.setAttribute('chaleur', a);
  const m = new THREE.InstancedMesh(g, mat, n), rien = new THREE.Matrix4().makeScale(0, 0, 0), blanc = new THREE.Color(1, 1, 1);
  for (let k = 0; k < n; k++) { m.setMatrixAt(k, rien); m.setColorAt(k, blanc); }
  m.count = 0; m.instanceMatrix.setUsage(THREE.DynamicDrawUsage); m.frustumCulled = false; m.castShadow = ombre; m.receiveShadow = true; m.visible = false; scene.add(m);
  return { m, n, chaleur, sale: false, poser(k, M, feu) { m.setMatrixAt(k, M); chaleur[k] = feu; this.sale = true; }, teindre(k, c) { m.setColorAt(k, c); m.instanceColor.needsUpdate = true; },
    cacher(k) { m.setMatrixAt(k, rien); this.sale = true; }, envoyer(haut) { m.count = haut; m.visible = haut > 0; if (this.sale) { m.instanceMatrix.needsUpdate = a.needsUpdate = true; this.sale = false; } } };
}

/* ---------- Ombre au sol ----------
   Un disque posé sur ce qu'il y a dessous, sommet par sommet : il monte sur les toits, et s'interrompt là où il pendrait le long d'un mur. Large et pâle de haut, net et sombre au contact. */
const COURONNES = 6, SECTEURS = 20;
function ombres(scene, n) {
  const i = [], ro = [0], an = [0]; for (let c = 1; c <= COURONNES; c++) for (let s = 0; s < SECTEURS; s++) { ro.push(c / COURONNES); an.push(s / SECTEURS * Math.PI * 2); }
  for (let s = 0; s < SECTEURS; s++) i.push(0, 1 + (s + 1) % SECTEURS, 1 + s);
  for (let c = 0; c < COURONNES - 1; c++) for (let s = 0; s < SECTEURS; s++) { const a = 1 + c * SECTEURS + s, b = 1 + c * SECTEURS + (s + 1) % SECTEURS; i.push(a, b, a + SECTEURS, b, b + SECTEURS, a + SECTEURS); }
  const teinte = lin('bitume', 'violet', 0.12).multiplyScalar(0.35), r = hasard(61), taille = an.map((_, k) => k ? 1 + 0.05 * Math.sin(an[k] * 5) + r.entre(-0.03, 0.03) : 1);
  return Array.from({ length: n }, () => {
    const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.BufferAttribute(new Float32Array(ro.length * 3), 3).setUsage(THREE.DynamicDrawUsage)); g.setAttribute('ro', new THREE.Float32BufferAttribute(ro.map((x, k) => x * taille[k]), 1)); g.setIndex(i);
    const u = { x: { value: 0 }, teinte: { value: teinte } }, m = new THREE.Mesh(g, new THREE.ShaderMaterial({ uniforms: u, transparent: true, depthWrite: false, side: THREE.DoubleSide, polygonOffset: true, polygonOffsetFactor: -3, polygonOffsetUnits: -3,
      vertexShader: 'attribute float ro; varying float vR; varying vec3 vP; void main() { vR = ro; vP = position; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
      fragmentShader: 'uniform float x; uniform vec3 teinte; varying float vR; varying vec3 vP; void main() { vec3 n = cross(dFdx(vP), dFdy(vP)); if (abs(n.y) < 0.5 * length(n)) discard; float r = mix(0.35, 0.92, x), d = mix(0.34, 0.07, x); float a = (1.0 - smoothstep(r - d, r + d * 0.5, vR)) * mix(0.1, 0.62, x * x); if (a < 0.01) discard; gl_FragColor = vec4(teinte, a);\n#include <colorspace_fragment>\n}' }));
    m.frustumCulled = false; m.visible = false; m.renderOrder = 5; scene.add(m);
    return { m, ro, an, pas: 0, libre: true, regler(x) { u.x.value = x; m.visible = x > 0; } };
  });
}

/** Quelques sommets extrêmes d'une forme, pour son enveloppe physique. */
export function points(nom, n = 16) {
  const f = FORMES[nom], sortie = [], vus = new Set();
  for (let k = 0; k < n; k++) { const y = 1 - 2 * (k + 0.5) / n, q = Math.sqrt(1 - y * y), a = k * 2.399963, x = Math.cos(a) * q, z = Math.sin(a) * q; let m = -1e9, j = 0; for (let i = 0; i < f.p.length; i += 3) { const d = f.p[i] * x + f.p[i + 1] * y + f.p[i + 2] * z; if (d > m) { m = d; j = i; } } if (!vus.has(j)) { vus.add(j); sortie.push([f.p[j] / 8000, f.p[j + 1] / 8000, f.p[j + 2] / 8000]); } }
  return sortie;
}
export const FACES = Object.fromEntries([0, 1].map(k => ['boule' + k, new THREE.Vector3(...FORMES['casse' + k].face)]));
export const MORCEAUX = ['chiffon0', 'lambeau0', 'chiffon1', 'lambeau1'];
export function dessin(scene, { boules = 24, morceaux = 36, bandes: nb = 300, ombres: no = 12 } = {}) {
  const papier = soie('boule', BOULE), pans = soie('pans', BOULE, {}, PLIS), grosse = (nom, ombre) => lot(scene, nom, 5, 1.35, ombre, pans), lampe = new THREE.PointLight(lin('orange', 'jaune', 0.4), 0, 60, 1.4); scene.add(lampe);   // toujours là : une lampe ajoutée en jeu referait toutes les matières
  return { boules: { boule0: grosse('boule0', false), boule1: grosse('boule1', false), casse0: grosse('casse0', true), casse1: grosse('casse1', true), petite: lot(scene, 'petite', boules, 1.3, false, pans) },
    morceaux: MORCEAUX.map(k => lot(scene, k, morceaux, 0.8, true, papier, true)), bandes: bandes(scene, nb), ombres: ombres(scene, no), lampe };
}
