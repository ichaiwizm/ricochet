/* Le ciel du studio : soleil, ombres, lumière rebondie, grande feuille de fond, nuages d'ouate.

   ciel(scene, rendu, options?) → {
     avancer(dt, t),
     ambiance(nom, duree?),         'jour' | 'meteores' | 'orage' | 'tornade' | 'seisme' | 'vague'. Durée 2,5 s, orage 0,8 ; 0 : tout de suite
     bouge(),                      force un relevé des ombres (forme déplacée par son seul dessin, invisible d'ici)
     soleil,                       la lumière ; `mesures` compte les relevés }
   options : { cote: 4096 } côté du relevé des ombres, en points.

   À appeler avant la première image : la page passe en couleurs fidèles (NeutralToneMapping) et la lecture des ombres
   de three est remplacée dans ShaderChunk, pour toute matière éclairée qui garde les `#include` d'origine.

   Deux relevés, faits seulement quand une forme qui porte ombre a changé :
   - le soleil, toute la ville, 4096² : l'ombre est nette au contact et s'élargit avec la distance à ce qui la fait ;
   - la ville vue du dessus, 1024², un relevé sur huit images au plus : assombrit le pied des murs et les rues étroites.
   Le soleil ne change jamais de place entre deux ambiances, sinon chaque fondu referait les ombres.
   Un objet qui bouge sans cesse et dont l'ombre ne compte pas doit mettre `castShadow = false`. Celui qui garde son ombre
   au soleil mais ne compte pas vu du dessus (véhicule, bateau, vague) met `userData.dessus = false` : il n'y est ni dessiné
   ni suivi. Les caméras des relevés s'appellent 'soleil' et 'dessus' (quatrième argument de `onBeforeShadow`).

   Coût : chaque relevé redessine les formes qui portent ombre, une fois. Mémoire : 80 Mo en 4096 (45 en 3072), 5 pour le
   dessus. Lecture : 24 points par pixel au soleil, 42 dans une ombre ou son bord. Temps sur le Mac : pas mesuré. */
import * as THREE from 'three';
import { COULEURS, hasard } from '../socle/commun.js';

const SOLEIL = new THREE.Vector3(-0.53, 0.58, 0.62).normalize();
const VILLE = new THREE.Box3(new THREE.Vector3(-60, -2, -70), new THREE.Vector3(60, 34, 50));
const RAYON = 190, CENTRE_Z = -10, HAUT_FILS = 150;   // feuille de fond, en mètres
const COUCHES = 5;
const couleur = (a, b = a, t = 0) => new THREE.Color(COULEURS[a]).lerp(new THREE.Color(COULEURS[b]), t);

const pale = (a, b, t, part, vers = 'blanc') => couleur(a, b, t).lerp(new THREE.Color(COULEURS[vers]), part);
// La maquette garde la même teinte de lumière partout : un fléau colore le fond et baisse la force, jamais les feuilles.
const LUMIERE = couleur('ciel', 'blanc', 0.6), REBOND = couleur('creme', 'blanc', 0.35);

/* ---------- Ambiances ----------
   Fond pâle et calme : le vide autour des tours met le fléau en avant. Deux reliefs au plus, clairs, au ras de l'horizon.
   Lumières : [couleur, force]. `feuille` : haut, milieu, bas. `mollesse` : largeur des ombres, 1 = soleil franc.
   `couches` : papiers découpés posés devant la feuille, du plus loin au plus proche :
   [forme, sens (1 monte du bas, -1 pend du haut), hauteur, relief, nombre de découpes sur le tour, vitesse, couleur] */
