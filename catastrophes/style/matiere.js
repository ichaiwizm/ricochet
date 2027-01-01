/* Les matières du papier et du carton, partagées par toute la page.

   matiere(nom, couleur, options?)  'carton' | 'ondule' | 'papier' | 'soie' | 'ouate' | 'froisse'
   tranche(nom)                     le chant coupé, kraft, jamais teinté par l'instance
   dechiree(couleur)                le chant arraché, clair et fibreux
   commune()                        toutes à la fois : chaque sommet dit la sienne par l'attribut `couche`
   Sans couleur, la matière est blanche et prend celle de l'instance (InstancedMesh et BatchedMesh, `setColorAt`).

   Coordonnées `uv`, en MÈTRES pour les faces : u en travers des cannelures, v le long (donc x et y d'une plaque).
   Pour un chant : u en mètres, le même x que la face, et v de 0 à 1 dans l'épaisseur. Ainsi la vague de la tranche
   suit les cannelures de la face, et un bord parallèle aux cannelures ne montre que ses feuilles.
   Pour un chant déchiré, u suit la longueur du bord, sinon les fibres s'étirent.
   `habiller(geometrie, piece)` écrit tout cela. Les uv restent attachés à la matière au repos quand on froisse.
   Attribut `couche`, deux nombres par sommet : numero(nom), puis 0 à 1 la proximité d'une déchirure (la peau s'en va). */
import * as THREE from 'three';
import { COULEURS, hasard } from '../socle/commun.js';

const N = 1024, TUILE = 1.28, PENTE = 1.5;
/** Pas des cannelures, en mètres. Un motif `carton` est plus serré qu'un `ondule`. */
export const PAS = { carton: 0.09, ondule: 0.13 };
// image : étage dans la texture. tuile : mètres couverts (v = 1 pour un chant). brut : garde le kraft. pale : éclaircit la teinte.
const SORTES = [
  ['carton', { image: 0, tuile: [PAS.carton * 12, PAS.carton * 12], rude: 0.88 }],
  ['ondule', { image: 1, tuile: [PAS.ondule * 10, PAS.ondule * 10], rude: 0.92 }],
  ['papier', { image: 2, tuile: [TUILE, TUILE], rude: 0.94 }],
  ['soie', { image: 3, tuile: [TUILE, TUILE], rude: 0.72, passe: 0.75, plis: 1 }],
  ['ouate', { image: 4, tuile: [TUILE, TUILE], rude: 1, passe: 0.45 }],
  ['froisse', { image: 3, tuile: [TUILE, TUILE], rude: 0.9, plis: 1 }],
  ['tranche-carton', { image: 5, tuile: [PAS.carton * 8, 1], rude: 1, brut: 1 }],
  ['tranche-ondule', { image: 5, tuile: [PAS.ondule * 8, 1], rude: 1, brut: 1 }],
  ['tranche-papier', { image: 6, tuile: [TUILE, 4], rude: 1, pale: 0.55 }],
  ['dechiree', { image: 6, tuile: [TUILE, 1], rude: 1, pale: 0.9 }],
  ['kraft', { image: 0, tuile: [PAS.carton * 12, PAS.carton * 12], rude: 0.9, brut: 1 }],          // dos d'une feuille peinte
  ['kraft-ondule', { image: 1, tuile: [PAS.ondule * 10, PAS.ondule * 10], rude: 0.95, brut: 1 }], // cannelures mises à nu
];
const RANG = new Map(SORTES.map(([n], i) => [n, i]));
/** Numéro à écrire dans l'attribut `couche`. Connaît aussi 'kraft' et 'kraft-ondule', jamais teintés. */
export const numero = nom => RANG.get(nom) ?? RANG.get('papier');

