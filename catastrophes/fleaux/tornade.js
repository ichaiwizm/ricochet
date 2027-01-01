/* La tornade de papier : longues bandes de papier enroulées en spirale, paquets d'ouate en haut, poussière d'ouate au pied.

   fleau(contexte) → { id, nom, touche, lancer({p, force 0..1}), viser(p), diriger({p}), avancer(dt, t), arreter(), vider(), actif, position, force 1..3 }
   Une seule colonne d'air, calculée ici en `N` étages (centre, rayon, angle), sert à la fois au dessin et au champ de
   force : ce que le vent emporte tourne exactement dans l'entonnoir qu'on voit.
   Sens : inverse des aiguilles d'une montre vu de dessus. Un point d'angle a est en (cos a, -sin a).
   Coût : 3 appels de dessin et 2 dans l'ombre, 89 000 triangles hors ombre (relevé dans la page réunie), rien d'alloué par image hors des rayons. */
import * as THREE from 'three';
import { COULEURS, hasard } from '../socle/commun.js';
import { commune, numero } from '../style/matiere.js';

const N = 24, COQUES = 5, MORT = 7.5;
/* hauteur, rayon en haut, rayon au sol, vitesse du vent, montée, rayon des dégâts, énergie d'un coup, durée, pas */
const FORCES = [
  { H: 20, R: 5.2, r0: 0.55, vent: 11, monte: 6, degats: 3.6, energie: 5, duree: 13, allure: 5 },
  { H: 25, R: 7.4, r0: 0.8, vent: 14, monte: 7.5, degats: 5.4, energie: 9, duree: 17, allure: 5.5 },
  { H: 29.5, R: 9.8, r0: 1.15, vent: 17, monte: 9, degats: 7.6, energie: 14, duree: 21, allure: 6 },
];
const serre = (a, b, x) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); };
const melange = (a, b, k) => new THREE.Color(COULEURS[a]).lerp(new THREE.Color(COULEURS[b]), k);

/* ---------- Dessin ---------- */
const COMMUN = `
uniform vec3 uAxe[${N}]; uniform vec2 uProfil[${N}]; uniform float uT, uPas, uTour, uBas, uMort, uSol, uTaille;
attribute vec4 aA, aB; varying vec3 vPropre;
vec3 axe(float h){ float x = clamp(h, 0.0, 1.0) * ${N - 1}.0; int i = min(int(x), ${N - 2}); return mix(uAxe[i], uAxe[i + 1], x - float(i)); }
vec2 profil(float h){ float x = clamp(h, 0.0, 1.0) * ${N - 1}.0; int i = min(int(x), ${N - 2}); return mix(uProfil[i], uProfil[i + 1], x - float(i)); }
float glisse(float a, float b, float x){ float t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }   // smoothstep dans les deux sens
vec3 rayon(float a){ return vec3(cos(a), 0.0, -sin(a)); }
/* Après la mort, chaque papier est lâché à son tour : il s'écarte, tombe à la vitesse d'une feuille, et reste au sol. */
vec3 lache(vec3 p, float a, float s){ float d = max(0.0, uMort - s * 1.3), e = (1.0 - exp(-1.3 * d)) / 1.3;
  p += (rayon(a) * (2.0 + 5.0 * fract(s * 7.3)) + rayon(a + 1.57) * 5.0) * e; p.y -= (4.2 + 2.5 * fract(s * 3.7)) * (d - e);
  p.y = max(p.y, uSol + 0.06 + 0.25 * fract(s * 11.1)); return p; }
`;
/* Une bande : position.x suit la longueur (0 queue, 1 tête), position.y la largeur (-1 bas, 1 haut).
   aA = départ, longueur (part de la hauteur), angle, largeur (part de l’écart entre deux brins). aB = rayon relatif, vitesse, graine, décollement. */
