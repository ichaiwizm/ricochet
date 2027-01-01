/* Des centaines de feuilles de papier qui s'enroulent, se soulèvent et se déchirent, en un seul appel de dessin.
   Outil du séisme et de la grande vague. Rien ne se calcule par sommet côté page : la feuille est courbée par la puce.

   Une feuille part de son pied et avance le long de sa longueur s (0 à 1). Son angle, dans le plan avant-haut, vaut
   `angle - arc * s - rouleau * s^puissance` (4 d'office) : arc est la grande courbe, rouleau enroule surtout le bout.
   Angle 0 = vers l'avant (+z local), π/2 = vers le haut, π = vers l'arrière. */
import * as THREE from 'three';
import { commune, numero } from '../style/matiere.js';

const COL = 12, RANGS = 12;
const ENTETE = `
attribute float bord; attribute vec2 aBiais; attribute vec4 aForme, aGenre, aPlus, aSuite;   // aSuite : décalage devant, pentes de la longueur et du rouleau d'un côté à l'autre, puissance
float h1(float n) { return fract(sin(n * 91.345 + 3.7) * 4375.85); }
float dents(float u, float g) { float c = floor((u + 0.5) * ${COL}.0 + 0.5); return 0.6 * h1(c + g * 57.0) + 0.4 * (0.5 + 0.5 * sin(u * 8.0 + g * 40.0)); }
float doux1(float x) { float i = floor(x), f = x - i; f *= f * (3.0 - 2.0 * f); return mix(h1(i), h1(i + 1.0), f); }
vec3 fP, fN; vec2 fM; float fD, fB;
void feuille(vec3 q) {
  float u = q.x, g = aGenre.w, X = g * 100.0 + u * aForme.y, da, db;
  bool arrache = aPlus.z > 1.05;   // arraché : le bord se suit d'une feuille à la voisine, sans dents
  if (arrache) { da = 0.65 * doux1(X * 0.21) + 0.35 * doux1(X * 0.83 + 7.0); db = 0.65 * doux1(X * 0.17 + 31.0) + 0.35 * doux1(X * 0.71 + 57.0); } else { da = dents(u, g); db = dents(u, g + 0.37); }
  float pied = aPlus.x + aGenre.z * db, bout = 1.0 - aGenre.y * da, s = mix(pied, bout, q.y), L = aForme.x * (1.0 + aSuite.y * u), R = aGenre.x + aSuite.z * u;
  float z = 0.0, y = 0.0, ds = s / 18.0;
  for (int i = 0; i < 18; i++) { float m = (float(i) + 0.5) * ds, a = aForme.z - aForme.w * m - R * pow(max(m, 1e-4), aSuite.w); z += cos(a); y += sin(a); }
  float a = aForme.z - aForme.w * s - R * pow(max(s, 1e-4), aSuite.w); vec2 t = vec2(cos(a), sin(a));
  float creux = aPlus.y * (4.0 * u * u - 1.0);
  fN = normalize(vec3(-8.0 * aPlus.y * u / aForme.y, -t.x, t.y));
  fP = vec3(u * aForme.y, y * ds * L, z * ds * L) + vec3(0.0, -t.x, t.y) * (creux + aSuite.x - q.z * aPlus.w);
  fP.x += (aBiais.x + aBiais.y * u) * fP.z;   // la feuille se couche de côté à mesure qu'elle avance
  fM = vec2(u * aForme.y + g * 9.0, s * L + g * 5.0);
  float pres = min(aGenre.y > 0.03 ? (1.0 - q.y) * (bout - pied) * L : 9.0, aGenre.z > 0.03 ? q.y * (bout - pied) * L : 9.0);
  fD = aPlus.z * (1.0 - smoothstep(0.0, 0.55, pres)); fB = 9.0;
  if (arrache) { fM = vec2(X, s * L); fB = min(9.0, pres / (aPlus.z - 1.0)); fD = 0.0; }
  if (bord > 0.5) { fN = bord < 1.5 ? vec3(0.0, t.y, t.x) : bord < 2.5 ? vec3(0.0, -t.y, -t.x) : vec3(bord < 3.5 ? -1.0 : 1.0, 0.0, 0.0); fM = vec2(bord < 2.5 ? fM.x : fM.y, q.z); fD = 0.0; if (arrache) fB = -1.0; }
}`;