/* ---------- Les sept dessins : pente (rouge, vert), clarté (bleu), fibres ou épaisseur (alpha) ---------- */
const W = N - 1;
function bruit(r, nx, ny = nx) {
  const g = Float32Array.from({ length: nx * ny }, () => r() * 2 - 1), s = new Float32Array(N * N), ix = new Int32Array(N), jx = new Int32Array(N), fx = new Float32Array(N);
  for (let x = 0; x < N; x++) { const a = x * nx / N, i = Math.floor(a), f = a - i; ix[x] = i; jx[x] = (i + 1) % nx; fx[x] = f * f * (3 - 2 * f); }
  for (let y = 0, o = 0; y < N; y++) {
    const a = y * ny / N, i = Math.floor(a), f = a - i, k = f * f * (3 - 2 * f), p = i * nx, q = ((i + 1) % ny) * nx;
    for (let x = 0; x < N; x++, o++) { const m = g[p + ix[x]], n = g[q + ix[x]], t = fx[x], h = m + (g[p + jx[x]] - m) * t; s[o] = h + (n + (g[q + jx[x]] - n) * t - h) * k; }
  }
  return s;
}
/** Brins courbes posés les uns sur les autres. `sens` : angle moyen, `ecart` : sa dispersion. */
function brins(r, h, a, { nombre, longueur, force, clarte, sens = 0, ecart = Math.PI, courbe = 0.05, larges = 0.2 }) {
  for (let n = 0; n < nombre; n++) {
    let x = r() * N, y = r() * N, t = sens + (r() * 2 - 1) * ecart; const c = (r() - 0.5) * courbe, l = longueur * (0.35 + r()), f = force * (0.4 + r()), k = clarte * (r() * 2 - 0.9), gros = r() < larges;
    for (let i = 0; i < l; i++) {
      const e = Math.sin(Math.PI * i / l), o = (y & W) * N + (x & W), b = (y & W) * N + (x + 1 & W), d = (y + 1 & W) * N + (x & W);
      h[o] += f * e; a[o] += k * e; h[b] += f * e * 0.5; h[d] += f * e * 0.5;
      if (gros) { const u = (y + 1 & W) * N + (x + 1 & W); h[u] += f * e * 0.8; h[d] += f * e * 0.3; h[b] += f * e * 0.3; a[b] += k * e * 0.7; a[d] += k * e * 0.7; }
      x += Math.cos(t); y += Math.sin(t); t += c;
    }
  }
}
const serre = (x, a, b) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); };
function dessins() {
  const r = hasard('papier et carton'), T = new Uint8ClampedArray(N * N * 4 * 7), M = N * N;
  const doux = bruit(r, 5), moyen = bruit(r, 23), fin = bruit(r, 128), grain = bruit(r, 512), long = bruit(r, 9, 180);
  const poser = (etage, faire, tuile, brinsDe = [], alpha) => {
    const h = new Float32Array(M), a = new Float32Array(M), d = new Float32Array(M);
    for (const b of brinsDe) brins(r, h, a, b);
    for (let y = 0, o = 0; y < N; y++) for (let x = 0; x < N; x++, o++) faire(o, x / N, y / N, h, a, d);
    const px = 127.5 / PENTE / (tuile[0] / N * 2), py = 127.5 / PENTE / (tuile[1] / N * 2);   // T arrondit et borne tout seul
    for (let y = 0, o = 0, q = etage * M * 4; y < N; y++) {
      const haut = (y + 1 & W) * N, bas = (y - 1 & W) * N, ici = y * N;
      for (let x = 0; x < N; x++, o++, q += 4) {
        T[q] = 127.5 + (h[ici + (x + 1 & W)] - h[ici + (x - 1 & W)]) * px; T[q + 1] = 127.5 + (h[haut + x] - h[bas + x]) * py; T[q + 2] = a[o] * 204;
        T[q + 3] = 255 * (alpha ? alpha(o, h, d) : 0.5 + fin[o] * 0.3 + moyen[o] * 0.35 + grain[o] * 0.12);
      }
    }
  };
  const tau = Math.PI * 2;
  // Carton lisse : la feuille du dessus laisse deviner les cannelures, brins couchés dans le sens de la machine.
  poser(0, (o, u, v, h, a) => { const c = Math.cos(tau * (12 * u)); h[o] += 0.0007 * c + 0.0005 * moyen[o] + 0.00012 * grain[o]; a[o] += 1 + 0.016 * c + 0.03 * doux[o] + 0.03 * moyen[o] + 0.035 * long[o] + 0.05 * grain[o]; }, [PAS.carton * 12, PAS.carton * 12],
    [{ nombre: 9000, longueur: 34, force: 0.00008, clarte: 0.09, ecart: 0.9, larges: 0.05 }, { nombre: 900, longueur: 18, force: 0.00006, clarte: -0.24, ecart: 1.4, larges: 0.1 }]);
  // Ondulé : vraies vagues, un peu écrasées par endroits.
  poser(1, (o, u, v, h, a) => { const c = Math.cos(tau * (10 * u + 0.018 * moyen[o])), e = 1 - 0.14 * serre(doux[o], 0.2, 0.9); h[o] += 0.0095 * c * e + 0.0006 * moyen[o] + 0.00012 * grain[o]; a[o] += 0.9 + 0.13 * c - 0.13 * serre(-c, 0.55, 1) + 0.03 * doux[o] + 0.035 * moyen[o] + 0.05 * grain[o]; }, [PAS.ondule * 10, PAS.ondule * 10],
    [{ nombre: 8000, longueur: 32, force: 0.00008, clarte: 0.08, ecart: 1, larges: 0.05 }, { nombre: 700, longueur: 18, force: 0.00006, clarte: -0.2, larges: 0.1 }]);
  // Papier teinté : feutre de longues fibres emmêlées, nuages très pâles dans la masse.
  poser(2, (o, u, v, h, a) => { h[o] += 0.0009 * moyen[o] + 0.00035 * fin[o] + 0.0002 * grain[o]; a[o] += 1 + 0.02 * doux[o] + 0.02 * moyen[o] + 0.035 * fin[o] + 0.06 * grain[o]; }, [TUILE, TUILE],
    [{ nombre: 12000, longueur: 30, force: 0.0001, clarte: 0.07, courbe: 0.07, larges: 0.08 }, { nombre: 900, longueur: 44, force: 0.00018, clarte: 0.2, courbe: 0.09, larges: 0.3 }]);
  // Soie et papier froissé : des plis droits qui se croisent font des facettes. Plus mince sur les arêtes.
  const plis = [[1, 2], [3, -1], [-2, 3], [4, 3], [5, -2], [1, -5], [6, 4], [-7, 3], [3, 8]].map(([a, b]) => { const n = Math.hypot(a, b); return { a, b, p: r(), w: 0.09 * r.entre(0.6, 1.3), f: TUILE / n * r.entre(0.14, 0.24) }; });
  poser(3, (o, u, v, h, a, d) => {
    let arete = 0, z = 0;
    for (let i = 0; i < plis.length; i++) { const q = plis[i], t = q.a * u + q.b * v + q.p + q.w * 2.2 * doux[o] + q.w * 0.5 * moyen[o], m = Math.abs(t - Math.floor(t) - 0.5) * 2, g = 0.55 + 0.45 * (i & 1 ? doux[o] : -doux[(o + 7 * N * 31 + 311) % M]); z += Math.sqrt(m * m + 0.0025) * q.f * g; arete = Math.max(arete, (1 - serre(m, 0, 0.07)) * g, (1 - serre(1 - m, 0, 0.05)) * g * 0.7); }
    h[o] += z + 0.0003 * fin[o]; d[o] = arete; a[o] += 0.99 + 0.07 * arete + 0.02 * moyen[o] + 0.025 * grain[o];
  }, [TUILE, TUILE], [{ nombre: 1500, longueur: 120, force: 0.00012, clarte: 0.07, courbe: 0.04 }], (o, h, d) => 0.62 + 0.14 * moyen[o] + 0.1 * fin[o] + 0.25 * d[o]);
  // Ouate : bourre et filaments en boucles.
  poser(4, (o, u, v, h, a) => { h[o] += 0.003 * moyen[o] + 0.002 * fin[o]; a[o] += 0.99 + 0.05 * moyen[o] + 0.04 * fin[o]; }, [TUILE, TUILE],
    [{ nombre: 9000, longueur: 90, force: 0.0003, clarte: 0.06, courbe: 0.1 }], (o, h) => 0.5 + 42 * h[o]);
  // Chant ondulé : deux feuilles, une vague entre elles, du noir dans les creux.
  poser(5, (o, u, v, h, a) => {
    const j = 0.02 * moyen[o], c = Math.cos(tau * (8 * u + 0.05 * doux[o])), axe = 0.5 + 0.315 * c + j, biais = Math.hypot(1, 0.315 * tau * 0.75 * Math.sin(tau * 8 * u)), dv = Math.abs(v - axe) / biais;
    const vague = 1 - serre(dv, 0.05, 0.085), feuille = 1 - serre(Math.min(v, 1 - v) + 0.5 * j, 0.115, 0.15), plein = Math.max(vague, feuille);
    const fond = 0.2 + 0.13 * serre(Math.min(dv, 0.3), 0.05, 0.3);
    h[o] = plein * (0.012 + 0.0003 * fin[o] + h[o]); a[o] = fond + (1.06 - fond + a[o] + 0.07 * fin[o] + 0.08 * grain[o] + 0.05 * moyen[o]) * plein;
  }, [PAS.carton * 8, 0.12], [{ nombre: 3000, longueur: 12, force: 0.00003, clarte: 0.1, ecart: 0.7, larges: 0.1 }]);
  // Chant déchiré : feuillets arrachés et barbes pâles.
  poser(6, (o, u, v, h, a) => { const f = v * 3.5 + 0.5 * doux[o] + 0.45 * moyen[o], m = f - Math.floor(f); h[o] += 0.003 * m * serre(1 - m, 0, 0.12) + 0.0004 * fin[o]; a[o] += 0.86 + 0.16 * serre(m, 0, 0.35) + 0.05 * moyen[o] + 0.05 * grain[o]; }, [TUILE, 0.3],
    [{ nombre: 8000, longueur: 70, force: 0.00006, clarte: 0.16, sens: Math.PI / 2, ecart: 0.9, courbe: 0.06 }]);
  const t = new THREE.DataArrayTexture(new Uint8Array(T.buffer), N, N, 7);
  t.wrapS = t.wrapT = THREE.RepeatWrapping; t.minFilter = THREE.LinearMipmapLinearFilter; t.magFilter = THREE.LinearFilter; t.generateMipmaps = true; t.anisotropy = 8; t.needsUpdate = true;
  return t;
}
let image; const papiers = { get value() { return image ??= dessins(); } };
/** Calcule les dessins tout de suite, pendant un écran d'attente, plutôt qu'à la première image. */
export const preparer = () => papiers.value;