const BANDE = `
varying float vDemi;
float hauteurBande(float u){ return fract(aA.x + uPas * aB.y) * (1.0 + aA.y) - aA.y * (1.0 - u); }
float largeur(float u, float h){ float s = aB.z * 40.0, r = profil(h).x;
  float bout = glisse(0.0, 0.16, u) * glisse(1.0, 0.86, u), fil = 0.8 + 0.2 * sin(u * 17.0 + s) * sin(u * 7.0 - s);
  return aA.w * 0.428 * (r + 0.5) * bout * fil * glisse(uBas, uBas + 0.05, h) * glisse(1.02, 0.94, h) * glisse(${(MORT - 0.5).toFixed(1)}, ${(MORT - 2.6).toFixed(1)}, uMort + aB.z * 1.4); }
vec3 bande(float u, float v){
  float h = hauteurBande(u), hc = clamp(h, uBas, 1.0), s = aB.z * 40.0; vec2 pr = profil(hc), su = profil(hc + 0.03);
  float a = aA.z + pr.y + uTour, w = 0.5 * largeur(u, h);
  float r = pr.x * aB.x; r *= 1.0 + 0.07 * sin(hc * 21.0 - uT * 3.1 + a) + 0.05 * sin(hc * 9.0 + a * 2.0 + uT * 1.7);
  float queue = 1.0 - u; r += aB.w * (pow(queue, 4.0) * 1.3 + pow(u, 8.0) * 0.5) * (0.2 + 0.42 * pr.x);
  vec3 dehors = rayon(a), long_ = axe(hc + 0.03) - axe(hc); long_ += dehors * (su.x - pr.x) * aB.x; long_ = normalize(long_ + vec3(0.0, 1e-4, 0.0));
  /* le bord bas s'ouvre, la feuille bombe, et le vent la fait battre */
  float ouvre = 0.16 + 0.22 * sin(u * 9.0 + s) + 0.1 * sin(u * 31.0 - uT * 9.0 + s);
  vec3 p = axe(hc) + dehors * (r + w * (-v * ouvre + 0.22 * (1.0 - v * v)) + 0.05 * w * sin(u * 70.0 + v * 2.0 + s)) + long_ * v * w;
  return lache(p, a + v * 0.02, aB.z); }
`;
/* L'ouate : des coques de plus en plus trouées autour d'une forme calculée une fois. aZone 0 nappe, 1 collier, 2 pied. */
const OUATE = `
attribute float aZone; uniform vec3 uGrand, uTourne; varying float vCoque, vUsure;
mat2 tourne(float a){ float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }
`;
const CHUTE = `
vec3 bout(vec2 q){ float s = aB.z, h = fract(aA.x + uPas * aB.y); h = aB.w > 0.5 ? h * h * 0.22 : h; h = mix(uBas, 1.0, h); vec2 pr = profil(h);
  float a = aA.z + pr.y * (aB.w > 0.5 ? 0.5 : 1.0) + uTour * 1.4, t = uT * (3.0 + 5.0 * s) * step(uMort, 0.0) + s * 50.0 + uMort * 2.5;
  float vie = glisse(0.0, 0.06, h - uBas) * glisse(1.0, 0.9, h) * glisse(0.35, 0.05, uBas); if (aB.w > 0.5) vie = glisse(0.1, 0.0, uBas) * glisse(0.2, 0.12, h);
  vie *= glisse(${(MORT - 0.3).toFixed(1)}, ${(MORT - 2).toFixed(1)}, uMort + s * 1.5);
  vec3 x = normalize(vec3(cos(t), sin(t * 0.7), sin(t))), y = normalize(cross(x, vec3(sin(s * 90.0), 0.4, cos(t * 0.4))));
  vec3 c = axe(h) + rayon(a) * (pr.x * aB.x + (aB.w > 0.5 ? 0.6 + 2.2 * s : 0.2)); c.y += 0.25;
  return lache(c, a, s) + (x * q.x * aA.y + y * q.y * aA.w) * vie + cross(x, y) * q.x * q.x * 0.35 * aA.y * vie; }
`;
function habit(genre, U) {
  const base = commune({ sommets: true, cote: genre === 'ouate' ? THREE.FrontSide : THREE.DoubleSide }), m = base.clone(); 
  // Bords doux sans tri. L'image garde son opacité pleine : sinon le blanc de la page transparaît en grain.
  if (genre !== 'chute') Object.assign(m, { alphaToCoverage: true, blending: THREE.CustomBlending, blendSrc: THREE.OneFactor, blendDst: THREE.ZeroFactor, blendSrcAlpha: THREE.ZeroFactor, blendDstAlpha: THREE.OneFactor });
  const code = { bande: BANDE, ouate: OUATE, chute: CHUTE }[genre];
  const point = {
    bande: `vec3 lieu = bande(position.x, position.y), bu = bande(position.x + 0.012, position.y) - lieu, bv = bande(position.x, position.y + 0.1) - bande(position.x, position.y - 0.1); vec3 sens = cross(bu, bv); sens = dot(sens, sens) > 1e-16 ? normalize(sens) : vec3(0.0, 1.0, 0.0);`,
    chute: `vec3 lieu = bout(position.xy), sens = cross(bout(position.xy + vec2(0.1, 0.0)) - lieu, bout(position.xy + vec2(0.0, 0.1)) - lieu); sens = dot(sens, sens) > 1e-16 ? normalize(sens) : vec3(0.0, 1.0, 0.0);`,
    ouate: `vCoque = aA.x; int zone = int(aZone + 0.5); mat2 tz = tourne(uTourne[zone]); float gz = uGrand[zone]; vec3 sens = normal; sens.xz = tz * sens.xz;
      vec3 lieu = position * gz; lieu.xz = tz * lieu.xz; lieu += sens * aA.x * (zone == 2 ? 0.7 : 0.2 * gz); lieu += zone == 2 ? uAxe[0] : uAxe[${N - 1}]; vUsure = glisse(0.3, ${(MORT - 1.5).toFixed(1)}, uMort) + (1.0 - glisse(0.0, 0.25, gz / (zone == 2 ? 1.0 : uTaille)));`,
  }[genre];
  const sommets = s => {
    Object.assign(s.uniforms, U);
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>' + COMMUN + code)
      .replace('void main() {', `void main() { ${point}`)
      .replace('#include <beginnormal_vertex>', 'vec3 objectNormal = sens;').replace('#include <begin_vertex>', 'vec3 transformed = lieu;');
  };
  m.onBeforeCompile = s => {
    base.onBeforeCompile(s);   // le papier commun : fibres, plis, déchirures
    const apres = {
      bande: `float metres = aA.y * uTaille * 9.0, demi = 0.2 * aA.w * uTaille; vMetres = vec2(position.y * demi, position.x * metres) + aB.z * 37.0;
        vDechire = 0.0; vDemi = 0.5 * largeur(position.x, hauteurBande(position.x)); vPropre = vec3(position.xy, aB.z);
        vColor.rgb = mix(vColor.rgb, ${glsl('kraftClair')}, 0.25 * glisse(0.2, 0.0, hauteurBande(position.x)));`,
      chute: 'vMetres = position.xy * 0.4 + aB.z * 20.0; vDechire = 0.0; vPropre = vec3(0.0);',
      ouate: 'vMetres = (position.xz + position.y * vec2(0.8, -0.6)) * gz; vDechire = 0.0; vPropre = vec3(position);',
    }[genre];
    s.vertexShader = s.vertexShader.replace('#include <begin_vertex>', 'vec3 transformed = lieu;').replace('#include <project_vertex>', apres + '\n#include <project_vertex>');
    sommets(s);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nvarying vec3 vPropre; ${genre === 'ouate' ? 'varying float vCoque, vUsure;' : genre === 'bande' ? 'varying float vDemi;' : ''}`).replace('#include <alphatest_fragment>', {
      // bord arraché à la main : de grandes dents, puis les fibres
      bande: `float dent = texture(uPapiers, vec3(vMetres.y / 5.0, vPropre.z * 9.0 + step(0.0, vPropre.y) * 0.37, 2.0)).b * 1.25, fibre = texture(uPapiers, vec3(vMetres / 0.9, 2.0)).a, reste = 1.0 - 0.3 * clamp((dent - 0.72) * 2.0, 0.0, 1.0) - 0.07 * fibre - abs(vPropre.y); diffuseColor.a = clamp(0.5 + reste / max(fwidth(reste), 1e-4), 0.0, 1.0); if (diffuseColor.a < 0.02) discard; diffuseColor.rgb = mix(diffuseColor.rgb, uMoelle, 0.85 * (1.0 - smoothstep(0.02, 0.05 + 0.05 * fibre, reste * vDemi)));`,
      chute: '',
      ouate: `float brin = texture(uPapiers, vec3(vMetres / 1.28, 4.0)).a, flocon = texture(uPapiers, vec3(vMetres.yx / 7.0, 4.0)).a, trou = texture(uPapiers, vec3(vMetres / 11.0, 2.0)).b;
        float meche = texture(uPapiers, vec3(vMetres.yx / 3.1, 4.0)).a, plein = brin * 0.3 + meche * 0.35 + flocon * 0.35 - (vCoque > 0.01 ? 0.3 + 0.3 * vCoque : -1.0) - vUsure * 0.9; diffuseColor.a = trou * 1.2 < vUsure ? 0.0 : clamp(0.5 + plein * 7.0, 0.0, 1.0); if (diffuseColor.a < 0.02) discard; diffuseColor.rgb = mix(diffuseColor.rgb, vColor.rgb * 0.94, 0.7) * (0.92 + 0.08 * vCoque);`,
    }[genre]);
    // une feuille mince laisse passer un peu de jour : son envers garde sa couleur
    if (genre !== 'ouate') s.fragmentShader = s.fragmentShader.replace('#include <lights_fragment_end>', '#include <lights_fragment_end>\nreflectedLight.indirectDiffuse += diffuseColor.rgb * 0.16;');
    // la lumière se perd dans l'ouate : son dessous reste clair et bleuté
    if (genre === 'ouate') s.fragmentShader = s.fragmentShader.replace('#include <emissivemap_fragment>', '#include <emissivemap_fragment>\nnormal = normalize(mix(normal, normalize(vNormal), 0.7));').replace('#include <lights_fragment_end>', '#include <lights_fragment_end>\nreflectedLight.directDiffuse *= 0.6; reflectedLight.indirectDiffuse += diffuseColor.rgb * vec3(0.27, 0.29, 0.31);');
  };
  m.customProgramCacheKey = () => 'tornade-' + genre;
  const ombre = new THREE.MeshDepthMaterial({ depthPacking: THREE.RGBADepthPacking, side: THREE.DoubleSide });
  ombre.onBeforeCompile = sommets; ombre.customProgramCacheKey = () => 'tornade-ombre-' + genre;
  return { m, ombre };
}
const glsl = nom => { const c = new THREE.Color(COULEURS[nom]); return `vec3(${[c.r, c.g, c.b].map(x => x.toFixed(4))})`; };

/** Grille rectangulaire soudée en une géométrie : f(u, v, sortie) pose un point. */
function grille(nu, nv, f) {
  const p = [], uv = [], index = [], o = [0, 0, 0, 0, 0];
  for (let j = 0; j <= nv; j++) for (let i = 0; i <= nu; i++) { f(i / nu, j / nv, o); p.push(o[0], o[1], o[2]); uv.push(o[3], o[4]); }
  for (let j = 0; j < nv; j++) for (let i = 0; i < nu; i++) { const a = j * (nu + 1) + i, b = a + 1, c = a + nu + 1, d = c + 1; index.push(a, b, c, b, d, c); }
  return { p, uv, index };
}
function exemplaires({ p, uv, index, normales, zone }, liste) {
  const g = new THREE.InstancedBufferGeometry(), n = liste.length, A = new Float32Array(n * 4), B = new Float32Array(n * 4), C = new Float32Array(n * 3), K = new Float32Array(n * 2);
  g.setAttribute('position', new THREE.Float32BufferAttribute(p, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2)); g.setIndex(index);
  g.setAttribute('normal', new THREE.Float32BufferAttribute(normales ?? new Float32Array(p.length), 3)); if (zone) g.setAttribute('aZone', new THREE.Float32BufferAttribute(zone, 1));
  liste.forEach((x, i) => { A.set(x.a, i * 4); B.set(x.b ?? [0, 0, 0, 0], i * 4); if (x.couleur) C.set([x.couleur.r, x.couleur.g, x.couleur.b], i * 3); K.set([numero(x.matiere), 0], i * 2); });
  const inst = (nom, t, k) => g.setAttribute(nom, new THREE.InstancedBufferAttribute(t, k));
  inst('aA', A, 4); inst('aB', B, 4); inst('couche', K, 2); if (liste[0].couleur) inst('color', C, 3);
  g.instanceCount = n; return g;
}
function bandes(r) {
  const teinte = nom => new THREE.Color(COULEURS[nom]), FRANCHES = ['rouge', 'bleu', 'jaune', 'orange', 'turquoise'], BRINS = 7, SUITE = 4, L = [];
  /* La peau : sept brins parallèles, également espacés, chacun fait de quatre bandes qui se suivent. Même longueur et même
     vitesse pour toutes : l'écart entre elles ne change jamais. Largeur en part de cet écart, le reste est du vide. */
  for (let b = 0; b < BRINS; b++) for (let k = 0; k < SUITE; k++) {
    const i = b * SUITE + k; L.push({ a: [(k + b * 0.43) / SUITE % 1, 0.34, b / BRINS * 6.283, r.entre(0.7, 0.9)], b: [r.entre(0.97, 1.03), 0.13, r(), r.entre(0.05, 0.25)], couleur: teinte(i % 12 === 5 ? 'creme' : FRANCHES[(b * 2 + k) % 5]), matiere: 'papier' });
  }
  for (let i = 0; i < 5; i++) L.push({ a: [i / 5, r.entre(0.12, 0.2), r() * 6.28, r.entre(0.16, 0.26)], b: [r.entre(1.14, 1.35), 0.16, r(), r.entre(0.9, 1.5)], couleur: teinte(FRANCHES[i]), matiere: 'papier' });   // lanières qui se détachent
  for (let i = 0; i < 5; i++) L.push({ a: [i / 5, 0.4, i * 2.513, 0.5], b: [0.36, 0.24, r(), 0], couleur: teinte(i % 2 ? 'turquoise' : 'bleu'), matiere: 'soie' });   // le cœur
  return exemplaires(grille(64, 4, (u, v, o) => { o[0] = u; o[1] = v * 2 - 1; o[2] = 0; o[3] = u; o[4] = v; }), L);
}
function ouate(r) {
  /* bruit de valeur lissé, échantillonné dans un repère enroulé : les bosses de l'ouate dessinent la spirale */
  const T = Float32Array.from({ length: 4096 }, () => r() * 2 - 1), val = (i, j, k) => T[((i & 15) << 8) | ((j & 15) << 4) | (k & 15)];
  const bruit = (x, y, z) => { const i = Math.floor(x), j = Math.floor(y), k = Math.floor(z), l = t => t * t * (3 - 2 * t), a = l(x - i), b = l(y - j), c = l(z - k), m = (p, q, t) => p + (q - p) * t, f = (d, e) => m(val(i, j + d, k + e), val(i + 1, j + d, k + e), a); return m(m(f(0, 0), f(1, 0), b), m(f(0, 1), f(1, 1), b), c); };
  const tout = { p: [], uv: [], index: [], normales: [], zone: [], couleur: [] }, blanc = new THREE.Color(COULEURS.blanc), sombre = melange('blanc', 'ciel', 0.25), terre = melange('blanc', 'creme', 0.6);
  const masse = (zone, nu, nv, forme) => {
    const g = grille(nu, nv, (u, v, o) => {
      const a = u * 2 * Math.PI, q = forme(a, v), e = a + q.r * q.tors, cx = q.cx ?? 0, cz = q.cz ?? 0, x = Math.cos(e) * q.r + cx * 3, z = Math.sin(e) * q.r + cz * 3;
      const b = Math.abs(bruit(x * q.pas + 7, q.y * q.pas * 1.6 + 3, z * q.pas + 5)) * 1.5 + 0.45 * bruit(x * q.pas * 2.7, q.y * q.pas * 3 + 9, z * q.pas * 2.7), k = q.r + q.nr * b * q.relief;
      o[0] = cx + Math.cos(a) * k; o[1] = q.y + q.ny * b * q.relief; o[2] = cz - Math.sin(a) * k; o[3] = u * 2 * Math.round(Math.PI * 4); o[4] = v * 14;
    });
    const t = new THREE.BufferGeometry(); t.setAttribute('position', new THREE.Float32BufferAttribute(g.p, 3)); t.setIndex(g.index); t.computeVertexNormals(); const no = t.attributes.normal.array;
    for (let j = 0; j <= nv; j++) { const x = j * (nu + 1) * 3, y = x + nu * 3; for (let k = 0; k < 3; k++) no[x + k] = no[y + k] = no[x + k] + no[y + k]; const l = Math.hypot(no[x], no[x + 1], no[x + 2]) || 1; for (let k = 0; k < 3; k++) { no[x + k] /= l; no[y + k] /= l; } }   // couture
    if (zone < 2) for (let i = 0; i <= nu; i++) { no.set([0, -1, 0], i * 3); no.set([0, 1, 0], (nv * (nu + 1) + i) * 3); }   // pôles
    const d = tout.p.length / 3; tout.index.push(...g.index.map(i => i + d)); tout.p.push(...g.p); tout.uv.push(...g.uv); tout.normales.push(...no);
    for (let i = 0; i < g.p.length / 3; i++) { tout.zone.push(zone); const c = zone === 2 ? terre : sombre.clone().lerp(blanc, serre(-0.75, 0.25, no[i * 3 + 1])); tout.couleur.push(c.r, c.g, c.b); }
  };
  /* Le nuage : des paquets d'ouate séparés, inégaux, qui tournent autour du haut de l'entonnoir. Distance, angle, hauteur et taille en unités du nuage (0,62 fois le rayon du haut), posés assez haut pour laisser voir l'évasement. */
  const paquet = (d, a0, y0, t) => { const f = r() * 6.28, l = r.entre(0.55, 0.72), cx = Math.cos(a0) * d, cz = -Math.sin(a0) * d; return (a, v) => { const s = Math.PI * v; return { r: t * Math.pow(Math.sin(s), 0.8) * (1 + 0.2 * Math.sin(2 * a + f) + 0.1 * Math.sin(3 * a - f)), y: y0 - Math.cos(s) * t * l, nr: Math.sin(s), ny: -Math.cos(s), tors: 0, relief: 0.3 * t, pas: 1.5 / t, cx, cz }; }; };
  for (let i = 0; i < 5; i++) masse(1, 32, 14, paquet(0.62, i * 1.257 + r.entre(-0.2, 0.2), r.entre(0.2, 0.34), r.entre(0.36, 0.5)));
  for (let i = 0; i < 8; i++) masse(0, 32, 14, paquet(r.entre(1.15, 1.6), i * 0.785 + r.entre(-0.22, 0.22), r.entre(0.2, 0.44), r.entre(0.26, 0.46)));
  masse(2, 72, 14, (a, v) => { const s = Math.PI * 2 * v, l = 1 + 0.22 * Math.sin(3 * a) + 0.1 * Math.sin(7 * a + 1), c = Math.cos(s), h = Math.sin(s); return { r: 1.75 * l + 0.6 * c, y: 0.3 + 0.38 * h, nr: c, ny: h, tors: 0.9, relief: 0.42, pas: 1.1 }; });
  const g = exemplaires(tout, Array.from({ length: COQUES }, (_, i) => ({ a: [i / (COQUES - 1), 0, 0, 0], matiere: 'ouate' })));
  g.setAttribute('color', new THREE.Float32BufferAttribute(tout.couleur, 3)); return g;
}
function chutes(r) {
  const vifs = ['rouge', 'jaune', 'turquoise', 'rose', 'corail'], L = [];
  for (let i = 0; i < 300; i++) { const bas = i % 5 < 2, c = i % 6 === 0 ? r.parmi(vifs) : r.parmi(['kraft', 'kraftClair', 'blanc', 'bleu', 'creme']), t = r.entre(0.12, 0.3); L.push({ a: [r(), t, r() * 6.28, t * r.entre(0.5, 1.1)], b: [bas ? 1 : r.entre(0.8, 1.7), bas ? 0.5 : r.entre(0.14, 0.22), r(), bas ? 1 : 0], couleur: new THREE.Color(COULEURS[c]), matiere: 'papier' }); }
  return exemplaires(grille(2, 1, (u, v, o) => { o[0] = u * 2 - 1; o[1] = v * 2 - 1; o[2] = 0; o[3] = u; o[4] = v; }), L);
}

/* ---------- Le fléau ---------- */
export function fleau(contexte) {
  const { scene, bus, monde, structure, ville } = contexte, r = hasard('tornade');
  const U = { uAxe: { value: Array.from({ length: N }, () => new THREE.Vector3()) }, uProfil: { value: Array.from({ length: N }, () => new THREE.Vector2()) }, uT: { value: 0 }, uPas: { value: 0 }, uTour: { value: 0 }, uBas: { value: 1 }, uMort: { value: 0 }, uSol: { value: 0 }, uTaille: { value: 7 }, uGrand: { value: new THREE.Vector3() }, uTourne: { value: new THREE.Vector3() } };
  const objet = new THREE.Group(); objet.name = 'tornade'; objet.visible = false;
  for (const [genre, g] of [['ouate', ouate(r)], ['bande', bandes(r)], ['chute', chutes(r)]]) { const { m, ombre } = habit(genre, U), x = new THREE.Mesh(g, m); x.frustumCulled = false; x.receiveShadow = genre !== 'ouate'; x.castShadow = genre !== 'chute'; x.customDepthMaterial = ombre; objet.add(x);
    if (genre === 'ouate') { x.onBeforeShadow = () => { g.instanceCount = 1; }; x.onAfterShadow = () => { g.instanceCount = COQUES; }; }   // une seule coque suffit à l'ombre
   }
  scene.add(objet);

  let F = FORCES[1], force = 2, age = 0, mort = -1, sol = 0, temps = 0, pas = 0, tour = 0, prise = 0, attente = 0, bas = 1;
  const pied = { x: 0, z: 0, vx: 0, vz: 0 }, tete = { x: 0, z: 0, vx: 0, vz: 0 }, but = { x: 0, z: 0 }, position = [0, 0, 0];
  const hauteur = (x, z) => ville?.hauteur?.(x, z) ?? 0;

  /** Les étages de la colonne : lus par le dessin et par le champ. */
  function dresser() {
    let angle = 0;
    for (let i = 0; i < N; i++) {
      const h = i / (N - 1), c = Math.pow(h, 1.35), s = Math.sin(Math.PI * h) * F.H * 0.035;
      U.uAxe.value[i].set(pied.x + (tete.x - pied.x) * c + s * Math.sin(h * 5.2 - temps * 1.15), sol + h * F.H, pied.z + (tete.z - pied.z) * c + s * Math.cos(h * 4.1 - temps * 0.9));
      const rr = F.r0 + (F.R - F.r0) * (0.36 * h + 0.64 * Math.pow(h, 2.8)); U.uProfil.value[i].set(rr, angle); angle += 2.1 * (F.H / (N - 1)) / (rr + 0.5);
    }
  }
  /** Accélération de l'air sur un corps en p qui va à v. Aspire, tourne, monte, puis lâche en haut. */
  function air(p, v, sortie, dt, corps) {
    const y = p.y - sol, h = y / F.H; if (h > 1.35 || h < -0.1) return;
    const x = Math.min(Math.max(h, 0), 1) * (N - 1), i = Math.min(N - 2, x | 0), k = x - i, A = U.uAxe.value, P = U.uProfil.value;
    const dx = p.x - (A[i].x + (A[i + 1].x - A[i].x) * k), dz = p.z - (A[i].z + (A[i + 1].z - A[i].z) * k), d = Math.hypot(dx, dz), loin = F.degats * 2.1 + 2; if (d > loin) return;
    const rp = P[i].x + (P[i + 1].x - P[i].x) * k, orbite = rp * 1.08 + 0.5, D = Math.max(d, 0.3), ex = dx / D, ez = dz / D, tx = ez, tz = -ex;
    const bord = 1 - serre(loin * 0.45, loin, d), tient = prise * bord * (corps === null ? 0.3 : 1),   // un immeuble debout ne sent que la pression : ce sont les coups qui l'ouvrent
      vx = v.x - pied.vx, vz = v.z - pied.vz, vr = vx * ex + vz * ez, vt = vx * tx + vz * tz;
    const vent = F.vent * (d < orbite ? 0.35 + 0.65 * d / orbite : Math.pow(orbite / d, 0.55)), pres = 1 - serre(orbite * 1.1 + 0.8, orbite * 1.6 + F.degats * 0.55, d);
    if (h > 0.84) { const e = 14 * tient * pres; sortie.x += ex * e + tx * e * 0.5; sortie.z += ez * e + tz * e * 0.5; sortie.y += 3 * tient; return; }   // le haut s'ouvre : tout part au loin
    const serrage = 0.8 + 0.4 * Math.sin(Math.atan2(dz, dx) * 2 + h * 7 + temps * 1.3);   // des trous d'air en laissent échapper
    const dedans = Math.max(-7, Math.min(5, (orbite - d) * 1.8)), ar = 3.5 * (dedans - vr) - Math.min(70, vt * vt / D) * serrage * pres, at = 3.2 * (vent - vt), ay = (9.81 + 3 * (F.monte - v.y)) * pres;
    sortie.x += (ex * ar + tx * at) * tient; sortie.z += (ez * ar + tz * at) * tient; sortie.y += ay * tient;
  }

  /* Les dégâts : des rayons trouvent ce qui dépasse vraiment. Le toit cède au soulèvement, la façade après un temps d'exposition. */
  const COTE = 4, expose = new Map(), rayonBas = { o: { x: 0, y: 0, z: 0 }, d: { x: 0, y: -1, z: 0 } }, rayonVent = { o: { x: 0, y: 0, z: 0 }, d: { x: 0, y: 0, z: 0 } };
  const vise = (ray, max) => monde?.w?.castRay?.(ray, max, true);
  function rayon(modele, max) { const R = monde.RAPIER?.Ray; if (!R) return -1; const t = vise(new R(modele.o, modele.d), max); return t ? t.timeOfImpact ?? t.toi : -1; }
  function arracher() {
    if (!structure || !monde) return;
    const a = r() * Math.PI * 2, d = F.degats * Math.sqrt(r()), x = pied.x + Math.cos(a) * d, z = pied.z - Math.sin(a) * d, g = hauteur(x, z), tx = -Math.sin(a), tz = -Math.cos(a), sommet = sol + 38;
    const o = rayonBas.o; o.x = x; o.y = sommet; o.z = z; const t = rayon(rayonBas, 40); if (t < 0) return; const toit = sommet - t; if (toit < g + 0.8) return;
    const cle = Math.round(x / COTE) * 512 + Math.round(z / COTE), subi = (expose.get(cle) ?? 0) + 1 - 0.55 * d / F.degats; expose.set(cle, subi);
    const e = F.energie * prise * (1 - 0.6 * (d / F.degats) ** 2);
    structure.frapper({ p: [x, toit - 0.1, z], dir: [tx * 0.55, 0.78, tz * 0.55], rayon: 1.5 + 0.35 * force, energie: e, source: 'tornade' });
    if (subi < 2.5) return;
    const y = g + 0.5 + (toit - g - 0.6) * (1 - 0.75 * r() * Math.min(1, subi / 8)), b = rayonVent; b.o.x = x - tx * 6; b.o.y = y; b.o.z = z - tz * 6; b.d.x = tx; b.d.z = tz; const q = rayon(b, 9);   // du haut vers le bas, à mesure que ça dure
    if (q >= 0) structure.frapper({ p: [b.o.x + tx * q, y, b.o.z + tz * q], dir: [tx * 0.9, 0.3, tz * 0.9], rayon: 1.3 + 0.35 * force, energie: e * 0.9, source: 'tornade' });
  }

  function finir(franc) {
    monde?.champ('tornade', null);
    if (mort < 0 && objet.visible) { mort = 0; prise = 0; bus?.dire('fleau', { id: 'tornade', phase: 'fin', p: [...position] }); }
    if (franc) objet.visible = false;
  }
  bus?.sur('remise', () => finir(true));

  const niveau = f => Math.min(3, 1 + Math.floor(Math.max(0, f) * 3));   // la jauge de 0 à 1 donne trois forces
  const moi = {
    id: 'tornade', nom: 'Tornade', touche: '2', geste: 'guide', objet, position,
    get actif() { return objet.visible && mort < 0; }, get force() { return force; },
    lancer({ p, force: f = 0.5 }) {
      if (moi.actif) return moi.viser(p);
      force = niveau(f); F = FORCES[force - 1]; age = prise = attente = pas = tour = 0; mort = -1; bas = 1; expose.clear();
      pied.x = but.x = p[0]; pied.z = but.z = p[2]; pied.vx = pied.vz = tete.vx = tete.vz = 0; const a = r() * 6.28; tete.x = p[0] + Math.cos(a) * F.H * 0.1; tete.z = p[2] + Math.sin(a) * F.H * 0.1; sol = hauteur(p[0], p[2]);
      objet.visible = true; monde?.champ('tornade', air); position[0] = p[0]; position[1] = sol; position[2] = p[2]; bus?.dire('fleau', { id: 'tornade', phase: 'debut', p: [...position] });
    },
    portee: f => FORCES[niveau(f) - 1].degats,
    diriger({ p }) { moi.viser(p); },
    viser(p) { if (moi.actif) { but.x = p[0]; but.z = p[2]; } },
    avancer(dt) {
      if (!objet.visible || dt <= 0) return;
      temps += dt; age += dt; if (mort >= 0) mort += dt; else if (age > F.duree) finir();
      if (mort > MORT) { objet.visible = false; return; }
      const vif = mort < 0 ? 1 : Math.exp(-mort * 0.9);
      // Elle hésite : tantôt elle fonce vers le but, tantôt elle traîne et tourne autour.
      const elan = 0.3 + 0.7 * serre(-0.5, 0.5, Math.sin(temps * 0.9) + 0.6 * Math.sin(temps * 2.3 + 1)), ecart = 1.1 + 0.5 * force, gx = but.x + ecart * Math.sin(temps * 1.1) - pied.x, gz = but.z + ecart * Math.sin(temps * 0.83 + 2) - pied.z, g = Math.hypot(gx, gz) || 1, va = Math.min(F.allure, g * 1.4) * elan * vif * (bas < 0.1 ? 1 : 0.2), k = 1 - Math.exp(-2.6 * dt);
      pied.vx += (gx / g * va - pied.vx) * k; pied.vz += (gz / g * va - pied.vz) * k; pied.x += pied.vx * dt; pied.z += pied.vz * dt;
      // Le nuage suit en retard : la colonne penche vers l'endroit d'où elle vient.
      const nx = pied.x - tete.x + F.H * 0.09 * Math.sin(temps * 0.37), nz = pied.z - tete.z + F.H * 0.09 * Math.cos(temps * 0.29); tete.vx += (nx * 0.9 - tete.vx * 1.7) * dt; tete.vz += (nz * 0.9 - tete.vz * 1.7) * dt; tete.x += tete.vx * dt; tete.z += tete.vz * dt;
      sol += (hauteur(pied.x, pied.z) - sol) * (1 - Math.exp(-5 * dt)); position[0] = pied.x; position[1] = sol; position[2] = pied.z;
      if (mort < 0) { bas = 1 - serre(0.5, 2.3, age); prise = serre(2, 3, age) * (1 - 0.35 * serre(F.duree - 2, F.duree, age)); }
      pas += dt * vif * (F.monte / 7.5); tour += dt * 0.9 * vif;
      dresser();
      U.uT.value = temps; U.uPas.value = pas; U.uTour.value = tour; U.uBas.value = bas; U.uMort.value = Math.max(0, mort); U.uSol.value = sol; U.uTaille.value = F.R;
      const ciel = F.R * 0.62 * serre(-0.2, 1.3, age); U.uGrand.value.set(ciel, ciel * (1 - 0.3 * serre(0, 4, mort)), F.r0 * 1.5 * serre(1.7, 2.8, age) * (1 + 0.5 * serre(0, 3, mort))); U.uTourne.value.x += 0.16 * dt * vif; U.uTourne.value.y += 0.5 * dt * vif; U.uTourne.value.z += 2.6 * dt * vif;
      if (prise > 0.3) for (attente += dt; attente > 0.09; attente -= 0.09) arracher();
    },
    arreter() { finir(); },
    vider() { finir(true); },
  };
  return moi;
}