const VAGUE = 0, FESTON = 1, DENTS = 2, FLAMME = 3, CRETE = 4;
const AMBIANCES = {
  jour: {
    soleil: [couleur('creme', 'blanc', 0.6), 3.78], voute: [couleur('ciel', 'blanc', 0.55), 1.95], sol: couleur('creme', 'blanc', 0.35), appoint: [couleur('creme'), 0.45],
    feuille: [couleur('ciel'), couleur('ciel', 'blanc', 0.16), couleur('ciel', 'blanc', 0.36)], nuage: [couleur('blanc', 'ciel', 0.12), couleur('ciel', 'gris', 0.35)],
    brume: [110, 620], mollesse: 1, ombre: 0.94, vent: 0.35, secousse: 0, descente: 0, lisere: 0.3, couches: [],
  },
  meteores: {
    soleil: [couleur('creme', 'blanc', 0.5), 3.6], voute: [LUMIERE, 1.85], sol: REBOND, appoint: [couleur('creme'), 0.5],
    feuille: [pale('orange', 'creme', 0.5, 0.25), pale('orange', 'creme', 0.68, 0.3), pale('orange', 'creme', 0.8, 0.35)], nuage: [couleur('blanc'), couleur('creme', 'rose', 0.5)],
    brume: [110, 620], mollesse: 1.1, ombre: 0.92, vent: 0.7, secousse: 0, descente: 0, lisere: 0.3,
    couches: [[FLAMME, 1, 15, 10, 31, 0.02, pale('orange', 'creme', 0.5, 0.3)], [FLAMME, 1, 11, 7, 41, -0.03, pale('corail', 'creme', 0.5, 0.25)]],
  },
  // Ardoise : l'éclair doit y trancher. Il tombe une seconde après le début, d'où l'entrée rapide.
  orage: {
    duree: 0.8,
    soleil: [couleur('blanc', 'ciel', 0.3), 1], voute: [couleur('blanc', 'ciel', 0.35), 0.8], sol: REBOND, appoint: [couleur('creme'), 0.15],
    feuille: [couleur('bleuFonce', 'bitume', 0.62), pale('bleuFonce', 'bitume', 0.5, 0.08, 'ciel'), pale('bleuFonce', 'bitume', 0.45, 0.26, 'ciel')], nuage: [couleur('gris', 'ciel', 0.4), couleur('bitume', 'bleuFonce', 0.45)],
    brume: [110, 620], mollesse: 4.5, ombre: 0.8, vent: 1.6, secousse: 0, descente: 5, lisere: 0.3,
    couches: [[FESTON, 1, 14, 9, 23, 0.03, pale('bleuFonce', 'bitume', 0.45, 0.18, 'ciel')], [FESTON, 1, 11, 6, 31, -0.04, pale('bleuFonce', 'bitume', 0.45, 0.1, 'ciel')]],
  },
  tornade: {
    soleil: [couleur('creme', 'blanc', 0.75), 3.25], voute: [LUMIERE, 1.75], sol: REBOND, appoint: [couleur('creme'), 0.4],
    feuille: [pale('vertFonce', 'ciel', 0.72, 0.1), pale('vert', 'ciel', 0.76, 0.2), pale('vert', 'ciel', 0.8, 0.4)], nuage: [couleur('blanc'), couleur('gris', 'ciel', 0.45)],
    brume: [110, 620], mollesse: 1.8, ombre: 0.88, vent: 3.4, secousse: 0, descente: 2, lisere: 0.3,
    couches: [[CRETE, 1, 15, 9, 17, 0.5, pale('vert', 'ciel', 0.68, 0.22)], [CRETE, 1, 11, 7, 23, 0.8, pale('vertFonce', 'ciel', 0.66, 0.18)]],
  },
  seisme: {
    soleil: [couleur('creme', 'blanc', 0.55), 3.55], voute: [LUMIERE, 1.85], sol: REBOND, appoint: [couleur('creme'), 0.45],
    feuille: [pale('rose', 'creme', 0.5, 0.3), pale('rose', 'creme', 0.62, 0.4), pale('rose', 'creme', 0.75, 0.5)], nuage: [couleur('blanc'), couleur('gris', 'rose', 0.5)],
    brume: [110, 620], mollesse: 1, ombre: 0.94, vent: 0.5, secousse: 1, descente: 0, lisere: 0.3,
    couches: [[DENTS, 1, 15, 9, 43, 0, pale('rose', 'creme', 0.35, 0.3)], [DENTS, 1, 11, 7, 53, 0, pale('kraftClair', 'rose', 0.45, 0.4)]],
  },
  vague: {
    soleil: [couleur('creme', 'blanc', 0.75), 3.45], voute: [LUMIERE, 1.85], sol: REBOND, appoint: [couleur('creme'), 0.45],
    feuille: [pale('turquoise', 'ciel', 0.6, 0.12), pale('turquoise', 'ciel', 0.72, 0.22), pale('turquoise', 'ciel', 0.8, 0.4)], nuage: [couleur('blanc', 'ciel', 0.12), couleur('gris', 'ciel', 0.5)],
    brume: [110, 620], mollesse: 1.3, ombre: 0.92, vent: 1.2, secousse: 0, descente: 0, lisere: 0.5,
    couches: [[CRETE, 1, 15, 9, 21, 0.1, pale('turquoise', 'ciel', 0.58, 0.18)], [CRETE, 1, 11, 7, 27, 0.17, pale('turquoise', 'ciel', 0.46, 0.18)]],
  },
};
/* Une ambiance tient dans une suite de nombres : le fondu les rapproche tous, sans rien allouer. */
const TEINTES = ['soleil', 'voute', 'sol', 'appoint', 'haut', 'milieu', 'bas', 'nuage', 'nuageOmbre'];
const NOMBRES = ['iSoleil', 'iVoute', 'iAppoint', 'brumePres', 'brumeLoin', 'mollesse', 'ombre', 'vent', 'secousse', 'descente', 'lisere'];
const RANG = Object.fromEntries([...TEINTES.map((n, i) => [n, i * 3]), ...NOMBRES.map((n, i) => [n, TEINTES.length * 3 + i])]);
for (const a of Object.values(AMBIANCES)) {
  const c = [a.soleil[0], a.voute[0], a.sol, a.appoint[0], ...a.feuille, ...a.nuage];
  a.valeurs = Float32Array.from([...c.flatMap(x => x.toArray()), a.soleil[1], a.voute[1], a.appoint[1], ...a.brume, a.mollesse, a.ombre, a.vent, a.secousse, a.descente, a.lisere]);
}

