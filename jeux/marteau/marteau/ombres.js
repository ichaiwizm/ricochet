// Les ajouts aux matières de three.js : ombre d'une grande fenêtre, reflets masqués, marques gravées dans le bois.
import { ShaderChunk } from "three";
let bout = ShaderChunk.shadowmap_pars_fragment; const dernier = bout.lastIndexOf("float getShadow( sampler2D shadowMap"); bout = bout.slice(0, dernier) + bout.slice(dernier).replace("getShadow(", "ombreSimple("); // la nôtre prend sa place
const i = bout.indexOf("#if NUM_POINT_LIGHT_SHADOWS > 0", bout.indexOf("SpotLightShadow spotLightShadows"));
// La fenêtre est large : l'ombre est nette au contact et se fond en s'éloignant. On cherche ce qui cache, puis on adoucit d'autant.
ShaderChunk.shadowmap_pars_fragment = bout.slice(0, i) + /* glsl */`
  float gJour = 1.0; vec3 gVersLampe = vec3(0., 0., 1.);
  uniform mat4 uLampe; uniform vec4 uFen; // uFen : proche, loin, tangente du demi-champ, demi-largeur de la fenêtre
  float oLin(float d) { return uFen.x * uFen.y / (uFen.y - d * (uFen.y - uFen.x)); }
  vec2 oVogel(int i, float n, float a) { float r = sqrt((float(i) + .5) / n), t = float(i) * 2.39996323 + a; return r * vec2(cos(t), sin(t)); }
  float getShadow(sampler2D carte, vec2 taille, float force, float biais, float rayon, vec4 c) {
    c.xyz /= c.w; if (c.z >= 1. || c.x <= 0. || c.y <= 0. || c.x >= 1. || c.y >= 1.) return 1.;
    float zr = oLin(c.z), large = 2. * uFen.z, a = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715))));
    vec2 pente = clamp(gVersLampe.xy / max(gVersLampe.z, .12), -4., 4.) * large * zr; // de combien le plan s'éloigne, par unité de carte
    float b0 = .0011 + .0009 * length(pente) / (large * zr), chercher = uFen.w * .2 / (zr * large * (zr - .2)), n = 0., zb = 0.;
    for (int i = 0; i < 16; ++i) { vec2 o = oVogel(i, 16., a) * chercher; float z = oLin(textureLod(carte, c.xy + o, 0.).r); if (z < zr + dot(pente, o) - b0) { zb += z; n += 1.; } }
    if (n < .5) return gJour = 1.; zb /= n;
    float r = clamp(uFen.w * (zr - zb) / (zr * large * zb), .7 / taille.x, chercher), s = 0.;
    for (int i = 0; i < PAS_OMBRE; ++i) { vec2 o = oVogel(i, float(PAS_OMBRE), a + 1.7) * r; s += step(zr + dot(pente, o) - b0, oLin(textureLod(carte, c.xy + o, 0.).r)); }
    return gJour = mix(1., s / float(PAS_OMBRE), force);
  }
` + bout.slice(i);
// La lumière diffuse de la pièce vient de la sonde ; l'image d'ambiance ne sert qu'aux reflets.
ShaderChunk.envmap_physical_pars_fragment = ShaderChunk.envmap_physical_pars_fragment.replace("return PI * envMapColor.rgb * envMapIntensity;",  `vec3 n = transformNormalByInverseViewMatrix( normal, viewMatrix );
  return envMapIntensity * max( vec3( 0. ), uSonde[0] * .886227 + 2. * .511664 * ( uSonde[1] * n.y + uSonde[2] * n.z + uSonde[3] * n.x ) + 2. * .429043 * ( uSonde[4] * n.x * n.y + uSonde[5] * n.y * n.z + uSonde[7] * n.x * n.z ) + uSonde[6] * ( .743125 * n.z * n.z - .247708 ) + uSonde[8] * .429043 * ( n.x * n.x - n.y * n.y ) );`).replace("#ifdef USE_ENVMAP", "#ifdef USE_ENVMAP\n uniform vec3 uSonde[9];");
