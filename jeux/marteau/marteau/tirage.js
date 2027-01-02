// L'image finie : ombre des recoins, profondeur de champ d'un vrai objectif, courbe AgX, grain.
// Courbe AgX de Troy Sobotka, approchée par Benjamin Wrensch (MIT) ; voir ORIGINES.md.
import * as T from "three";
const SOMMET = "varying vec2 v; void main() { v = uv; gl_Position = vec4(position.xy, 0., 1.); }";
const LIRE = /* glsl */`varying vec2 v; uniform sampler2D tImage, tFond, tCoin; uniform vec4 uOeil; uniform vec2 uTaille; uniform float uNet, uLentille, uGrain, uExpo; uniform vec3 uBlanc; // uOeil : proche, loin, tangente, rapport
  float lin(vec2 p) { float d = textureLod(tFond, p, 0.).r; return uOeil.x * uOeil.y / (uOeil.y - d * (uOeil.y - uOeil.x)); }
  float bruit(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(.06711056, .00583715)))); }`;
const COIN = LIRE + /* glsl */`
  vec3 lieu(vec2 p) { float z = lin(p); return vec3((p * 2. - 1.) * vec2(uOeil.w, 1.) * uOeil.z * z, -z); }
  void main() {
    vec3 p = lieu(v), dx = dFdx(p), dy = dFdy(p); vec3 n = normalize(cross(dx, dy)); float a = 6.2831853 * bruit(gl_FragCoord.xy), s = 0.; if (-p.z > 4.) { gl_FragColor = vec4(1.); return; }
    for (int i = 0; i < 14; ++i) { float k = (float(i) + .5) / 14., t = float(i) * 2.39996 + a; float r = .055 * k * k + .002; vec2 o = r * vec2(cos(t), sin(t)) / (uOeil.z * -p.z * 2.) * vec2(1. / uOeil.w, 1.);
      vec3 q = lieu(v + o) - p; float d = length(q); s += max(0., dot(q, n) / (d + 1e-5) - .12) * smoothstep(.09, .02, d); }
    gl_FragColor = vec4(1. - clamp(s / 14. * 1.9, 0., .85));
  }`;