/* ---------- Ombres ---------- */
const nombre = x => x.toFixed(4);
/** Remplace la lecture des ombres de three. `b` : largeur, hauteur et profondeur du relevé du soleil ; `h` : celui du dessus. */
function lireLesOmbres(b, h) {
  const C = THREE.ShaderChunk;
  C.lireOmbresOrigine ??= C.shadowmap_pars_fragment; C.eclairerOrigine ??= C.lights_fragment_begin;
  C.shadowmap_pars_fragment = C.lireOmbresOrigine + /* glsl */`
#if defined( USE_SHADOWMAP ) && NUM_DIR_LIGHT_SHADOWS > 0 && defined( SHADOWMAP_TYPE_BASIC )
  const vec3 CARTON_SOLEIL = vec3( ${[b.l, b.h, b.p].map(nombre)} );
  const vec3 CARTON_DESSUS = vec3( ${[h.l, h.h, h.p].map(nombre)} );
  // Grain attaché à la surface, jamais à l'écran : sa maille double quand on s'éloigne.
  float cartonTour( vec2 metres ) {
    float maille = exp2( ceil( log2( max( 0.04, length( fwidth( metres ) ) ) ) ) );
    vec2 q = floor( metres / maille );
    return fract( 52.9829189 * fract( dot( q, vec2( 0.06711056, 0.00583715 ) ) ) ) * 6.2831853;
  }
  vec2 cartonDisque( int i, float n, float tour ) { float a = float( i ) * 2.3999632 + tour; return sqrt( ( float( i ) + 0.5 ) / n ) * vec2( cos( a ), sin( a ) ); }
  float cartonOmbre( sampler2D carte, float largeur, float force, vec4 lieu, float incidence ) {
    vec3 p = lieu.xyz, dx = dFdx( p ), dy = dFdy( p );
    float tour = cartonTour( p.xy * CARTON_SOLEIL.xy );
    // La lumière diffuse vaut déjà zéro sur le dos. Conserver les dérivées
    // avant la bifurcation, ainsi que le calcul complet du vernis et du tissu.
    #if defined( STANDARD ) && ! defined( USE_CLEARCOAT ) && ! defined( USE_SHEEN )
      if ( incidence <= 0.0 ) return 1.0;
    #endif
    // Pente de la surface vue du soleil : sans elle, une ombre large se poserait sur sa propre face.
    float det = dx.x * dy.y - dx.y * dy.x;
    vec2 pente = abs( det ) < 1e-14 ? vec2( 0.0 ) : vec2( dy.y * dx.z - dx.y * dy.z, dx.x * dy.z - dy.x * dx.z ) / det;
    vec2 borne = 5.0 * CARTON_SOLEIL.xy / CARTON_SOLEIL.z; pente = clamp( pente, - borne, borne );
    if ( any( lessThan( p.xy, vec2( 0.0 ) ) ) || any( greaterThan( p.xy, vec2( 1.0 ) ) ) || p.z > 1.0 ) return 1.0;
    float marge = 0.045 / CARTON_SOLEIL.z, angle = 0.055 * largeur, champ = min( 0.3 + 1.1 * largeur, 3.5 );
    float somme = 0.0, touches = 0.0;
    for ( int i = 0; i < 10; i ++ ) {
      // Serré au centre : un débord mince ne passe pas entre deux points.
      float q = float( i ) / 9.0, a = float( i ) * 2.3999632;
      vec2 o = champ * q * sqrt( q ) * vec2( cos( a ), sin( a ) ) / CARTON_SOLEIL.xy;
      float ecart = p.z + dot( pente, o ) - marge - textureLod( carte, p.xy + o, 0.0 ).r;
      if ( ecart > 0.0 ) { somme += ecart; touches += 1.0; }
    }
    if ( touches < 0.5 ) return 1.0;
    float rayon = clamp( somme / touches * CARTON_SOLEIL.z * angle, 0.05, champ ), vu = 0.0;
    if ( rayon < 0.13 ) {
      // Au contact : seize points voisins pondérés, bord net et lisse, sans escalier.
      vec2 cote = vec2( textureSize( carte, 0 ) ), c = p.xy * cote - 0.5, f = fract( c ); ivec2 k = ivec2( floor( c ) ), fin = ivec2( cote ) - 1;
      vec4 px = vec4( 1.0 - f.x, 1.0, 1.0, f.x ) / 3.0, py = vec4( 1.0 - f.y, 1.0, 1.0, f.y ) / 3.0;
      for ( int j = 0; j < 4; j ++ ) for ( int i = 0; i < 4; i ++ ) {
        vec2 o = ( vec2( i, j ) - 1.0 - f ) / cote;
        vu += px[ i ] * py[ j ] * step( p.z + dot( pente, o ) - marge, texelFetch( carte, clamp( k + ivec2( i, j ) - 1, ivec2( 0 ), fin ), 0 ).r );
      }
      return mix( 1.0, vu, force );
    }
    for ( int i = 0; i < 18; i ++ ) {
      vec2 o = cartonDisque( i, 18.0, tour * 0.04 ) * rayon / CARTON_SOLEIL.xy;
      vu += step( p.z + dot( pente, o ) - marge, textureLod( carte, p.xy + o, 0.0 ).r );
    }
    return mix( 1.0, vu / 18.0, force );
  }
  // Part du ciel cachée par les voisins, lue dans la ville vue du dessus (relevé en miroir, voir plus bas).
  float cartonCache( sampler2D carte, vec3 n, vec4 lieu ) {
    vec3 p = lieu.xyz;
    if ( any( lessThan( p.xy, vec2( 0.0 ) ) ) || any( greaterThan( p.xy, vec2( 1.0 ) ) ) ) return 0.0;
    float tour = 0.05 * cartonTour( p.xy * CARTON_DESSUS.xy + p.z * CARTON_DESSUS.z ), cache = 0.0;
    for ( int i = 0; i < 14; i ++ ) {
      float a = float( i ) * 2.3999632 + tour, r = 0.25 + 6.0 * ( float( i ) + 0.5 ) / 14.0;
      vec2 o = r * vec2( cos( a ), sin( a ) ) + n.xz * 0.4;
      float monte = ( p.z - textureLod( carte, p.xy - o / CARTON_DESSUS.xy, 0.0 ).r ) * CARTON_DESSUS.z - 0.06;
      if ( monte > 0.0 ) { vec3 v = vec3( o.x, monte, o.y ); cache += max( 0.0, dot( n, v ) ) / length( v ); }
    }
    return min( 1.0, cache / 9.1 );
  }
#endif`;
  const appel = 'getShadow( directionalShadowMap[ i ], directionalLightShadow.shadowMapSize, directionalLightShadow.shadowIntensity, directionalLightShadow.shadowBias, directionalLightShadow.shadowRadius, vDirectionalShadowCoord[ i ] )';
  const voute = 'irradiance += getHemisphereLightIrradiance( hemisphereLights[ i ], geometryNormal );\n\t\t}\n\t\t#pragma unroll_loop_end\n\t#endif';
  const suite = C.eclairerOrigine;
  if (!suite.includes(appel) || !suite.includes(voute)) throw new Error('ciel : three a changé, la lecture des ombres ne se pose plus');
  C.lights_fragment_begin = suite
    .replace(appel, `\n#if defined( SHADOWMAP_TYPE_BASIC ) && UNROLLED_LOOP_INDEX == 0\n cartonOmbre( directionalShadowMap[ i ], directionalLightShadow.shadowRadius, directionalLightShadow.shadowIntensity, vDirectionalShadowCoord[ i ], dot( geometryNormal, directLight.direction ) )\n#elif defined( SHADOWMAP_TYPE_BASIC ) && UNROLLED_LOOP_INDEX == 1\n 1.0\n#else\n ${appel}\n#endif\n`)
    // L'ombre du ciel garde une part chaude : le papier d'en face renvoie sa lumière.
    .replace(voute, `${voute}\n\t#if defined( USE_SHADOWMAP ) && NUM_DIR_LIGHT_SHADOWS > 1 && defined( SHADOWMAP_TYPE_BASIC )\n\t\tif ( receiveShadow ) irradiance *= mix( vec3( 1.0 ), vec3( 0.36, 0.3, 0.29 ), cartonCache( directionalShadowMap[ 1 ], transformNormalByInverseViewMatrix( geometryNormal, viewMatrix ), vDirectionalShadowCoord[ 1 ] ) );\n\t#endif`);
}
/** Cadre le relevé du soleil au plus juste : essaie les inclinaisons et garde la plus petite. */
function cadrer(lampe) {
  const centre = VILLE.getCenter(new THREE.Vector3()), x = new THREE.Vector3(), y = new THREE.Vector3(), c = new THREE.Vector3(), base = new THREE.Vector3(0, 1, 0).cross(SOLEIL).normalize();
  let mieux = null;
  for (let k = 0; k < 45; k++) {
    x.copy(base).applyAxisAngle(SOLEIL, k * Math.PI / 90); y.crossVectors(SOLEIL, x);
    const b = [1e9, -1e9, 1e9, -1e9, 1e9, -1e9];
    for (let i = 0; i < 8; i++) {
      c.set(i & 1 ? VILLE.max.x : VILLE.min.x, i & 2 ? VILLE.max.y : VILLE.min.y, i & 4 ? VILLE.max.z : VILLE.min.z).sub(centre);
      [x, y, SOLEIL].forEach((a, j) => { const v = c.dot(a); b[j * 2] = Math.min(b[j * 2], v); b[j * 2 + 1] = Math.max(b[j * 2 + 1], v); });
    }
    const aire = (b[1] - b[0]) * (b[3] - b[2]);
    if (!mieux || aire < mieux.aire) mieux = { aire, b, haut: y.clone() };
  }
  const { b, haut } = mieux, recul = b[5] + 5, k = lampe.shadow.camera;
  lampe.position.copy(centre).addScaledVector(SOLEIL, recul); lampe.target.position.copy(centre); k.up.copy(haut);
  Object.assign(k, { left: b[0] - 1, right: b[1] + 1, bottom: b[2] - 1, top: b[3] + 1, near: 1, far: recul - b[4] + 1 }); k.updateProjectionMatrix();
  return { l: k.right - k.left, h: k.top - k.bottom, p: k.far - k.near };
}
/** La ville vue du dessus. Le cadre est en miroir : three dessine les dos dans ses relevés, le miroir rend les toits. */
function dessus(lampe) {
  const c = VILLE.getCenter(new THREE.Vector3()), l = 132, h = 132, k = lampe.shadow.camera;
  lampe.position.set(c.x, 60, c.z); lampe.target.position.set(c.x, 0, c.z); k.up.set(0, 0, -1);
  Object.assign(k, { left: l / 2, right: -l / 2, bottom: -h / 2, top: h / 2, near: 1, far: 66 }); k.updateProjectionMatrix();
  return { l, h, p: 65 };
}
/** Three joint à chaque relevé une image en couleurs dont rien ne se sert : la réduire d'un facteur quatre. */
function alleger(ombre) {
  const a = ombre.map, n = new THREE.WebGLRenderTarget(a.width, a.height, { format: THREE.RedFormat, minFilter: THREE.NearestFilter, magFilter: THREE.NearestFilter });
  const d = n.depthTexture = new THREE.DepthTexture(a.width, a.height, THREE.UnsignedIntType);
  d.format = THREE.DepthFormat; d.minFilter = d.magFilter = THREE.NearestFilter; d.compareFunction = null; d.name = a.depthTexture.name;
  a.depthTexture.dispose(); a.dispose(); ombre.map = n; ombre.needsUpdate = true;
}
/** Un nombre qui change dès qu'une forme qui porte ombre bouge, apparaît, disparaît ou se déforme. */
const VU_DU_DESSUS = 30;   // calque réservé à la vue du dessus
let trace = 0, traceDessus = 0, rang = 0;
function suivre(o) {
  if (!o.visible) return;
  if (o.castShadow && o.geometry) {
    const avant = trace; trace = 0;
    const e = o.matrixWorld.elements, p = o.geometry.attributes.position, k = 1 + (++rang % 89) * 0.37;
    trace += k * (o.id + e[0] * 3.1 + e[1] * 5.3 + e[2] * 7.7 + e[4] * 11.9 + e[5] * 13.1 + e[6] * 17.3 + e[8] * 19.7 + e[9] * 23.3 + e[10] * 29.9 + e[12] * 31.1 + e[13] * 37.7 + e[14] * 41.3);
    trace += k * (o.geometry.id * 1.3 + (p?.isInterleavedBufferAttribute ? p.data.version : p?.version ?? 0) * 43.7 + Math.min(o.geometry.drawRange.count, 1e8));
    // La pose des morceaux passe aussi par une texture. Elle peut changer
    // sans modifier ni la matrice du lot ni ses attributs de géométrie.
    trace += k * (o.userData.versionPose ?? 0) * 67.7;
    if (o.isInstancedMesh) trace += k * (o.instanceMatrix.version * 47.1 + o.count * 53.9);
    if (o.isBatchedMesh) trace += k * ((o._matricesTexture?.version ?? 0) * 59.3 + o.instanceCount * 61.7 + (o._visibilityChanged ? 1 : 0));
    if (o.isSkinnedMesh) for (const s of o.skeleton.bones) { const m = s.matrixWorld.elements; trace += k * (m[0] * 3.3 + m[6] * 7.1 + m[12] * 67.1 + m[13] * 71.3 + m[14] * 73.7); }
    if (o.userData.dessus === false) o.layers.disable(VU_DU_DESSUS); else { o.layers.enable(VU_DU_DESSUS); traceDessus += trace; }
    trace += avant;
  }
  for (const f of o.children) suivre(f);
}