/* ---------- Le dessin à l'écran : la matière ordinaire de three, avec nos pentes et nos teintes ---------- */
const reel = x => (x ?? 0).toFixed(4), liste = f => `vec4[${SORTES.length}](${SORTES.map(([, s]) => `vec4(${f(s).map(reel).join(',')})`).join(',')})`;
const TETE = `
uniform highp sampler2DArray uPapiers; uniform vec3 uKraft, uMoelle;
varying float vCouche, vDechire; varying vec2 vMetres;
const vec4 SORTE[${SORTES.length}] = ${liste(s => [s.image, s.tuile[0], s.tuile[1], s.rude])};
const vec4 TEINT[${SORTES.length}] = ${liste(s => [s.brut, s.pale, s.passe, s.plis])};
vec4 feuille; vec4 sorte; vec4 teint;`;
function brancher(m, nom) {
  m.defines = { ...m.defines, ...(nom ? {} : { COUCHE_SOMMET: '' }), ...(nom === 'ouate' ? { OUATE: '' } : {}) };
  const rang = { value: nom ? numero(nom) : 0 }, kraft = { value: new THREE.Color(COULEURS.kraft) }, moelle = { value: new THREE.Color(COULEURS.creme).lerp(new THREE.Color(COULEURS.kraftClair), 0.55) };
  m.onBeforeCompile = s => {
    Object.assign(s.uniforms, { uPapiers: papiers, uRang: rang, uKraft: kraft, uMoelle: moelle });
    s.vertexShader = s.vertexShader.replace('#include <common>', `#include <common>
uniform float uRang; varying float vCouche, vDechire; varying vec2 vMetres;
#ifdef COUCHE_SOMMET
attribute vec2 couche;
#endif`).replace('#include <begin_vertex>', `#include <begin_vertex>
vMetres = uv;
#ifdef COUCHE_SOMMET
vCouche = couche.x; vDechire = couche.y;
#else
vCouche = uRang; vDechire = 0.0;
#endif`);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>${TETE}`)
      .replace('#include <color_fragment>', `#include <color_fragment>
int rang = int(vCouche + 0.5); sorte = SORTE[rang]; teint = TEINT[rang];
feuille = texture(uPapiers, vec3(vMetres / sorte.yz, sorte.x));
// Grands plis en plus des petits, de biais : une longue feuille ne montre pas deux fois le même dessin.
const mat2 BIAIS = mat2(0.8, 0.6, -0.6, 0.8);
// Évaluer les dérivées avant le choix de la matière, puis ne lire les grands plis que pour la soie et le papier froissé.
vec2 plis = BIAIS * vMetres / (sorte.yz * 3.7), pliX = dFdx(plis), pliY = dFdy(plis);
if (teint.w > 0.5) {
  vec4 grands = textureGrad(uPapiers, vec3(plis, sorte.x), pliX, pliY);
  feuille.rg = 0.50196 + (feuille.rg - 0.50196) * 0.5 + (transpose(BIAIS) * (grands.rg - 0.50196)) * 0.85;
  feuille.ba = mix(feuille.ba, grands.ba, 0.5);
}
float arrache = smoothstep(0.0, 0.14, vDechire - 0.12 - 0.75 * feuille.a), nuage = texture(uPapiers, vec3(vMetres.yx / 9.7, 2.0)).b * 1.25;
diffuseColor.rgb = mix(diffuseColor.rgb, uKraft, teint.x);
diffuseColor.rgb = mix(diffuseColor.rgb, uMoelle, max(teint.y, arrache * 0.9));
float clarte = feuille.b * 1.25 * mix(1.0, nuage, 0.7);
diffuseColor.rgb *= vec3(clarte, pow(clarte, 1.06), pow(clarte, 1.14));`)
      .replace('#include <roughnessmap_fragment>', 'float roughnessFactor = mix(sorte.w, 1.0, arrache);')
      // La pente est en mètres par mètre : le relief garde sa taille quelle que soit la pièce (méthode de Mikkelsen).
      .replace('#include <normal_fragment_maps>', `
{ vec2 pente = (feuille.rg * 2.0 - 1.00392) * ${reel(PENTE)}; vec3 dx = dFdx(vViewPosition), dy = dFdy(vViewPosition);
  vec3 a = cross(dy, normal), b = cross(normal, dx); float d = dot(dx, a);
  vec3 g = sign(d) * (dot(pente, dFdx(vMetres)) * a + dot(pente, dFdy(vMetres)) * b);
  vec3 n = abs(d) * normal - g * faceDirection; if (dot(n, n) > 1e-24) normal = normalize(n); }
#ifdef OUATE
if (dot(normalize(vNormal) * faceDirection, normalize(vViewPosition)) < (feuille.a - 0.25) * 0.75) discard;
#endif`)
      // Papier de soie et ouate : le soleil de l'autre côté traverse la feuille et se colore.
      .replace('#include <lights_fragment_end>', `#include <lights_fragment_end>
#if NUM_DIR_LIGHTS > 0
if (teint.z > 0.0) { vec3 teinte = diffuseColor.rgb * mix(vec3(1.0), diffuseColor.rgb, 0.35);
  for (int i = 0; i < NUM_DIR_LIGHTS; i++) reflectedLight.directDiffuse += teinte * RECIPROCAL_PI * directionalLights[i].color * teint.z * (1.25 - feuille.a * 0.7) * smoothstep(-0.35, 1.0, -dot(normal, directionalLights[i].direction)); }
#endif`);
  };
  m.customProgramCacheKey = () => 'carton' + (nom ? 'seule' : 'commune');
  m.clone = () => brancher(new THREE.MeshStandardMaterial().copy(m), nom);   // le clonage ordinaire perdrait le branchement
  return m;
}
const gardees = new Map();
function garder(nom, couleur, { sommets = false, opacite = 1, cote } = {}) {
  const c = new THREE.Color(couleur ?? '#ffffff'), cle = [nom, c.getHexString(), sommets, opacite, cote].join();
  let m = gardees.get(cle);
  if (!m) {
    m = brancher(new THREE.MeshStandardMaterial({ color: c, metalness: 0, vertexColors: sommets, side: cote ?? (nom === 'soie' || nom === 'froisse' ? THREE.DoubleSide : THREE.FrontSide), transparent: opacite < 1, opacity: opacite }), nom);
    m.name = nom ?? 'papier et carton'; gardees.set(cle, m);
  }
  return m;
}
/** Matière partagée : ne jamais modifier le retour, demander une autre couleur ou `clone()`. `sommets: true` lit l'attribut `color`. */
export const matiere = (nom, couleur, options) => garder(RANG.has(nom) ? nom : 'papier', couleur, options);
export const tranche = (nom = 'ondule') => garder(RANG.has('tranche-' + nom) ? 'tranche-' + nom : 'tranche-papier');
export const dechiree = (couleur, options) => garder('dechiree', couleur, options);
/** Une seule matière pour tout un BatchedMesh : faces, chants et déchirures, selon l'attribut `couche`. */
export const commune = options => garder(null, undefined, options);

