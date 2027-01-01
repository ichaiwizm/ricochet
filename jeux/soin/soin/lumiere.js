// La lumière du salon : une grande fenêtre chaude en haut à gauche, un remplissage rose, un contre-jour sur les cheveux.
// Elle possède aussi l'image finale : ombres de contact, courbe des couleurs et passage à la soirée aux bougies.
import * as T from 'three';

const LARGE = 9.6, HAUTE = 7.4, PRES = 1, LOIN = 16;          // boîte des ombres, en unités du salon
const JOUR = { cle: new T.Color('#ffeadb'), force: 2.3, pos: new T.Vector3(-3.3, 4.7, 5), bord: new T.Color('#ffc4c0'), dos: 1.5, env: .95, mur: new T.Color('#e79d95') };
const SOIR = { cle: new T.Color('#ffb380'), force: 1.75, pos: new T.Vector3(-3.7, 2.9, 5.2), bord: new T.Color('#ff8a4a'), dos: 1.9, env: .95, mur: new T.Color('#4a1f38') };

// --- Réglages communs à toutes les matières, posés avant leur compilation.
let pose = false;
function preparer() {
  if (pose) return; pose = true; const C = T.ShaderChunk;
  // Une ombre nette au contact, qui s'étale en s'éloignant : on cherche d'abord ce qui cache la lumière, puis on élargit.
  const a = C.shadowmap_pars_fragment.indexOf('float getShadow('), b = C.shadowmap_pars_fragment.indexOf('vec2 cubeToUV(');
  C.shadowmap_pars_fragment = C.shadowmap_pars_fragment.slice(0, a) + /* glsl */`
  vec2 grainOmbre( int i, float n, float tour ) { float r = sqrt( ( float( i ) + .5 ) / n ), t = float( i ) * 2.39996323 + tour; return r * vec2( cos( t ), sin( t ) ); }
  float getShadow( sampler2D shadowMap, vec2 shadowMapSize, float shadowIntensity, float shadowBias, float shadowRadius, vec4 shadowCoord ) {
    vec3 s = shadowCoord.xyz / shadowCoord.w; s.z += shadowBias;
    vec3 dx = dFdx( s ), dy = dFdy( s ); float det = dx.x * dy.y - dx.y * dy.x;
    vec2 pente = abs( det ) > 1e-12 ? vec2( dy.y * dx.z - dx.y * dy.z, dx.x * dy.z - dy.x * dx.z ) / det : vec2( 0. );
    pente = clamp( pente, vec2( -1.6 ), vec2( 1.6 ) );
    if ( s.x < 0. || s.x > 1. || s.y < 0. || s.y > 1. || s.z > 1. ) return 1.;
    const vec2 monde = vec2( ${(1 / LARGE).toFixed(6)}, ${(1 / HAUTE).toFixed(6)} );
    float tour = 6.2831853 * fract( 52.9829189 * fract( dot( gl_FragCoord.xy, vec2( .06711056, .00583715 ) ) ) );
    float som = 0., nb = 0.;
    for ( int i = 0; i < 6; i ++ ) { vec2 o = grainOmbre( i, 6., tour ) * .2 * monde; float z = unpackRGBAToDepth( texture2D( shadowMap, s.xy + o ) ); if ( z < s.z + dot( o, pente ) - .0014 - .25 * length( pente ) * length( o ) ) { som += z; nb += 1.; } }
    if ( nb < .5 ) return 1.;
    float r = clamp( ( s.z - som / nb ) * ${(LOIN - PRES).toFixed(1)} * shadowRadius, .014, .24 ), lum = 0.;
    for ( int i = 0; i < 11; i ++ ) { vec2 o = grainOmbre( i, 11., tour ) * r * monde; lum += clamp( ( unpackRGBAToDepth( texture2D( shadowMap, s.xy + o ) ) - s.z - dot( o, pente ) + .2 * length( pente ) * length( o ) ) * 700. + 1.4, 0., 1. ); }
    return mix( 1., lum / 11., shadowIntensity * min( 1., nb * .5 ) );
  }
  ` + C.shadowmap_pars_fragment.slice(b);
  // Le vernis ne reflète que la pièce et sa fenêtre : la lampe d'ombre n'y laisse aucun point blanc.
  C.lights_physical_pars_fragment = C.lights_physical_pars_fragment.replace('clearcoatSpecularDirect += ccIrradiance * BRDF_GGX_Clearcoat( directLight.direction, geometryViewDir, geometryClearcoatNormal, material );', '');
  // Sur une pâte mate, la pièce rose ne laisse presque aucun voile : les bruns restent profonds. Le brillant garde tout son reflet.
  C.envmap_physical_pars_fragment = C.envmap_physical_pars_fragment.replace(/return envMapColor\.rgb \* envMapIntensity;/, 'return envMapColor.rgb * envMapIntensity * mix( 1., .22, smoothstep( .22, .58, roughness ) );');
  C.lights_physical_pars_fragment = C.lights_physical_pars_fragment.replace('sheenSpecularIndirect += irradiance *', 'sheenSpecularIndirect += .3 * irradiance *');
  // Courbe : fidèle jusqu'aux clairs, puis les clairs se tassent sans virer. Le fuchsia garde sa teinte, la mousse son relief.
  C.tonemapping_pars_fragment = C.tonemapping_pars_fragment.replace(/vec3 CustomToneMapping\([^}]*\}/, /* glsl */`vec3 CustomToneMapping( vec3 c ) {
    c = max( c * toneMappingExposure, 0. ); float b = min( c.r, min( c.g, c.b ) ); c -= b < .036 ? b - 13.8889 * b * b : .018; c *= smoothstep( -.06, .075, max( c.r, max( c.g, c.b ) ) ); float m = max( c.r, max( c.g, c.b ) ); const float d = .76; if ( m < d ) return c;
    float k = 1. - d, p = 1. - k * k / ( m - d + k ); c *= p / m; return mix( c, vec3( p ), 1. - 1. / ( .16 * ( m - p ) + 1. ) );
  }`);
}