/* ---------- Grande feuille de fond ---------- */
function feuille() {
  // Posée au sol sous la mer, relevée en congé, droite, puis refermée très haut au-dessus de la ville.
  const profil = [[0, -1.8], [110, -1.8], [150, -1.8]];
  for (let i = 1; i <= 8; i++) { const a = i / 8 * Math.PI / 2; profil.push([150 + 40 * Math.sin(a), -1.8 + 34 * (1 - Math.cos(a))]); }
  profil.push([RAYON, 60], [RAYON, 95]);
  for (let i = 1; i <= 8; i++) { const a = i / 8 * Math.PI / 2; profil.push([RAYON * Math.cos(a), 95 + 100 * Math.sin(a)]); }
  const g = new THREE.LatheGeometry(profil.map(p => new THREE.Vector2(...p)), 72);
  const u = {
    haut: { value: new THREE.Color() }, milieu: { value: new THREE.Color() }, bas: { value: new THREE.Color() }, mer: { value: couleur('mer') }, ame: { value: couleur('blanc') }, lisere: { value: 0.3 },
    decoupe: { value: Array.from({ length: COUCHES }, () => new THREE.Vector4(0, 0, 1, 1)) },   // hauteur, relief, nombre, sens (0 : rien)
    glisse: { value: new Float32Array(COUCHES) }, forme: { value: new Int32Array(COUCHES) }, teinte: { value: Array.from({ length: COUCHES }, () => new THREE.Color()) },
  };
  const m = new THREE.ShaderMaterial({
    name: 'feuille de fond', side: THREE.DoubleSide, uniforms: u,
    vertexShader: 'varying vec3 lieu; void main() { lieu = position; gl_Position = projectionMatrix * modelViewMatrix * vec4( position, 1.0 ); }',
    fragmentShader: /* glsl */`
      varying vec3 lieu;
      uniform vec3 haut, milieu, bas, mer, ame, teinte[ ${COUCHES} ]; uniform vec4 decoupe[ ${COUCHES} ]; uniform float glisse[ ${COUCHES} ], lisere; uniform int forme[ ${COUCHES} ];
      #include <common>
      float sort( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
      float doux( vec2 p ) { vec2 i = floor( p ), f = fract( p ); f *= f * ( 3.0 - 2.0 * f ); return mix( mix( sort( i ), sort( i + vec2( 1, 0 ) ), f.x ), mix( sort( i + vec2( 0, 1 ) ), sort( i + 1.0 ), f.x ), f.y ); }
      // Contour de la découpe, de 0 à 1, à l'angle a (un tour = 1).
      float contour( int genre, float n, float a, float graine ) {
        float x = a * n, f = fract( x ), g = 0.55 + 0.45 * sort( vec2( mod( floor( x ), n ), graine ) ), y;
        if ( genre == ${VAGUE} ) return 0.5 + 0.34 * sin( x * 6.2831853 ) + 0.16 * sin( x * 12.566371 + 1.3 );
        if ( genre == ${FESTON} ) return g * sqrt( max( 0.0, 1.0 - pow( 2.0 * f - 1.0, 2.0 ) ) );
        if ( genre == ${DENTS} ) { float s = 0.3 + 0.4 * sort( vec2( mod( floor( x ), n ), graine + 9.0 ) ); return g * ( f < s ? f / s : ( 1.0 - f ) / ( 1.0 - s ) ); }
        if ( genre == ${FLAMME} ) { y = f < 0.64 ? f / 0.64 : ( 1.0 - f ) / 0.36; return g * pow( y, f < 0.64 ? 1.9 : 1.25 ); }
        y = f < 0.8 ? pow( f / 0.8, 2.1 ) : sqrt( max( 0.0, 1.0 - pow( ( f - 0.8 ) / 0.2, 2.0 ) ) );   // crête de vague
        return ( 0.7 + 0.3 * g ) * y;
      }
      void main() {
        float tour = atan( lieu.x, - lieu.z ) / 6.2831853 + 0.5, y = lieu.y, x = tour * ${nombre(2 * Math.PI * RAYON)}, pixel = max( fwidth( y ), 0.02 );
        vec3 c = mix( bas, milieu, smoothstep( 4.0, 46.0, y ) ); c = mix( c, haut, smoothstep( 40.0, 125.0, y ) );
        float bord = min( fwidth( x ), 1.0 ), large = 1.0;
        for ( int i = 0; i < ${COUCHES}; i ++ ) {
          vec4 d = decoupe[ i ]; if ( d.w == 0.0 ) continue;
          float g = float( i ) * 7.0 + 3.0, a = tour + glisse[ i ], h = d.x + d.y * contour( forme[ i ], d.z, a, g ) * d.w + 0.5 * ( doux( vec2( x * 0.35, g ) ) - 0.5 );
          float h2 = d.x + d.y * contour( forme[ i ], d.z, a + 0.0006, g ) * d.w;
          float pente = ( h2 - ( d.x + d.y * contour( forme[ i ], d.z, a, g ) * d.w ) ) / ${nombre(0.0006 * 2 * Math.PI * RAYON)};
          float ecart = ( h - y ) * d.w, dedans = ecart / sqrt( 1.0 + min( pente * pente, 12.0 ) ), dehors = max( 0.0, - ecart ) / sqrt( 1.0 + min( pente * pente, 1.5 ) );              // mètres à l'intérieur du papier
          float ombre = exp( - dehors / 2.6 ) * 0.1 + exp( - dehors / 0.7 ) * 0.08;
          c *= 1.0 - ombre * vec3( 0.85, 1.0, 1.0 );                                              // ombre du papier sur celui de derrière
          vec3 t = teinte[ i ] * ( 0.97 + 0.06 * smoothstep( 0.0, 22.0, dedans ) );
          t = mix( mix( teinte[ i ], ame, 0.15 + 0.65 * luminance( teinte[ i ] ) ), t, smoothstep( lisere - pixel, lisere + pixel, dedans ) );
          c = mix( c, t, smoothstep( - pixel, pixel, dedans ) );
        }
        // Papier : longues ondulations presque effacées, nuages dans la pâte, fibres.
        float pate = 0.018 * ( doux( vec2( x, y ) * 0.045 ) - 0.5 ) + 0.02 * ( doux( vec2( x, y ) * 0.5 ) - 0.5 ) * smoothstep( 1.2, 0.3, pixel ) + 0.03 * ( doux( vec2( x * 3.0, y * 5.0 ) ) - 0.5 ) * smoothstep( 0.35, 0.1, pixel );
        // La lampe du studio éclaire surtout la gauche, à mi-hauteur.
        float lampe = exp( - pow( ( tour - 0.44 ) * 5.0, 2.0 ) - pow( ( y - 42.0 ) / 75.0, 2.0 ) );
        c *= 0.955 + 0.075 * lampe + pate;
        c = mix( mer * 0.86, c * mix( 0.94, 1.0, smoothstep( 0.0, 16.0, y ) ), smoothstep( - 1.7, 0.6, y ) );
        gl_FragColor = vec4( c, 1.0 );
        #include <tonemapping_fragment>
        #include <colorspace_fragment>
      }`,
  });
  const o = new THREE.Mesh(g, m); o.position.z = CENTRE_Z; o.name = 'feuille de fond'; o.matrixAutoUpdate = false; o.updateMatrix(); o.frustumCulled = false;
  // Les façades et la rue masquent le papier du fond avant de le peindre.
  o.renderOrder = 100; m.depthFunc = THREE.LessDepth;
  return { o, u };
}