/** Écrit `uv` en mètres et `couche` sur la géométrie d'une pièce de Plan (repère de la pièce, arêtes vives non soudées).
    `dos` : matière de la face arrière ('kraft' pour une feuille peinte d'un seul côté). `graine` décale le dessin. */
export function habiller(geometrie, { forme = 'boite', taille = [1, 1, 1], matiere: nom = 'papier' } = {}, { graine = 1, dos = nom } = {}) {
  const p = geometrie.attributes.position, n = geometrie.attributes.normal, ancien = geometrie.attributes.uv, uv = new Float32Array(p.count * 2), couche = new Float32Array(p.count * 2), r = hasard(graine), du = r() * 8, dv = r() * 8;
  const face = numero(nom), derriere = numero(dos), chant = numero(nom === 'carton' || nom === 'ondule' ? 'tranche-' + nom : 'tranche-papier');
  for (let i = 0; i < p.count; i++) {
    const x = p.getX(i), y = p.getY(i), z = p.getZ(i), nx = Math.abs(n.getX(i)), ny = Math.abs(n.getY(i)), nz = Math.abs(n.getZ(i)); let u, v, c = face;
    if (forme === 'plaque') { if (nz > 0.7) { u = x; v = y + dv; if (n.getZ(i) < 0) c = derriere; } else { u = x; v = z / taille[2] + 0.5; c = chant; } }
    else if (forme === 'tube' && ancien && ny < 0.7) { u = ancien.getX(i) * Math.PI * taille[0]; v = y + dv; }
    else if (ny >= nx && ny >= nz) { u = x; v = z + dv; } else { u = nx > nz ? z : x; v = y + dv; }
    uv[2 * i] = u + du; uv[2 * i + 1] = v; couche[2 * i] = c;
  }
  geometrie.setAttribute('uv', new THREE.BufferAttribute(uv, 2)); geometrie.setAttribute('couche', new THREE.BufferAttribute(couche, 2));
  return geometrie;
}