// --- La pièce que voient les reflets, dessinée par calcul : fenêtre à quatre carreaux ronds, murs roses, voile clair à droite.
const PIECE = /* glsl */`
varying vec3 vD; uniform float uSoir;
float carreau( vec2 p, vec2 c, vec2 t, float r ) { vec2 q = abs( p - c ) - t + r; return 1. - smoothstep( -.012, .012, length( max( q, 0. ) ) + min( max( q.x, q.y ), 0. ) - r ); }
float bougie( vec3 d, vec3 b, float s ) { return exp( ( dot( d, normalize( b ) ) - 1. ) * s ); }
void main() {
  vec3 d = normalize( vD ), W = normalize( vec3( -.56, .66, .56 ) ), U = normalize( cross( vec3( 0., 1., 0. ), W ) ), V = cross( W, U );
  float f = dot( d, W ); vec2 p = f > .05 ? vec2( dot( d, U ), dot( d, V ) ) / f : vec2( 9. );
  float v = carreau( p, vec2( -.135, .17 ), vec2( .115, .15 ), .05 ) + carreau( p, vec2( .135, .17 ), vec2( .115, .15 ), .05 ) + carreau( p, vec2( -.135, -.17 ), vec2( .115, .15 ), .05 ) + carreau( p, vec2( .135, -.17 ), vec2( .115, .15 ), .05 );
  float h = d.y, droite = bougie( d, vec3( .85, .12, .42 ), 9. ), autour = bougie( d, W, 5. );
  vec3 jour = mix( vec3( .60, .38, .34 ), vec3( .75, .59, .54 ), smoothstep( -.75, .1, h ) ); jour = mix( jour, vec3( .96, .82, .74 ), smoothstep( .05, .9, h ) );
  jour += vec3( 1., .80, .62 ) * autour * .5 + vec3( 1., .55, .52 ) * droite * .55 + vec3( 1., .93, .84 ) * v * 15.;
  vec3 soir = mix( vec3( .20, .06, .085 ), vec3( .27, .085, .155 ), smoothstep( -.6, .3, h ) ); soir = mix( soir, vec3( .17, .075, .20 ), smoothstep( .2, .95, h ) );
  soir += vec3( .42, .30, .62 ) * v * 1.6 + vec3( 1., .43, .15 ) * ( bougie( d, vec3( -.75, .30, .60 ), 7. ) * .85 + droite * .42 );
  float flammes = bougie( d, vec3( -.62, .42, .62 ), 420. ) + bougie( d, vec3( -.80, .34, .50 ), 500. ) + bougie( d, vec3( -.45, .30, .80 ), 600. ) * .7 + bougie( d, vec3( .72, .30, .60 ), 520. ) * .8 + bougie( d, vec3( .88, .20, .42 ), 600. ) * .6;
  soir += vec3( 1., .62, .28 ) * flammes * 20.;
  gl_FragColor = vec4( mix( jour, soir, uSoir ), 1. );
}`;