const FIN = LIRE + /* glsl */`
  float flou(float z) { return uLentille * abs(1. / z - 1. / uNet) / (2. * uOeil.z) * uTaille.y; } // rayon en points
  float coin(vec2 p) { vec2 e = 1. / vec2(textureSize(tCoin, 0)); float s = 0.; for (int j = -1; j <= 2; ++j) for (int i = -1; i <= 2; ++i) s += textureLod(tCoin, p + (vec2(i, j) - .5) * e, 0.).r; return s / 16.; }
  float courbe(float x) { float y = x * x, z = y * y; return 15.5 * z * y - 40.14 * z * x + 31.96 * z - 6.868 * y * x + .4298 * y + .1191 * x - .00232; }
  float contraste(float x) { x = clamp(x, 0., 1.); return x < .5 ? .5 * pow(2. * x, 1.3) : 1. - .5 * pow(2. - 2. * x, 1.3); }
  void main() {
    float z0 = lin(v), r0 = flou(z0); vec3 c = textureLod(tImage, v, 0.).rgb; float poids = 1., a = 6.2831853 * bruit(gl_FragCoord.xy);
    float R = clamp(max(r0, uTaille.y * .0045), 1., uTaille.y * .016);
    for (int i = 0; i < 36; ++i) { float k = sqrt((float(i) + .5) / 36.), t = float(i) * 2.39996323 + a, d = k * R; vec2 p = v + d * vec2(cos(t), sin(t)) / uTaille; float z = lin(p), r = flou(z);
      // Un point net de l'avant ne bave pas sur le fond flou ; un fond flou ne déborde pas sur l'avant net.
      if (z > z0 + .01) r = min(r, r0); float w = smoothstep(d - .6, d + .6, r); c += min(textureLod(tImage, p, 0.).rgb, vec3(14.)) * w; poids += w; }
    c /= poids; c *= mix(1., coin(v), .8);
    vec2 q = (v * 2. - 1.) * vec2(uOeil.w, 1.) * uOeil.z; float r2 = dot(q, q), b = 1. / ((1. + r2) * (1. + r2)), e = r2 / (uOeil.z * uOeil.z * (1. + uOeil.w * uOeil.w)); b *= 1. - .22 * e * e;
    c = max(c, 0.) * uBlanc * uExpo * b;
    vec3 x = vec3(dot(c, vec3(.6274, .3293, .0433)), dot(c, vec3(.0691, .9195, .0113)), dot(c, vec3(.0164, .0880, .8956)));
    x = vec3(dot(x, vec3(.856627153, .095121241, .048251606)), dot(x, vec3(.137318973, .761241991, .101439036)), dot(x, vec3(.111898213, .076799419, .811302368)));
    x = clamp((log2(max(x, 1e-10)) + 12.47393) / 16.5, 0., 1.); x = vec3(courbe(x.r), courbe(x.g), courbe(x.b)); float l = dot(x, vec3(.2126, .7152, .0722));
    float g = bruit(gl_FragCoord.xy + 31. * uGrain) + bruit(gl_FragCoord.yx * 1.37 + 17. * uGrain) - 1.; x += g * .017 * sqrt(clamp(l, 0., 1.)) * (1. - .75 * l);
    x = vec3(contraste(x.r), contraste(x.g), contraste(x.b)); l = dot(x, vec3(.2126, .7152, .0722)); x = l + (x - l) * 1.2;
    x = vec3(dot(x, vec3(1.127100582, -.110606643, -.016493939)), dot(x, vec3(-.141329763, 1.157823702, -.016493939)), dot(x, vec3(-.141329763, -.110606643, 1.251936407))); x = pow(max(x, 0.), vec3(2.2));
    x = clamp(vec3(dot(x, vec3(1.6605, -.5876, -.0728)), dot(x, vec3(-.1246, 1.1329, -.0083)), dot(x, vec3(-.0182, -.1006, 1.1187))), 0., 1.);
    gl_FragColor = vec4(mix(12.92 * x, 1.055 * pow(x, vec3(1. / 2.4)) - .055, step(.0031308, x)), 1.);
  }`;
export class Tirage {
  constructor(r, blanc, expo) {
    this.r = r; this.u = { tImage: { value: null }, tFond: { value: null }, tCoin: { value: null }, uOeil: { value: new T.Vector4 }, uTaille: { value: new T.Vector2 }, uNet: { value: 1 }, uLentille: { value: .00536 }, uGrain: { value: 0 }, uExpo: { value: expo }, uBlanc: { value: new T.Vector3(...blanc) } };
    const f = s => new T.ShaderMaterial({ vertexShader: SOMMET, fragmentShader: s, uniforms: this.u, depthTest: false, depthWrite: false, toneMapped: false });
    this.coin = f(COIN); this.fin = f(FIN); this.plan = new T.Mesh(new T.PlaneGeometry(2, 2), this.fin); this.plan.frustumCulled = false; this.scene = new T.Scene; this.scene.add(this.plan); this.cam = new T.Camera;
    this.image = new T.WebGLRenderTarget(4, 4, { type: T.HalfFloatType, samples: 4, depthTexture: new T.DepthTexture(4, 4, T.UnsignedIntType) }); this.creux = new T.WebGLRenderTarget(4, 4, { format: T.RedFormat, depthBuffer: false });
  }
  taille(l, h) { this.image.setSize(l, h); this.creux.setSize(l >> 1, h >> 1); this.u.uTaille.value.set(l, h); }
  rendre(scene, cam, net, temps) {
    const { r, u } = this; r.setRenderTarget(this.image); r.render(scene, cam);
    u.tImage.value = this.image.texture; u.tFond.value = this.image.depthTexture; u.uOeil.value.set(cam.near, cam.far, Math.tan(cam.fov * Math.PI / 360), cam.aspect); u.uNet.value = net; u.uGrain.value = temps % 64 | 0;
    u.tCoin.value = null; this.plan.material = this.coin; r.setRenderTarget(this.creux); r.render(this.scene, this.cam);
    u.tCoin.value = this.creux.texture; this.plan.material = this.fin; r.setRenderTarget(null); r.render(this.scene, this.cam);
  }
}