const ENTETE = /* glsl */`
  uniform sampler2D uMat; uniform float uVernis;
  varying vec3 vLieu, vNormaleO;
  #ifdef MARQUES
    uniform int uNb; uniform vec4 uMo[MARQUES], uMu[MARQUES], uMv[MARQUES]; uniform vec3 uMn[MARQUES]; uniform sampler2D uMc[MARQUES]; uniform vec3 uOeilO; uniform mat3 uVersVue;
  #endif
`;
const UNE = /* glsl */`
    if ($ < uNb) {
      vec3 q = vLieu - uMo[$].xyz; float h0 = dot(q, uMn[$]); vec2 t = vec2(uMu[$].w, uMv[$].w), e = vec2(dot(q, uMu[$].xyz), dot(q, uMv[$].xyz)) / (uMo[$].w * t);
      if (abs(h0) < .0012 && abs(dot(vNormaleO, uMn[$])) > .8 && e.x > 0. && e.y > 0. && e.x < 1. && e.y < 1.) {
        vec2 g = vec2(dot(oe, uMu[$].xyz), dot(oe, uMv[$].xyz)) / (uMo[$].w * t) / max(dot(oe, uMn[$]), .25); vec2 m = textureLod(uMc[$], e, 0.).xy;
        // On descend dans le creux le long du regard : un trou de clou a un fond et une paroi.
        if (m.x < -1e-5) { float z = 0., p = .0004; for (int k = 0; k < 14; ++k) { z -= p; vec2 m2 = textureLod(uMc[$], e + g * z, 0.).xy; if (m2.x >= z) { z = max(z, m2.x); e += g * z; m = m2; break; } p *= 1.28; if (k == 13) { e += g * z; m = m2; } } }
        vec2 d = 1. / t; float gx = textureLod(uMc[$], e + vec2(d.x, 0.), 0.).x - textureLod(uMc[$], e - vec2(d.x, 0.), 0.).x, gy = textureLod(uMc[$], e + vec2(0., d.y), 0.).x - textureLod(uMc[$], e - vec2(0., d.y), 0.).x;
        creuse = max(creuse, -m.x); tasse = max(tasse, m.y); normaleCreux -= (uMu[$].xyz * gx + uMv[$].xyz * gy) / (2. * uMo[$].w);
      }
    }`;
const MARQUE = /* glsl */`
  float creuse = 0., tasse = 0.; vec3 normaleCreux = vec3(0.);
  #ifdef MARQUES
  {
    vec3 oe = normalize(uOeilO - vLieu);
    DEROULER
  }
  #endif
  float trou = smoothstep(.0009, .006, creuse);
  diffuseColor.rgb *= mix(vec3(1.), vec3(.74, .66, .56), tasse) * mix(1., .16, trou);
`.replace("DEROULER", [0, 1, 2, 3].map(i => UNE.replaceAll("$", i)).join("\n")); // un indice d'image doit être constant
export const communs = { uLampe: { value: null }, uFen: { value: null }, uSonde: { value: null } };
export function habiller(mat, { carte, vernis = 0, marques = null, verre = false, finesse = 24 }) {
  const u = { uMat: { value: carte }, uVernis: { value: vernis }, ...(marques || {}) };
  mat.onBeforeCompile = s => {
    Object.assign(s.uniforms, communs, u);
    s.vertexShader = s.vertexShader.replace("void main() {", "varying vec3 vLieu, vNormaleO;\nvoid main() {\n vLieu = position; vNormaleO = normal;");
    let f = s.fragmentShader.replace("void main() {", ENTETE + "void main() {").replace("#include <map_fragment>", "#include <map_fragment>\n" + MARQUE + "\nvec3 mm = texture2D(uMat, vMapUv).rgb;");
    f = f.replace("#include <roughnessmap_fragment>", "float roughnessFactor = mix(mm.r, mix(.34, .95, trou), max(tasse * .8, trou));")
      .replace("#include <metalnessmap_fragment>", verre ? "float metalnessFactor = 0.;" : "float metalnessFactor = mm.g;")
      .replace("#include <normal_fragment_maps>", "#include <normal_fragment_maps>\n" + (marques ? "normal = normalize(mix(normal, nonPerturbedNormal, tasse * .7) + uVersVue * normaleCreux);" : ""))
      .replace("#include <lights_fragment_begin>", "gVersLampe = normalize(mat3(uLampe) * transformNormalByInverseViewMatrix(nonPerturbedNormal, viewMatrix));\n#ifdef USE_CLEARCOAT\nmaterial.clearcoat *= mm.b * (1. - max(tasse, trou));\n#endif\n#include <lights_fragment_begin>")
      // La fenêtre se reflète par l'image d'ambiance, qui la contient : ce qui la cache doit l'éteindre aussi.
      .replace("#include <lights_fragment_maps>", "#include <lights_fragment_maps>\nradiance *= mix(.42, 1., gJour);\n#ifdef USE_CLEARCOAT\nclearcoatRadiance *= mix(.5, 1., gJour);\n#endif")
      .replace("#include <lights_fragment_end>", "#include <lights_fragment_end>\nreflectedLight.directSpecular *= 0.;\n#ifdef USE_CLEARCOAT\nclearcoatSpecularDirect *= 0.;\n#endif\nreflectedLight.indirectSpecular *= 1. - .9 * trou; reflectedLight.indirectDiffuse *= 1. - .7 * trou;");
    if (verre) f = f.replace("#include <opaque_fragment>", "float bordV = pow(1. - abs(dot(normal, normalize(vViewPosition))), 2.5); float couvre = clamp(mm.g * .35, 0., .5); gl_FragColor = vec4(totalSpecular + totalDiffuse * couvre + vec3(.030, .050, .040) * bordV + vec3(.006, .009, .007), clamp(.07 + .55 * bordV + couvre, 0., .85));");
    s.fragmentShader = "#define PAS_OMBRE " + finesse + "\n" + f;
  };
  mat.customProgramCacheKey = () => [verre, !!marques, finesse].join(); mat.defines = { ...mat.defines, ...(marques ? { MARQUES: 4 } : {}) };
  return u;
}