const PLAN = 'varying vec2 vUv; void main(){ vUv=uv; gl_Position=vec4(position.xy,0.,1.); }';
const LIRE = /* glsl */`precision highp float; varying vec2 vUv; uniform highp sampler2D uZ; uniform vec2 uVue; uniform vec4 uCam;
float loin( vec2 u ) { return uVue.x * uVue.y / ( uVue.y - texture2D( uZ, u ).r * ( uVue.y - uVue.x ) ); }`;
// Ombres de contact à demi-taille : plus un creux est serré, plus il s'assombrit. La profondeur part avec le résultat.
const CONTACT = LIRE + /* glsl */`uniform vec2 uPas;
vec3 lieu( vec2 u ) { float z = loin( u ); return vec3( ( u * 2. - 1. ) * uCam.xy * z, -z ); }
void main() {
  vec3 P = lieu( vUv ); float z = -P.z;
  vec3 a = lieu( vUv + vec2( uPas.x, 0. ) ) - P, b = P - lieu( vUv - vec2( uPas.x, 0. ) ), c = lieu( vUv + vec2( 0., uPas.y ) ) - P, d = P - lieu( vUv - vec2( 0., uPas.y ) );
  vec3 N = normalize( cross( abs( a.z ) < abs( b.z ) ? a : b, abs( c.z ) < abs( d.z ) ? c : d ) );
  vec2 g = mod( gl_FragCoord.xy, 4. ); float tour = 6.2831853 * fract( ( floor( g.x ) * 5. + floor( g.y ) * 11. ) / 16. + .03 ), dec = fract( ( floor( g.x ) * 7. + floor( g.y ) * 3. ) / 16. );
  const float R = .34; vec2 ech = R / ( uCam.xy * z * 2. ); float s = 0.;
  for ( int i = 0; i < 12; i ++ ) { float k = ( float( i ) + .3 + .7 * dec ) / 12., t = tour + float( i ) * 2.39996323; vec3 v = lieu( vUv + vec2( cos( t ), sin( t ) ) * ech * k * k ) - P; float vv = dot( v, v ), f = max( 0., 1. - vv / ( R * R ) ); s += f * f * max( 0., dot( v, N ) - .012 ) / ( vv + .0016 ) * ( .25 + k ); }
  float o = clamp( 1. - s * .038, 0., 1. ), q = clamp( z / 40., 0., .9999 ) * 255.;
  gl_FragColor = vec4( o, floor( q ) / 255., fract( q ), 1. );
}`;
const LISSER = /* glsl */`precision highp float; varying vec2 vUv; uniform sampler2D uO; uniform vec2 uPas; float zz( vec4 t ) { return ( t.g * 255. + t.b ) / 255. * 40.; }
void main() { vec4 m = texture2D( uO, vUv ); float z = zz( m ), s = 0., w = 0.;
  for ( int j = -2; j < 2; j ++ ) for ( int i = -2; i < 2; i ++ ) { vec4 t = texture2D( uO, vUv + ( vec2( i, j ) + .0 ) * uPas ); float k = max( 1e-3, 1. - abs( zz( t ) - z ) * 7. ); s += t.r * k; w += k; }
  gl_FragColor = vec4( s / w, m.gb, 1. ); }`;
const RECUL = `float recul( float z ) { return smoothstep( uCam.z + 1.45, uCam.z + 2.7, z ); }`;
const FINAL = LIRE + RECUL + /* glsl */`uniform sampler2D uI, uO; uniform vec2 uDemi; uniform float uSoir, uForce;
void main() {
  vec3 c = texture2D( uI, vUv ).rgb; float z = loin( vUv ), r = recul( z );
  vec2 g = vUv / uDemi - .5, f = fract( g ), b = ( floor( g ) + .5 ) * uDemi; float s = 0., w = 0.;
  for ( int j = 0; j < 2; j ++ ) for ( int i = 0; i < 2; i ++ ) { vec2 e = vec2( i, j ); vec4 t = texture2D( uO, b + e * uDemi ); vec2 l = mix( 1. - f, f, e ); float k = ( l.x * l.y + .002 ) / ( .015 + abs( ( t.g * 255. + t.b ) / 255. * 40. - z ) ); s += t.r * k; w += k; }
  float o = mix( 1., s / w, uForce ), clair = min( c.r, min( c.g, c.b ) ); o = mix( o, 1., .55 * smoothstep( .72, .98, clair ) );
  c *= pow( vec3( max( o, .02 ) ), vec3( .66, .98, .92 ) );                       // un creux de pâte rougit, il ne grise pas
  vec2 q = vUv - vec2( .47, .52 ); float bord = smoothstep( .12, .62, dot( q, q ) * 1.7 );
  c *= mix( vec3( 1. ), vec3( .90, .83, .84 ), bord * ( 1. - uSoir ) );
  c *= mix( vec3( 1. ), mix( vec3( 1. ), vec3( .92, .86, .92 ), r ) * mix( vec3( 1. ), vec3( .74, .62, .70 ), bord ), uSoir * ( 1. - smoothstep( .8, .98, c.r ) * smoothstep( .45, .75, c.g ) ) );   // les flammes gardent leur or
  c += ( fract( 52.9829189 * fract( dot( gl_FragCoord.xy, vec2( .06711056, .00583715 ) ) ) ) - .5 ) / 255.;
  gl_FragColor = vec4( c, 1. );
}`;