/* ---------- Nuages d'ouate : un vrai volume, traversé point par point ---------- */
/** Bruit qui se répète, pour remplir une boîte sans couture. */
function bruitCube(r, n) {
  const g = Float32Array.from({ length: n * n * n }, () => r()), m = x => ((x % n) + n) % n, s = t => t * t * (3 - 2 * t), l = (a, b, t) => a + (b - a) * t;
  return (x, y, z) => {
    const i = Math.floor(x), j = Math.floor(y), k = Math.floor(z), u = s(x - i), v = s(y - j), w = s(z - k), a = m(i), b = m(i + 1), c = m(j) * n, d = m(j + 1) * n, e = m(k) * n * n, f = m(k + 1) * n * n;
    return l(l(l(g[a + c + e], g[b + c + e], u), l(g[a + d + e], g[b + d + e], u), v), l(l(g[a + c + f], g[b + c + f], u), l(g[a + d + f], g[b + d + f], u), v), w);
  };
}
function cube(donnees, x, y, z, format, boucle) {
  const t = new THREE.Data3DTexture(donnees, x, y, z); t.format = format; t.minFilter = t.magFilter = THREE.LinearFilter; t.unpackAlignment = 1;
  if (boucle) t.wrapS = t.wrapT = t.wrapR = THREE.RepeatWrapping; t.needsUpdate = true; return t;
}
/** Une touffe : boules fondues l'une dans l'autre. Rouge : épaisseur d'ouate. Vert : lumière du soleil qui y parvient. */
const ECART_FILS = 0.16;   // du milieu du nuage, en part de sa largeur
function touffe(graine) {
  const r = hasard(graine), X = 64, Y = 40, Z = 40, n1 = bruitCube(r, 8), boules = [], nb = r.entier(6, 8);
  for (let i = 0; i < nb; i++) { const u = (i + 0.5) / nb * 2 - 1, g = (0.5 - 0.24 * u * u) * r.entre(0.72, 1.05); boules.push([u * 0.64 * 1.6, r.entre(-0.14, 0.16) + (1 - u * u) * 0.1, r.entre(-0.24, 0.24), g]); }
  const e = new Float32Array(X * Y * Z), sortie = new Uint8Array(X * Y * Z * 2);
  for (let k = 0, o = 0; k < Z; k++) for (let j = 0; j < Y; j++) for (let i = 0; i < X; i++, o++) {
    const x = ((i + 0.5) / X * 2 - 1) * 1.6, y = (j + 0.5) / Y * 2 - 1, z = (k + 0.5) / Z * 2 - 1;
    let s = 0; for (const b of boules) s += Math.exp(-9 * (Math.hypot(x - b[0], (y - b[1]) * (y < b[1] ? 1.3 : 1), z - b[2]) - b[3]));
    const plein = Math.log(s + 1e-9) / 9; if (plein < -0.39) continue;   // loin de la touffe : rien, même avec le bruit
    const d = plein > 0.58 ? 1 : plein + 0.3 * (n1(x * 2.6 + 9, y * 2.6 + 9, z * 2.6 + 9) - 0.5) + 0.13 * (n1(x * 6 + 3, y * 6 + 3, z * 6 + 3) - 0.5);
    const bord = Math.min(1, (1 - Math.max(Math.abs(x) / 1.6, Math.abs(y), Math.abs(z))) * 8);
    e[o] = Math.max(0, Math.min(1, 0.32 + d * 1.9)) * bord;
  }
  const lx = SOLEIL.x / 3.2 * X * 0.11, ly = SOLEIL.y / 2 * Y * 0.11, lz = SOLEIL.z / 2 * Z * 0.11;
  for (let k = 0, o = 0; k < Z; k++) for (let j = 0; j < Y; j++) for (let i = 0; i < X; i++, o++) {
    if (e[o] === 0) continue;
    let a = 0; for (let n = 1; n < 9; n++) { const x = Math.round(i + lx * n), y = Math.round(j + ly * n), z = Math.round(k + lz * n); if (x < 0 || y < 0 || z < 0 || x >= X || y >= Y || z >= Z) break; a += Math.max(0, e[(z * Y + y) * X + x] - 0.2); }
    sortie[o * 2] = e[o] * 255; sortie[o * 2 + 1] = Math.exp(-a * 0.42) * 255;
  }
  // Dessus de l'ouate à l'endroit des deux fils, en part de la boîte.
  const attaches = [-1, 1].map(c => { const i = Math.round((0.5 + c * ECART_FILS) * X), k = Z >> 1; let j = Y - 1; while (j > Y / 2 && e[(k * Y + j) * X + i] < 0.45) j--; return (j + 0.5) / Y - 0.5; });
  return { volume: cube(sortie, X, Y, Z, THREE.RGFormat), attaches };
}
function fibres() {
  const r = hasard('fibres d’ouate'), N = 48, d = new Uint8Array(N * N * N), a = bruitCube(r, 6), b = bruitCube(r, 12), c = bruitCube(r, 24);
  for (let k = 0, o = 0; k < N; k++) for (let j = 0; j < N; j++) for (let i = 0; i < N; i++, o++) {
    const x = i / N, y = j / N, z = k / N, t = a(x * 6, y * 6, z * 6) * 1.4, brin = 1 - Math.abs(2 * b(x * 12 + t, y * 12 + t, z * 12) - 1), fin = 1 - Math.abs(2 * c(x * 24 + t, y * 24, z * 24 + t) - 1);
    d[o] = 255 * Math.min(1, 0.55 * brin * brin + 0.45 * fin * fin);
  }
  return cube(d, N, N, N, THREE.RedFormat, true);
}
// x, y, z, largeur, hauteur, profondeur, touffe
const NUAGES = [
  [-64, 47, -78, 30, 14, 16, 0], [-27, 62, -104, 36, 16, 18, 1], [22, 52, -118, 27, 12, 14, 2], [57, 60, -86, 34, 16, 18, 0], [92, 44, -62, 26, 12, 14, 1], [-98, 58, -38, 34, 16, 18, 2],
  [-5, 76, -58, 24, 11, 14, 2], [-84, 50, 40, 32, 15, 17, 1], [88, 58, 30, 34, 16, 17, 2], [30, 62, 92, 34, 15, 18, 0], [-36, 54, 96, 30, 14, 16, 2],
];
function nuages() {
  const u = { clair: { value: new THREE.Color() }, sombre: { value: new THREE.Color() } }, formes = [1, 2, 3].map(i => touffe(`ouate ${i}`)), fil = fibres();
  const boite = new THREE.BoxGeometry(1, 1, 1), g = new THREE.Group(), r = hasard('fils'), liste = [];
  const matieres = formes.map(({ volume: forme }) => new THREE.ShaderMaterial({
    name: 'ouate', transparent: true, depthWrite: false, uniforms: { ...u, forme: { value: forme }, brins: { value: fil } },
    vertexShader: 'varying vec3 sur; varying vec3 oeil; varying vec3 dim; void main() { sur = position; oeil = ( inverse( modelMatrix ) * vec4( cameraPosition, 1.0 ) ).xyz; dim = vec3( length( modelMatrix[ 0 ].xyz ), length( modelMatrix[ 1 ].xyz ), length( modelMatrix[ 2 ].xyz ) ); gl_Position = projectionMatrix * modelViewMatrix * vec4( position, 1.0 ); }',
    fragmentShader: /* glsl */`
      precision highp sampler3D;
      varying vec3 sur, oeil, dim; uniform vec3 clair, sombre; uniform sampler3D forme, brins;
      #include <common>
      void main() {
        vec3 v = normalize( sur - oeil ), inv = 1.0 / v, a = ( - 0.5 - oeil ) * inv, b = ( 0.5 - oeil ) * inv, fin = max( a, b ), deb = min( a, b );
        float t = max( max( deb.x, deb.y ), max( deb.z, 0.0 ) ), bout = min( fin.x, min( fin.y, fin.z ) ), pas = ( bout - t ) / 30.0;
        float metres = length( v * dim ) * pas, reste = 1.0, lum = 0.0, poids = 0.0;
        t += pas * fract( 52.9829189 * fract( dot( gl_FragCoord.xy, vec2( 0.06711056, 0.00583715 ) ) ) );
        for ( int i = 0; i < 30; i ++ ) {
          vec3 p = oeil + v * t; t += pas;
          vec2 f = textureLod( forme, p + 0.5, 0.0 ).rg; if ( f.r < 0.02 ) continue;
          float brin = textureLod( brins, p * dim * 0.1, 0.0 ).r, epais = smoothstep( 0.04, 0.6, f.r - 0.55 * ( 1.0 - brin ) * ( 1.1 - f.r ) );
          float pris = reste * ( 1.0 - exp( - epais * metres * 1.5 ) );
          lum += pris * ( f.g * 0.8 + 0.34 * ( brin - 0.3 ) + 0.2 * ( p.y + 0.5 ) ); poids += pris; reste -= pris;
          if ( reste < 0.015 ) break;
        }
        if ( poids < 0.004 ) discard;
        gl_FragColor = vec4( 1.07 * mix( sombre, clair, clamp( lum / poids, 0.0, 1.0 ) ), min( 1.0, poids * 1.02 ) );
        #include <tonemapping_fragment>
        #include <colorspace_fragment>
      }`,
  }));
  const fils = new THREE.InstancedMesh(new THREE.CylinderGeometry(0.5, 0.5, 1, 8), new THREE.MeshBasicMaterial({ fog: false }), NUAGES.length * 4);
  fils.frustumCulled = false; g.add(fils);
  for (const [x, y, z, l, h, p, f] of NUAGES) {
    const m = new THREE.Mesh(boite, matieres[f]); m.matrixAutoUpdate = false; m.frustumCulled = true; g.add(m);
    liste.push({ m, attaches: formes[f].attaches, x, y, z, l, h, p, cap: r.entre(-0.5, 0.5), phase: r.entre(0, 6.28), rythme: r.entre(0.8, 1.2) });
  }
  const M = new THREE.Matrix4(), N = new THREE.Matrix4(), e = new THREE.Euler(), q = new THREE.Quaternion(), P = new THREE.Vector3(), E = new THREE.Vector3(), un = new THREE.Vector3(1, 1, 1), droit = new THREE.Quaternion();
  return { g, u, fil: fils.material.color, placer(t, vent, secousse, descente) {
    liste.forEach((n, i) => {
      // Pendule : tout tourne autour du point où les fils sont noués, très haut.
      const a = t * 0.5 * n.rythme + n.phase, b = 0.012 * vent, s = secousse * 0.012, long = HAUT_FILS - n.y + descente;
      e.set(b * Math.sin(a) + s * Math.sin(t * 17 + n.phase), n.cap + 0.05 * vent * Math.sin(a * 0.63), b * 1.3 * Math.sin(a * 0.81 + 1) + s * Math.sin(t * 21 + n.phase * 2));
      M.compose(P.set(n.x, HAUT_FILS, n.z), q.setFromEuler(e), un);
      n.m.matrix.multiplyMatrices(M, N.compose(P.set(0, -long, 0), droit, E.set(n.l * 1.35, n.h * 1.35, n.p * 1.35))); n.m.matrixWorldNeedsUpdate = true;
      // Une ficelle claire jusque dans l'ouate, et le nœud qui la serre à la surface.
      for (let k = 0; k < 2; k++) {
        const x = (k * 2 - 1) * ECART_FILS * n.l * 1.35, bout = long - n.attaches[k] * n.h * 1.35 + 0.5;
        fils.setMatrixAt(i * 4 + k, N.compose(P.set(x, -bout / 2, 0), droit, E.set(0.34, bout, 0.34)).premultiply(M));
        fils.setMatrixAt(i * 4 + 2 + k, N.compose(P.set(x, 0.75 - bout, 0), droit, E.set(0.85, 0.7, 0.85)).premultiply(M));
      }
    });
    fils.instanceMatrix.needsUpdate = true;
  } };
}