/** Une seule surface, et un chant tout autour qui donne l'épaisseur. */
function patron() {
  const p = [], b = [], c = [], i = [], papier = numero('papier'), chant = numero('dechiree');
  const point = (u, v, recul, bord) => { p.push(u - 0.5, v, recul); b.push(bord); c.push(bord ? chant : papier, 0); return b.length - 1; };
  for (let y = 0; y <= RANGS; y++) for (let x = 0; x <= COL; x++) point(x / COL, y / RANGS, 0, 0);
  const W = COL + 1; for (let y = 0; y < RANGS; y++) for (let x = 0; x < COL; x++) { const o = y * W + x; i.push(o, o + 1, o + W + 1, o, o + W + 1, o + W); }
  for (const [n, bord, f] of [[COL, 1, t => [t, 1]], [COL, 2, t => [t, 0]], [RANGS, 3, t => [0, t]], [RANGS, 4, t => [1, t]]])
    for (let k = 0; k <= n; k++) { const [u, v] = f(k / n), o = point(u, v, 0, bord); point(u, v, 1, bord); if (k < n) i.push(o, o + 1, o + 3, o, o + 3, o + 2); }
  const g = new THREE.InstancedBufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(p, 3)); g.setAttribute('normal', new THREE.Float32BufferAttribute(p.map((_, k) => k % 3 === 2 ? 1 : 0), 3));
  g.setAttribute('uv', new THREE.Float32BufferAttribute(new Float32Array(b.length * 2), 2)); g.setAttribute('bord', new THREE.Float32BufferAttribute(b, 1)); g.setAttribute('couche', new THREE.Float32BufferAttribute(c, 2));
  g.setIndex(i); return g;
}
function matieres() {
  const base = commune({ cote: THREE.DoubleSide }), m = base.clone();
  m.defines = { ...base.defines };
  m.onBeforeCompile = (s, r) => {
    base.onBeforeCompile(s, r);
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying float vB;\n' + ENTETE)
      .replace('#include <beginnormal_vertex>', 'feuille(position); vec3 objectNormal = fN;')
      .replace('#include <project_vertex>', 'transformed = fP; vMetres = fM; vDechire = fD; vB = fB;\n#include <project_vertex>');
    // Bord arraché : la limite suit les fibres, pixel par pixel, et découvre la pâte claire.
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>
varying float vB; float ha(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float no(vec2 p) { vec2 i = floor(p), f = p - i; f *= f * (3.0 - 2.0 * f); return mix(mix(ha(i), ha(i + vec2(1, 0)), f.x), mix(ha(i + vec2(0, 1)), ha(i + vec2(1, 1)), f.x), f.y); }`)
      .replace('#include <color_fragment>', `float ligne = vB < 8.0 ? vB - 0.75 * no(vMetres * vec2(0.9, 0.5)) - 0.3 * no(vMetres * vec2(3.7, 2.0)) : 9.0; if (ligne < 0.0) discard;
#include <color_fragment>`).replace('float arrache = smoothstep(0.0, 0.14, vDechire', 'float arrache = smoothstep(0.0, 0.14, max(vDechire, 1.2 * (1.0 - smoothstep(0.12, 0.5, ligne)))');
    // Le papier clair renvoie le jour dans les creux : sans cela, le dessous d'un rouleau tombe au noir.
    s.fragmentShader = s.fragmentShader.replace('#include <normal_fragment_begin>', '#include <normal_fragment_begin>\nnormal = normalize(normal + 0.5 * (viewMatrix * vec4(0.0, 1.0, 0.0, 0.0)).xyz);');
  };
  m.customProgramCacheKey = () => 'feuilles-' + base.customProgramCacheKey();
  const o = new THREE.MeshDepthMaterial({ depthPacking: THREE.RGBADepthPacking, side: THREE.DoubleSide });
  o.onBeforeCompile = s => { s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\n' + ENTETE).replace('#include <begin_vertex>', 'feuille(position); vec3 transformed = aSuite.x < 0.0 ? vec3(0.0) : fP;   // doublure du dos : la feuille qu\'elle couvre fait déjà son ombre'); };
  o.customProgramCacheKey = () => 'feuilles-ombre';
  return [m, o];
}
const Q = new THREE.Quaternion(), E = new THREE.Euler(0, 0, 0, 'YXZ'), V = new THREE.Vector3(), U = new THREE.Vector3(1, 1, 1), M = new THREE.Matrix4(), teinte = new THREE.Color();

/** feuilles(nombre) → { objet, teindre(i, couleur), poser(i, x, y, z, cap, pique, roulis, longueur, largeur, angle, arc, rouleau, penteL, penteR),
    decoupe(i, { bout, pied, debut, bombe, dechire, epaisseur, graine, decale, puissance }), cacher(i), montrer(n), envoyer() }
    `dechire` : 1 = dents déchirées ; au-delà, arraché, dents remplacées par un bord continu de `dechire - 1` mètre environ
    (graine = abscisse / 100 pour que deux voisines se suivent). Les pentes font varier longueur et rouleau sur la largeur. */
export function feuilles(nombre) {
  const g = patron(), [m, ombre] = matieres(), objet = new THREE.InstancedMesh(g, m, nombre), a = n => { const t = new THREE.InstancedBufferAttribute(new Float32Array(nombre * 4), 4).setUsage(THREE.DynamicDrawUsage); g.setAttribute(n, t); return t; };
  const forme = a('aForme'), genre = a('aGenre'), plus = a('aPlus'), suite = a('aSuite'), biais = new THREE.InstancedBufferAttribute(new Float32Array(nombre * 2), 2); g.setAttribute('aBiais', biais);
  objet.customDepthMaterial = ombre; objet.castShadow = objet.receiveShadow = true; objet.frustumCulled = false; objet.count = 0; objet.visible = false; objet.instanceMatrix.setUsage(THREE.DynamicDrawUsage);
  const zero = new THREE.Matrix4().makeScale(0, 0, 0);
  for (let i = 0; i < nombre; i++) { objet.setMatrixAt(i, zero); objet.setColorAt(i, teinte.set('#fff')); plus.setXYZW(i, 0, 0, 0, 0.1); suite.setW(i, 4); }
  return {
    objet,
    teindre(i, couleur) { objet.setColorAt(i, teinte.set(couleur)); objet.instanceColor.needsUpdate = true; },
    decoupe(i, { bout = 0.015, pied = 0, debut = 0, bombe = 0, dechire = 0, epaisseur = 0.12, graine = 0, decale = 0, puissance = 4 }) { genre.setXYZW(i, 0, bout, pied, graine); plus.setXYZW(i, debut, bombe, dechire, epaisseur); suite.setXYZW(i, decale, 0, 0, puissance); plus.needsUpdate = suite.needsUpdate = true; },
    poser(i, x, y, z, cap, pique, roulis, longueur, largeur, angle, arc, rouleau, penteL = 0, penteR = 0) {
      Q.setFromEuler(E.set(pique, cap, roulis)); objet.setMatrixAt(i, M.compose(V.set(x, y, z), Q, U));
      forme.setXYZW(i, longueur, largeur, angle, arc); genre.setX(i, rouleau); suite.setY(i, penteL); suite.setZ(i, penteR);
    },
    /** Couche la feuille de côté : tant de mètres en x par mètre vers l'avant, et sa pente sur la largeur. */
    coucher(i, cote, pente = 0) { biais.setXY(i, cote, pente); biais.needsUpdate = true; },
    cacher(i) { objet.setMatrixAt(i, zero); },
    montrer(n) { objet.count = n; objet.visible = n > 0; },
    envoyer() { objet.instanceMatrix.needsUpdate = forme.needsUpdate = genre.needsUpdate = suite.needsUpdate = true; },
  };
}
/** Le même calcul que la puce, pour savoir où est le bout d'une feuille : écrit [avant, haut] dans sortie. */
export function bout(longueur, angle, arc, rouleau, s, sortie, puissance = 4) {
  let z = 0, y = 0; const d = s / 18;
  for (let i = 0; i < 18; i++) { const m = (i + 0.5) * d, a = angle - arc * m - rouleau * m ** puissance; z += Math.cos(a); y += Math.sin(a); }
  sortie[0] = z * d * longueur; sortie[1] = y * d * longueur; return sortie;
}
/** Ce qui est posé au sol bouge avec lui : le groupe lit la secousse au moment du dessin, après la physique de l'image. */
export function auSol(scene, monde, ...objets) {
  const g = new THREE.Group(), suivre = g.updateMatrixWorld;
  g.updateMatrixWorld = function (force) { const p = monde?.secousse?.p; if (p) this.position.set(p[0], p[1], p[2]); return suivre.call(this, force); };
  g.add(...objets); scene.add(g); return g;
}
/** La hauteur du sol, retenue par mètre carré : le plan de la ville est trop long à interroger pour chaque feuille. */
export function relief(ville) {
  const D = 100, N = 2 * D + 1, h = new Float32Array(N * N).fill(NaN);
  return (x, z) => { const i = Math.round(x) + D, k = Math.round(z) + D; if (!ville?.hauteur) return 0; if (i < 0 || k < 0 || i >= N || k >= N) return ville.hauteur(x, z); const o = k * N + i; return Number.isNaN(h[o]) ? h[o] = ville.hauteur(i - D, k - D) : h[o]; };
}
/** Petits morceaux de papier qui volent puis retombent, réserve fixe : le plus ancien cède sa place. */
export function bribes(nombre, r) {
  const g = new THREE.BufferGeometry(), tour = [[-0.5, -0.3], [0.05, -0.5], [0.5, -0.12], [0.32, 0.42], [-0.2, 0.5], [-0.46, 0.14]];
  g.setAttribute('position', new THREE.Float32BufferAttribute([0, 0, 0.14, ...tour.flatMap(([x, y], i) => [x, y, i % 2 ? 0.1 : -0.06])], 3));
  g.setAttribute('uv', new THREE.Float32BufferAttribute([0, 0, ...tour.flat()], 2)); g.setAttribute('couche', new THREE.Float32BufferAttribute(Array.from({ length: 14 }, (_, i) => i % 2 ? 0 : numero('papier')), 2));
  g.setIndex(tour.flatMap((_, i) => [0, i + 1, (i + 1) % 6 + 1])); g.computeVertexNormals();
  const objet = new THREE.InstancedMesh(g, commune({ cote: THREE.DoubleSide }), nombre), zero = new THREE.Matrix4().makeScale(0, 0, 0), E2 = new THREE.Vector3();
  const p = new Float32Array(nombre * 3), v = new Float32Array(nombre * 3), e = new Float32Array(nombre), tr = new Float32Array(nombre * 2), vie = new Float32Array(nombre); let n = 0, vivants = 0;
  for (let i = 0; i < nombre; i++) { objet.setMatrixAt(i, zero); objet.setColorAt(i, teinte.set('#fff')); }
  objet.frustumCulled = false; objet.castShadow = true; objet.visible = false;
  return {
    objet,
    jeter(x, y, z, vx, vy, vz, taille, couleur) { const i = n; n = (n + 1) % nombre; p[3 * i] = x; p[3 * i + 1] = y; p[3 * i + 2] = z; v[3 * i] = vx; v[3 * i + 1] = vy; v[3 * i + 2] = vz; e[i] = taille; tr[2 * i] = r() * 6; tr[2 * i + 1] = r.entre(-7, 7); vie[i] = 1; objet.setColorAt(i, teinte.set(couleur)); objet.instanceColor.needsUpdate = true; objet.visible = true; },
    /** `sol(x, z)` arrête la bribe ; posée, elle reste huit secondes puis se replie sur elle-même. */
    avancer(dt, sol) {
      if (!objet.visible) return; vivants = 0;
      for (let i = 0; i < nombre; i++) {
        if (!vie[i]) continue; const k = 3 * i, bas = sol(p[k], p[k + 2]) + 0.06;
        if (p[k + 1] > bas) { const f = Math.exp(-dt * 0.9 / (0.4 + e[i])); v[k] *= f; v[k + 2] *= f; v[k + 1] = (v[k + 1] - 9.81 * dt) * f; p[k] += v[k] * dt; p[k + 1] = Math.max(bas, p[k + 1] + v[k + 1] * dt); p[k + 2] += v[k + 2] * dt; tr[2 * i] += tr[2 * i + 1] * dt; Q.setFromEuler(E.set(tr[2 * i], i, tr[2 * i] * 0.7)); }
        else { vie[i] = Math.max(0, vie[i] - dt / 8); Q.setFromEuler(E.set(-Math.PI / 2, 0, i, 'YXZ')); }
        const t = e[i] * Math.min(1, vie[i] * 6); if (vie[i]) { vivants++; objet.setMatrixAt(i, M.compose(V.set(p[k], p[k + 1], p[k + 2]), Q, E2.set(t, t, t))); } else objet.setMatrixAt(i, zero);
      }
      objet.instanceMatrix.needsUpdate = true; objet.visible = vivants > 0;
    },
    vider() { vie.fill(0); for (let i = 0; i < nombre; i++) objet.setMatrixAt(i, zero); objet.instanceMatrix.needsUpdate = true; objet.visible = false; },
  };
}