export function eclairer(rendu, scene, cam) {
  preparer(); const fige = new URLSearchParams(location.search).has('fige');
  rendu.shadowMap.enabled = true; rendu.shadowMap.type = T.PCFShadowMap; rendu.toneMapping = T.CustomToneMapping; rendu.toneMappingExposure = 1;
  scene.background = JOUR.mur.clone();
  rendu.setOpaqueSort((a, b) => a.groupOrder - b.groupOrder || a.renderOrder - b.renderOrder || a.z - b.z || a.id - b.id);   // du plus proche au plus loin : la peau cachée ne se calcule pas

  const plan = new T.Mesh(new T.PlaneGeometry(2, 2)), toile = new T.Scene(), oeil = new T.OrthographicCamera(-1, 1, 1, -1, 0, 1); plan.frustumCulled = false; toile.add(plan);
  const passe = (fragmentShader, uniforms) => new T.ShaderMaterial({ vertexShader: PLAN, fragmentShader, uniforms, depthTest: false, depthWrite: false, blending: T.NoBlending, toneMapped: false });
  const tirer = (m, cible) => { plan.material = m; rendu.setRenderTarget(cible); rendu.render(toile, oeil); };

  // Les deux pièces sont préparées une fois ; la bascule ne fait que les mélanger.
  const piece = new T.Scene(), uSoir = { value: 0 }, bulle = new T.Mesh(new T.SphereGeometry(10, 48, 32), new T.ShaderMaterial({ side: T.BackSide, uniforms: { uSoir }, toneMapped: false, vertexShader: 'varying vec3 vD; void main(){ vD=position; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.); }', fragmentShader: PIECE })); piece.add(bulle);
  const gen = new T.PMREMGenerator(rendu), jour = gen.fromScene(piece, 0); uSoir.value = 1; const soir = gen.fromScene(piece, 0); gen.dispose(); bulle.geometry.dispose(); bulle.material.dispose();
  const melange = new T.WebGLRenderTarget(jour.width, jour.height, { type: T.HalfFloatType, depthBuffer: false }); melange.texture.mapping = T.CubeUVReflectionMapping; melange.texture.name = 'PMREM.salon';
  const mMelange = passe('varying vec2 vUv; uniform sampler2D uA,uB; uniform float uK; void main(){ gl_FragColor=mix(texture2D(uA,vUv),texture2D(uB,vUv),uK); }', { uA: { value: jour.texture }, uB: { value: soir.texture }, uK: { value: 0 } });
  scene.environment = melange.texture;

  const cle = new T.DirectionalLight(), dos = new T.DirectionalLight(); cle.castShadow = true; cle.shadow.mapSize.set(2048, 2048); cle.shadow.radius = .3; cle.shadow.normalBias = .012; cle.shadow.bias = -.0004;
  Object.assign(cle.shadow.camera, { left: -LARGE / 2, right: LARGE / 2, top: HAUTE / 2, bottom: -HAUTE / 2, near: PRES, far: LOIN }); cle.target.position.set(0, -.2, 0); dos.position.set(2.6, 3.6, -3.4); scene.add(cle, cle.target, dos);

  let but = 0, n = 0, pose = -1, force = 1;
  function poser() {                                            // n : 0 en plein jour, 1 aux bougies
    if (n === pose) return; pose = n; const k = n * n * (3 - 2 * n);
    cle.color.lerpColors(JOUR.cle, SOIR.cle, k); cle.position.lerpVectors(JOUR.pos, SOIR.pos, k); force = T.MathUtils.lerp(JOUR.force, SOIR.force, k); cle.intensity = force; cle.shadow.normalBias = T.MathUtils.lerp(.014, .032, k);   // le soir la lumière rase la joue droite
    dos.color.lerpColors(JOUR.bord, SOIR.bord, k); dos.intensity = T.MathUtils.lerp(JOUR.dos, SOIR.dos, k);
    scene.environmentIntensity = T.MathUtils.lerp(JOUR.env, SOIR.env, k); scene.background.lerpColors(JOUR.mur, SOIR.mur, k); uSoirFinal.value = k;
    mMelange.uniforms.uK.value = k; tirer(mMelange, melange); rendu.setRenderTarget(null);
  }

  // --- L'image finale
  const uZ = { value: null }, uI = { value: null }, uO = { value: null }, uVue = { value: new T.Vector2() }, uCam = { value: new T.Vector4() }, uSoirFinal = { value: 0 }, uForce = { value: 1 }, pDemi = { value: new T.Vector2() }, base = { uZ, uVue, uCam };
  const mContact = passe(CONTACT, { ...base, uPas: pDemi }), mLisser = passe(LISSER, { uO: { value: null }, uPas: pDemi }), mFinal = passe(FINAL, { ...base, uI, uO, uDemi: pDemi, uSoir: uSoirFinal, uForce });
  const taille = new T.Vector2(), petit = (w, h) => new T.WebGLRenderTarget(w, h, { depthBuffer: false, minFilter: T.NearestFilter, magFilter: T.NearestFilter });
  let C = null, echelle = 1, tour = 0;
  function cibles() {
    rendu.getDrawingBufferSize(taille); const w = Math.max(2, Math.round(taille.x * echelle)), h = Math.max(2, Math.round(taille.y * echelle)); if (C && C.w === w && C.h === h) return;
    if (C) for (const r of C.tout) { r.depthTexture?.dispose(); r.dispose(); }
    const image = new T.WebGLRenderTarget(w, h, { samples: 4, colorSpace: T.SRGBColorSpace, internalFormat: 'RGBA8', depthTexture: new T.DepthTexture(w, h, T.UnsignedIntType) });
    image.isXRRenderTarget = true;                              // la courbe et l'encodage se font dans la matière : 8 bits suffisent, les bords brillants restent lisses
    const w2 = w >> 1, h2 = h >> 1, a = petit(w2, h2), b = petit(w2, h2);
    C = { w, h, image, a, b, tout: [image, a, b] }; pDemi.value.set(1 / w2, 1 / h2);
    uZ.value = image.depthTexture; uI.value = image.texture; mLisser.uniforms.uO.value = a.texture; uO.value = b.texture;
  }

  // La finesse baisse si les images traînent, remonte une fois si tout va bien, et ne fait jamais l'aller-retour.
  let avant = 0, moyenne = 16, lentes = 0, bonnes = 0, plafond = 1;
  function surveiller() {
    if (fige) return; const t = performance.now(), d = t - avant; avant = t; if (d > 250) return; moyenne += (d - moyenne) * .06;
    if (moyenne > 19.5) { bonnes = 0; if (++lentes > 45 && echelle > .55) { plafond = Math.min(plafond, echelle); echelle = Math.max(.55, echelle * .86); lentes = 0; moyenne = 16; } }
    else { lentes = 0; if (++bonnes > 1500 && echelle < plafond * .93) { echelle = Math.min(1, echelle / .93); bonnes = 0; plafond = echelle; } }
  }

  poser();
  return {
    get finesse() { return echelle; },
    contact: uForce,                                            // 0 retire les ombres de contact
    nuit(b, vite) { but = b ? 1 : 0; if (vite) { n = but; poser(); } },
    temps(t, dt) {
      if (n !== but) { n = but > n ? Math.min(1, n + dt / 2.8) : Math.max(0, n - dt / 2.8); poser(); }
      cle.intensity = force * (1 + n * (.022 * Math.sin(t * 5.3) + .018 * Math.sin(t * 8.9 + 1.3) * Math.sin(t * 2.1)));   // les flammes respirent
    },
    rendre(r, s, c) {
      surveiller(); cibles(); r.shadowMap.autoUpdate = fige || !(tour++ & 1);   // les ombres se redessinent une image sur deux
      r.setRenderTarget(C.image); r.render(s, c); r.shadowMap.autoUpdate = true;
      const h = Math.tan(c.fov * Math.PI / 360) / c.zoom; uVue.value.set(c.near, c.far); uCam.value.set(h * c.aspect, h, c.position.z, 0);
      tirer(mContact, C.a); tirer(mLisser, C.b); tirer(mFinal, null);
    },
  };
}