/* ---------- Assemblage ---------- */
export function ciel(scene, rendu, { cote = 4096 } = {}) {
  rendu.toneMapping = THREE.NeutralToneMapping; rendu.toneMappingExposure = 1;
  rendu.shadowMap.enabled = true; rendu.shadowMap.type = THREE.BasicShadowMap;
  const g = new THREE.Group(); g.name = 'ciel';
  const lampe = (taille) => { const l = new THREE.DirectionalLight(); l.castShadow = true; l.shadow.mapSize.set(taille, taille); l.shadow.autoUpdate = false; l.shadow.needsUpdate = true; g.add(l, l.target); return l; };
  // L'ordre compte : le premier relevé est celui du soleil, le second la vue du dessus, qui n'éclaire rien.
  const soleil = lampe(cote), haut = lampe(1024); haut.intensity = 0; soleil.shadow.normalBias = 0.03; soleil.name = 'soleil'; haut.name = 'dessus';
  soleil.shadow.camera.name = 'soleil'; haut.shadow.camera.name = 'dessus'; haut.shadow.camera.layers.set(VU_DU_DESSUS);
  lireLesOmbres(cadrer(soleil), dessus(haut));
  const voute = new THREE.HemisphereLight(), appoint = new THREE.DirectionalLight(); appoint.position.set(0.8, 0.35, 0.6);
  const fond = feuille(), ouate = nuages(); g.add(voute, appoint, fond.o, ouate.g);
  scene.add(g); scene.fog = new THREE.Fog(0xffffff, 100, 600); scene.background = null;

  /* Les ombres, au moment de dessiner : les places sont à jour, le relevé n'a pas encore commencé. */
  const mesures = { images: 0, relevesSoleil: 0, relevesDessus: 0 }, avant = scene.onBeforeRender;
  let derniere = NaN, derniereDessus = NaN, retard = true, attente = 0, force = true;
  scene.onBeforeRender = function (...a) {
    avant.apply(this, a); mesures.images++; attente--;
    for (const l of [soleil, haut]) if (l.shadow.map && l.shadow.map.texture.format !== THREE.RedFormat) alleger(l.shadow);
    trace = traceDessus = rang = 0; suivre(scene);
    if (trace !== derniere || force) { derniere = trace; soleil.shadow.needsUpdate = true; }
    if (traceDessus !== derniereDessus || force) { derniereDessus = traceDessus; retard = true; }
    force = false;
    if (retard && attente <= 0) { haut.shadow.needsUpdate = true; retard = false; attente = 8; }
    if (soleil.shadow.needsUpdate) mesures.relevesSoleil++; if (haut.shadow.needsUpdate) mesures.relevesDessus++;
  };

  /* Ambiances : les couleurs et les forces se fondent ; les papiers découpés rentrent, changent, puis ressortent. */
  const V = new Float32Array(AMBIANCES.jour.valeurs), depart = new Float32Array(V), phases = new Float64Array(COUCHES);
  let cible = AMBIANCES.jour, posees = cible, sortie = 1, avance = 1, duree = 1, temps = 0;
  const FICELLE = couleur('kraftClair', 'blanc', 0.5), teinte = (c, nom) => c.fromArray(V, RANG[nom]), lire = nom => V[RANG[nom]];
  function decouper() {
    for (let i = 0; i < COUCHES; i++) { const c = posees.couches[i]; fond.u.forme.value[i] = c?.[0] ?? 0; if (c) fond.u.teinte.value[i].copy(c[6]); }
  }
  function appliquer() {
    teinte(soleil.color, 'soleil'); soleil.intensity = lire('iSoleil'); teinte(voute.color, 'voute'); teinte(voute.groundColor, 'sol'); voute.intensity = lire('iVoute'); teinte(appoint.color, 'appoint'); appoint.intensity = lire('iAppoint');
    teinte(fond.u.haut.value, 'haut'); teinte(fond.u.milieu.value, 'milieu'); teinte(fond.u.bas.value, 'bas'); fond.u.lisere.value = lire('lisere');
    teinte(ouate.u.clair.value, 'nuage'); teinte(ouate.u.sombre.value, 'nuageOmbre'); teinte(ouate.fil, 'nuage').multiply(FICELLE);
    teinte(scene.fog.color, 'milieu'); scene.fog.near = lire('brumePres'); scene.fog.far = lire('brumeLoin');
    soleil.shadow.radius = lire('mollesse'); soleil.shadow.intensity = lire('ombre');
    const x = sortie * sortie * (3 - 2 * sortie), s = lire('secousse');
    for (let i = 0; i < COUCHES; i++) {
      const c = posees.couches[i], d = fond.u.decoupe.value[i];
      if (!c || x <= 0) { d.w = 0; continue; }
      const loin = (1 - x) * (c[1] > 0 ? -(c[2] + c[3] + 8) : 200 - c[2]);   // rentré sous la mer, ou au-dessus du cadre
      const tremble = s * Math.sin(temps * (19 + i * 4) + i) * 0.5;
      d.set(c[2] + loin + tremble, c[3], c[4], c[1]); fond.u.glisse.value[i] = (phases[i] + s * 0.0009 * Math.sin(temps * (23 + i * 5)) + 0.0015 * Math.sin(temps * 0.5 + i * 2)) % 1;
    }
    ouate.placer(temps, lire('vent'), s, lire('descente'));
  }
  const suite = {
    soleil, mesures,
    bouge() { force = true; },
    ambiance(nom, d) {
      const a = AMBIANCES[nom]; if (!a) throw new Error(`ciel : ambiance inconnue « ${nom} »`);
      d ??= a.duree ?? 2.5;
      if (a === cible && d > 0) return;
      cible = a; depart.set(V); avance = 0; duree = Math.max(d, 1e-6);
      if (d <= 0) { V.set(a.valeurs); avance = 1; posees = a; sortie = 1; decouper(); appliquer(); }
    },
    avancer(dt, t) {
      temps = t ?? temps + dt;
      if (avance < 1) { avance = Math.min(1, avance + dt / duree); const k = avance * avance * (3 - 2 * avance), v = cible.valeurs; for (let i = 0; i < V.length; i++) V[i] = depart[i] + (v[i] - depart[i]) * k; }
      if (posees !== cible) { sortie = posees.couches.length ? Math.max(0, sortie - dt * 2.5 / duree) : 0; if (sortie === 0) { posees = cible; decouper(); } } else if (sortie < 1) sortie = Math.min(1, sortie + dt * 1.7 / duree);
      for (let i = 0; i < COUCHES; i++) phases[i] = (phases[i] + dt * 0.012 * (posees.couches[i]?.[5] ?? 0)) % 1;
      appliquer();
    },
  };
  decouper(); appliquer();
  return suite;
}
