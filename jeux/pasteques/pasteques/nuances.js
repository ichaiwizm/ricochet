// Tout ce que la carte graphique exécute : la lumière, le sol, les objets, l'herbe, le ciel et les effets.
const ENTETE = `#version 300 es
precision highp float; precision highp int; precision highp sampler2DArray; precision highp sampler2DShadow;
uniform Vue { mat4 VP; vec4 oeil; vec4 avant; vec4 droite; vec4 haut; vec4 soleil; mat4 O[3]; vec4 ecran; vec4 lampes[16]; };
`;
// Les trois cartes d'ombre : le lieu entier, le camion de près, la route autour.
const LUMIERE = `
uniform sampler2DShadow ombre0, ombre1, ombre2; uniform sampler2D bruit;
const vec3 SOLEIL = vec3(1.34, 1.14, .80), CIEL = vec3(.25, .40, .62), HERBE = vec3(.20, .25, .11), AIR = vec3(.36, .58, .86);
float taps(sampler2DShadow s, vec3 p, float t) { return .25 * (texture(s, p + vec3(t, .4 * t, 0)) + texture(s, p + vec3(-.4 * t, t, 0)) + texture(s, p + vec3(-t, -.4 * t, 0)) + texture(s, p + vec3(.4 * t, -t, 0))); }
float ombre(vec3 p, vec3 n) {
  float r = 1.; vec3 q = (O[0] * vec4(p + n * .22, 1)).xyz; if (all(greaterThan(q, vec3(0))) && all(lessThan(q, vec3(1)))) r = taps(ombre0, q, .00022);
  q = (O[1] * vec4(p + n * .016, 1)).xyz; if (all(greaterThan(q, vec3(.01))) && all(lessThan(q, vec3(.99)))) r = min(r, taps(ombre1, q, .0006));
  q = (O[2] * vec4(p + n * .05, 1)).xyz; if (all(greaterThan(q, vec3(.01))) && all(lessThan(q, vec3(.99)))) r = min(r, taps(ombre2, q, .0006));
  return r; }
vec3 feux(vec3 p, vec3 n) { vec3 s = vec3(0); for (int i = 0; i < 8; ++i) { vec4 a = lampes[2 * i], b = lampes[2 * i + 1]; if (b.w <= 0.) break; vec3 d = a.xyz - p; float l = dot(d, d); s += b.rgb * b.w * (.35 + .65 * max(dot(n, d) / sqrt(l + 1e-4), 0.)) / (1. + l / (a.w * a.w)); } return s; }
vec3 eclairer(vec3 c, vec3 p, vec3 n, float o) {
  float k = dot(n, soleil.xyz), j = smoothstep(-.06, .30, k) * (.72 + .28 * clamp(k, 0., 1.)) * o;
  return c * (SOLEIL * j + mix(HERBE, CIEL, .5 + .5 * n.y) * (1. - .22 * j) + feux(p, n)); }
vec3 air(vec3 c, vec3 p) { vec3 d = p - oeil.xyz; float l = length(d), s = pow(max(dot(d / l, soleil.xyz), 0.), 6.); return mix(c, AIR + vec3(.28, .18, .05) * s, 1. - exp(-max(l - 60., 0.) * .00042)); }
vec4 sortir(vec3 c) { c = max(c, 0.); c = c * (1. + c * .10) / (1. + c * .32); return vec4(mix(c * 12.92, 1.055 * pow(c, vec3(1. / 2.4)) - .055, step(.0031308, c)), 1); }
`;
// La place du marché, en terre battue : son milieu, son rayon.
import { surRoute, MARCHE } from "./trajet.js"; export const AIRE = [...surRoute(MARCHE, 5.5), 7];
const SOL = `const vec3 AIRE = vec3(${AIRE.map(x => x.toFixed(2)).join()});uniform sampler2D hauteurs, pentes, pousse; uniform vec4 route[2];
float routeZ(float x) { return route[0].x * sin(x / route[0].y + route[0].z) + route[0].w * sin(x / route[1].x + route[1].y) + route[1].z; }
float routeP(float x) { return route[0].x / route[0].y * cos(x / route[0].y + route[0].z) + route[0].w / route[1].x * cos(x / route[1].x + route[1].y); }
float deRoute(vec2 q) { float k = routeP(q.x); return (q.y - routeZ(q.x)) / sqrt(1. + k * k); }
float sentier(vec2 q) { float u = q.y - routeZ(q.x), t = (158. - u) / 153.; if (u < 3. || u > 160.) return 9.; float r = 9.; for (float c = -1.; c < 2.; c += 2.) r = min(r, abs(q.x - (-20. + c * (4. + 76. * t) + 9. * t * sin(8.5 * t + c)))); return r * .75; }
float haut2(vec2 q) { vec2 g = clamp(q + 256., 0., 511.99); ivec2 i = ivec2(g); vec2 f = g - vec2(i); float a = texelFetch(hauteurs, i, 0).r, b = texelFetch(hauteurs, i + ivec2(1, 0), 0).r, c = texelFetch(hauteurs, i + ivec2(0, 1), 0).r, d = texelFetch(hauteurs, i + 1, 0).r;
  return f.y >= f.x ? a + f.y * (c - a) + f.x * (d - c) : a + f.x * (b - a) + f.y * (d - b); }
// La couleur de la terre et de l'herbe, en touches : le sol et les brins lisent la même. w : 1 là où l'herbe pousse.
vec4 terre(vec2 q, float pente, float loin) {
  vec4 a = texture(bruit, q * .0031), b = texture(bruit, q * .021 + .3), c = texture(bruit, vec2(q.x * .11 + q.y * .03, q.y * .19));
  float t = a.r * .55 + b.g * .33 + (c.b - .5) * .30;
  vec3 v = mix(vec3(.075, .215, .028), vec3(.165, .375, .040), smoothstep(.22, .52, t)); v = mix(v, vec3(.315, .490, .060), smoothstep(.50, .74, t)); v = mix(v, vec3(.43, .47, .11), .55 * smoothstep(.56, .78, a.b));
  float d = abs(deRoute(q)), e = (b.r - .5) * 1.3 + (c.g - .5) * .55, r = smoothstep(.35, -.35, d - route[1].w - .25 + e * .8);
  float orn = exp(-pow((d - .86) / .36, 2.)), touffe = smoothstep(.56, .70, b.b + .22 * c.r - .5 * orn) * smoothstep(1.05, .15, d) + 0.;
  vec3 m = mix(vec3(.245, .165, .098), vec3(.43, .325, .215), smoothstep(.25, .75, c.r * .45 + b.g * .55)); m = mix(m, vec3(.50, .40, .285), .55 * orn); m *= .92 + .16 * step(.52, texture(bruit, vec2(q.x * .05, q.y * .9)).g);
  r *= 1. - touffe; { float k = length(q - AIRE.xy) + (b.r - .5) * 1.5 + (c.g - .5) * .5, v = smoothstep(AIRE.z + .35, AIRE.z - .35, k); m = mix(m, m * 1.06 + .01, v); r = max(r, v); } float s = smoothstep(.75, .25, sentier(q) + e * .5) * .85; r = max(r, s);
  float roc = smoothstep(.95, 1.30, pente + (b.g - .5) * .7); vec3 p = mix(vec3(.26, .245, .225), vec3(.47, .445, .40), smoothstep(.3, .7, c.r * .5 + b.r * .5));
  return vec4(mix(mix(v, m, r), p, roc), (1. - r) * (1. - roc)); }
`;
const QUAT = `vec3 tourner(vec4 q, vec3 v) { return v + 2. * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
`;
const OBJET_V = (fixe) => `layout(location=0) in uvec4 a0; layout(location=1) in vec3 aN; layout(location=2) in uint aM; layout(location=3) in vec4 aT; layout(location=4) in vec2 aU; layout(location=5) in uvec3 aO; layout(location=6) in uvec2 aW;
${fixe ? "layout(location=8) in vec4 iP; layout(location=9) in vec4 iQ;" : "uniform sampler2D poses; uniform vec4 base;"}
uniform vec3 p0, p1; uniform mat4 M; uniform int objet; uniform sampler2D matieres; uniform vec4 oeil2; uniform float temps;
${QUAT}
out vec3 vP, vN; out vec4 vT; out vec2 vU; flat out vec4 vA, vB; flat out float vR;
${fixe ? "" : "vec4 lire(int i, int k) { i = i * 2 + k; return texelFetch(poses, ivec2(i & 1023, i >> 10), 0); } vec4 mul(vec4 a, vec4 b) { return vec4(a.w * b.xyz + b.w * a.xyz + cross(a.xyz, b.xyz), a.w * b.w - dot(a.xyz, b.xyz)); }"}
void main() {
  vec3 p = mix(p0, p1, vec3(a0.xyz) / 65535.), n = aN, t = aT.xyz; vA = texelFetch(matieres, ivec2(int(aM) * 2, objet), 0); vB = texelFetch(matieres, ivec2(int(aM) * 2 + 1, objet), 0); vR = 0.;
  ${fixe ? `if (vB.w > .5) { float s = sin(temps * 1.7 + iP.x + p.x * 2.) + sin(temps * 2.9 + iP.z + p.z * 3.); p.xz += .012 * s * smoothstep(1.5, 6., p.y); }
  vP = iP.xyz + tourner(iQ, p * iP.w); n = tourner(iQ, n); t = tourner(iQ, t);` : `if (base.y >= 0. && aO.x != 65535u) {
    vec3 w = vec3(aW, 255u - aW.x - aW.y) / 255.; vec4 r = vec4(0), d = vec4(0), q0 = lire(int(base.y) + int(aO.x), 0);
    for (int k = 0; k < 3; ++k) if (w[k] > 0.) { int o = int(base.y) + int(aO[k]); vec4 q = lire(o, 0); vec3 x = lire(o, 1).xyz; float s = dot(q, q0) < 0. ? -w[k] : w[k]; r += s * q; d += s * .5 * mul(vec4(x, 0), q); }
    float l = 1. / length(r); r *= l; d *= l; vec3 x = 2. * (r.w * d.xyz - d.w * r.xyz + cross(r.xyz, d.xyz)); vP = (tourner(r, p) + x) * base.z; n = tourner(r, n); t = tourner(r, t);
  } else { int i = int(base.x) + int(a0.w); vec4 q = lire(i, 0), x = lire(i, 1); vP = x.xyz + tourner(q, p * base.z); n = tourner(q, n); t = tourner(q, t); vR = x.w; }`}
  vN = n; vT = vec4(t, aT.w); vU = aU; gl_Position = M * vec4(vP, 1); }`;
export const PROGRAMMES = {
  objet: [ENTETE + OBJET_V(false), null], decor: [ENTETE + OBJET_V(true), null],
  objetOmbre: [ENTETE + OBJET_V(false), "void main() {}"], decorOmbre: [ENTETE + OBJET_V(true), "void main() {}"],
  mur: [ENTETE + `layout(location=0) in vec3 aP; layout(location=1) in vec3 aN; layout(location=2) in vec4 aC; uniform mat4 M; out vec3 vP, vN; out vec4 vC; void main() { vP = aP; vN = aN; vC = aC; gl_Position = M * vec4(aP, 1); }`,
    LUMIERE + `in vec3 vP, vN; in vec4 vC; out vec4 o; void main() { vec3 n = normalize(vN); vec3 a = abs(n); vec2 q = a.y > .6 ? vP.xz : a.x > a.z ? vP.zy : vP.xy; float t = texture(bruit, q * .45).r * .5 + texture(bruit, q * 1.7).g * .5; vec3 c = vC.rgb * (.82 + .42 * smoothstep(.35, .65, t)); c = mix(c, vec3(.13, .24, .05), .6 * smoothstep(.62, .75, texture(bruit, q * .2).b) * step(.2, n.y)); c *= .45 + .55 * vC.a; o = sortir(air(eclairer(c, vP, n, ombre(vP, n)), vP)); }`],
  murOmbre: [ENTETE + `layout(location=0) in vec3 aP; uniform mat4 M; void main() { gl_Position = M * vec4(aP, 1); }`, "void main() {}"],
  // Un carré de terre : ses bords plongent un peu, pour qu'aucun jour ne se voie entre deux finesses.
  sol: [ENTETE + `layout(location=0) in vec3 aG; layout(location=1) in vec4 iC; uniform sampler2D hauteurs; uniform vec3 grille; uniform mat4 M; out vec3 vP;
    void main() { vec2 c = iC.xy + aG.xy * iC.z; float h = texelFetch(hauteurs, ivec2(c), 0).r; vP = vec3(grille.x + c.x * grille.z, h, grille.y + c.y * grille.z); vP.y -= aG.z * grille.z * iC.z * .6; gl_Position = M * vec4(vP, 1); }`,
    LUMIERE + SOL + `in vec3 vP; out vec4 o; uniform float lointain; void main() { vec2 g = lointain > .5 ? (vP.xz + 2048.) / 16. : vP.xz + 256.; if (lointain > .5 && max(abs(vP.x), abs(vP.z)) < 255.5) discard; vec2 p = texture(pentes, (g + .5) / vec2(textureSize(pentes, 0))).rg; vec3 n = normalize(vec3(-p.x, 1, -p.y));
      float l = length(vP - oeil.xyz); vec4 t = terre(vP.xz, length(p), l); vec3 c = t.rgb; float f = t.w * (1. - smoothstep(30., 260., l) * .6); vec4 b = texture(bruit, vP.xz * vec2(.33, .47)), d = texture(bruit, vP.xz * 1.4); c *= 1. + f * (.42 * (b.g - .5) + .30 * (d.r - .5)); if (lointain > .5) { float bois = smoothstep(.50, .56, texture(bruit, vP.xz * .0016).g + .10 * (texture(bruit, vP.xz * .012).r - .5)); c = mix(c, vec3(.05, .15, .035) * (1. + .5 * b.r), bois * smoothstep(1.1, .5, length(p))); }
      o = sortir(air(eclairer(c, vP, n, ombre(vP, n)), vP)); }`],
  solOmbre: [ENTETE + `layout(location=0) in vec3 aG; layout(location=1) in vec4 iC; uniform sampler2D hauteurs; uniform vec3 grille; uniform mat4 M; void main() { vec2 c = iC.xy + aG.xy * iC.z; gl_Position = M * vec4(grille.x + c.x * grille.z, texelFetch(hauteurs, ivec2(c), 0).r - .15, grille.y + c.y * grille.z, 1); }`, "void main() {}"],
  herbe: [ENTETE + LUMIERE + SOL + `uniform vec4 touffe; uniform vec4 centre; uniform float temps; centroid out vec3 vC;
    float h1(ivec2 p) { uint h = uint(p.x) * 374761393u + uint(p.y) * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return float((h ^ (h >> 16)) & 65535u) / 65535.; }
    void main() { int n = int(touffe.x); ivec2 k = ivec2(gl_InstanceID % n, gl_InstanceID / n) - n / 2 + ivec2(floor(centre.xy / touffe.y)); float a = h1(k), b = h1(k + 7919), c = h1(k + 104729), e = h1(k + 15485863);
      vec2 q = (vec2(k) + vec2(a, b)) * touffe.y; float d = length(q - centre.xy), fin = 1. - smoothstep(touffe.z * .72, touffe.z, d), deb = smoothstep(touffe.w * .8, touffe.w * 1.1, d); gl_Position = vec4(0, 0, -9, 1); vC = vec3(0);
      float w = length(q - oeil.xz); if (fin * deb <= 0. || max(abs(q.x), abs(q.y)) > 250.) return; float y = haut2(q); vec3 o = vec3(q.x, y, q.y); vec4 z = VP * vec4(o, 1); if (z.w < .05 || abs(z.x) > z.w * 1.08 + .8 || z.y < -z.w * 1.1 - 1.5) return;
      vec2 pe = texture(pentes, (q + 256.5) / 513.).rg; vec4 t = terre(q, length(pe), w); float pr = texture(pousse, (q + 256.5) / 513.).r; if (t.w < .55 + .3 * c) return;
      bool fleur = e > .9972 && touffe.y < .2; float H = (.13 + .12 * c) * fin * deb * smoothstep(.4, .9, t.w) * (1. + 4.2 * smoothstep(1., 2., pr)) , L = touffe.y * (.085 + .05 * b) * (1. + w * .012) * fin * deb;
      int v = gl_VertexID; float u = float(v / 2) / 2., s = v == 4 ? 0. : float(v % 2) * 2. - 1.; float an = a * 6.283; vec2 dir = vec2(cos(an), sin(an)); float v0 = texture(bruit, q * .012 + temps * vec2(.021, .013)).r, pl = (.25 + .5 * b) + (v0 - .45) * 1.1;
      vec3 p = o + vec3(0, H * u * (1. - .12 * pl * u), 0) + vec3(dir.x, 0, dir.y) * H * pl * u * u * .7; p += droite.xyz * s * L * (1. - u * .75);
      if (fleur) { float g = float(v == 0 ? 0 : v == 1 ? 1 : v == 2 ? 4 : v == 3 ? 2 : 3) * 1.2566 + a; p = o + vec3(0, H * 1.02, 0) + (droite.xyz * cos(g) + haut.xyz * sin(g)) * .019 * fin; }
      vec3 N = normalize(vec3(-pe.x, 1, -pe.y)); vec3 C = t.rgb * mix(.80, 1.24, u) * (.90 + .2 * c); C = mix(C, vec3(.52, .56, .13), .35 * u * step(.86, b)); if (fleur) C = c < .45 ? vec3(.95, .93, .88) : c < .75 ? vec3(.95, .68, .10) : vec3(.25, .36, .92);
      vC = air(eclairer(C, o, N, ombre(o + vec3(0, .1, 0), N)), o); gl_Position = VP * vec4(p, 1); }`, `centroid in vec3 vC; out vec4 o; ` + "%SORTIR%" + `void main() { o = sortir(vC); }`],
  ciel: [ENTETE + `out vec2 vQ; void main() { vQ = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 4. - 1.; gl_Position = vec4(vQ, .9999999, 1); }`, LUMIERE + `in vec2 vQ; out vec4 o; void main() {
      vec3 d = normalize(avant.xyz + droite.xyz * vQ.x * ecran.x / avant.w + haut.xyz * vQ.y / avant.w); float h = max(d.y, 0.); vec3 c = mix(vec3(.40, .62, .88), vec3(.075, .235, .60), pow(h, .48)); c = mix(vec3(.60, .76, .90), c, smoothstep(0., .13, h)); float s = max(dot(d, soleil.xyz), 0.); c += vec3(1, .78, .42) * (.20 * pow(s, 9.) + 2.5 * smoothstep(.9991, .9995, s));
      if (d.y > .01) { vec2 q = d.xz / (d.y + .17) * .115 + ecran.z * .0004; vec2 w = vec2(texture(bruit, q * .7).r, texture(bruit, q * .7 + .4).g) - .5; q += w * .22; float a = texture(bruit, vec2(q.x * .55, q.y * 1.5)).r * .62 + texture(bruit, vec2(q.x * 1.7, q.y * 3.9) + .2).g * .28 + texture(bruit, q * 6.).b * .10; float k = smoothstep(.535, .63, a) * smoothstep(.02, .20, d.y), bord = smoothstep(.535, .575, a) - .55 * smoothstep(.60, .70, a); c = mix(c, mix(vec3(.66, .78, .92), vec3(1.05, 1.0, .93), clamp(bord, 0., 1.)), k * .86); }
      o = sortir(c); }`],
  // Les volutes : des paquets peints, clairs au soleil, sombres dessous, brûlants au cœur.
  volute: [ENTETE + `layout(location=0) in vec4 iP; layout(location=1) in vec4 iA; layout(location=2) in vec4 iB; out vec2 vQ; flat out vec4 vA, vB; out vec3 vP; flat out float vR; void main() { vQ = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.; float a = iB.y * .7; vec2 q = mat2(cos(a), sin(a), -sin(a), cos(a)) * vQ; vR = iP.w * 1.45; vP = iP.xyz + (droite.xyz * vQ.x + haut.xyz * vQ.y) * vR; vA = iA; vB = iB; gl_Position = VP * vec4(vP, 1); }`,
    LUMIERE + `in vec2 vQ; flat in vec4 vA, vB; in vec3 vP; flat in float vR; out vec4 o; uniform sampler2D profondeur; void main() {
      float r = length(vQ); if (r > 1.) discard; vec2 q = vQ * .17 + vB.y * vec2(.137, .291); float n = texture(bruit, q + vB.x * .012).r * .6 + texture(bruit, q * 2.7 - vB.x * .02).g * .4; float a = smoothstep(1., .62, r + (n - .5) * 1.25);
      float z = texelFetch(profondeur, ivec2(gl_FragCoord.xy), 0).r, N = droite.w, F = haut.w; float l = N * F / (F - z * (F - N)), m = dot(vP - oeil.xyz, avant.xyz); a *= smoothstep(0., .4 * vR, l - m + .15 * vR) * smoothstep(.3, 1.6, m);
      float dens = vA.z + vA.w, feu = clamp(vA.x, 0., 1.5); vec3 s = normalize(vec3(vQ + (n - .5) * .9, sqrt(max(1. - r * r, .02)))); vec3 N3 = droite.xyz * s.x + haut.xyz * s.y - avant.xyz * s.z; float j = smoothstep(-.25, .45, dot(N3, soleil.xyz) + (n - .5) * .5);
      vec3 c = mix(vec3(.060, .055, .058), vec3(.60, .50, .36), clamp(vA.w / max(dens, 1e-3), 0., 1.)); if (vB.w > .5) c = vec3(.85, .88, .92); c *= mix(vec3(.50, .62, .86), vec3(1.55, 1.38, 1.08), j);
      c += vec3(.9, .28, .04) * feu * .5; a *= clamp(1. - exp(-dens * 2.6), 0., 1.) * (1. - .85 * smoothstep(.05, .5, feu));
      o = sortir(air(c, vP)); o = vec4(o.rgb * a, a); }`],
  // Le feu : chaque bouffée et chaque langue ajoute sa chaleur dans une image à part, puis l'ensemble se peint comme une seule masse.
  ardeur: [ENTETE + `layout(location=0) in vec4 iP; layout(location=1) in vec4 iA; layout(location=2) in vec4 iB; out vec2 vQ; flat out vec4 vA; out float vM; void main() { vQ = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.; float petit = 1. - smoothstep(.1, .6, iP.w), r = iP.w * mix(1.45, 2.1, petit); vec3 p = iP.xyz + droite.xyz * vQ.x * r + (vec3(0, 1, 0) * petit + haut.xyz * (1. - petit)) * (vQ.y * r * (1. + .7 * petit) + r * .35 * petit); vM = dot(p - oeil.xyz, avant.xyz) - iP.w * .5; vA = vec4(smoothstep(.03, .35, iA.x) * (1. - petit * (.4 + .6 * smoothstep(.02, .3, iB.x))), clamp(iA.x, 0., 1.2), .05 + .8 * iP.w * (1. - petit), iB.y); gl_Position = VP * vec4(p, 1); }`,
    `in vec2 vQ; flat in vec4 vA; in float vM; out vec4 o; uniform sampler2D profondeur, bruit; void main() { float k = 1. - dot(vQ, vQ); if (k <= 0.) discard; float z = texelFetch(profondeur, min(ivec2(gl_FragCoord.xy * 2.), textureSize(profondeur, 0) - 1), 0).r, N = droite.w, F = haut.w, w = k * k * vA.x * smoothstep(-.02, vA.z, N * F / (F - z * (F - N)) - vM) * smoothstep(.2, .9, vM); w *= smoothstep(.25, .75, texture(bruit, vQ * .11 + vA.w * vec2(.137, .291)).r + .35 * (1. - dot(vQ, vQ)) - .1); o = vec4(w, w * vA.y, w * vM, w * vQ.y); }`],
  langue: [ENTETE + `layout(location=0) in vec4 iP; layout(location=1) in vec4 iA; uniform float temps; out vec2 vQ; out float vM; flat out float vR; void main() { vQ = vec2(gl_VertexID & 1, gl_VertexID >> 1); float u = vQ.y * 1.15 - .15; vec2 pli = vec2(sin(temps * 7.3 + iA.w * 5.), cos(temps * 5.9 + iA.w * 3.)) * .16 * u * u; vec3 b = iP.xyz + vec3(iA.x + pli.x, 1, iA.y + pli.y) * iP.w * u, p = b + droite.xyz * (vQ.x - .5) * iA.z * 2.6; vM = dot(p - oeil.xyz, avant.xyz) - .03; vR = iA.w; gl_Position = VP * vec4(p, 1); }`,
    `in vec2 vQ; in float vM; flat in float vR; out vec4 o; uniform sampler2D profondeur; void main() { float u = vQ.y, x = (vQ.x - .5) * 2., l = (1. - u) * sqrt(min(u * 5. + .1, 1.)) + .02, k = max(1. - x * x / (l * l + .02), 0.) * smoothstep(0., .12, u) * smoothstep(1., .75, u); float z = texelFetch(profondeur, min(ivec2(gl_FragCoord.xy * 2.), textureSize(profondeur, 0) - 1), 0).r, N = droite.w, F = haut.w, w = k * (1. - .55 * u) * .75 * smoothstep(-.02, .05, N * F / (F - z * (F - N)) - vM) * smoothstep(.4, 1.3, vM); o = vec4(w, w * (1. - .5 * u), w * vM, w * (u * 2. - 1.)); }`],
  brasier: [ENTETE + `out vec2 vQ; void main() { vQ = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; gl_Position = vec4(vQ * 2. - 1., 0, 1); }`,
    LUMIERE + `in vec2 vQ; out vec4 o; uniform sampler2D ardeur; uniform float temps; void main() {
      vec4 s = texture(ardeur, vQ); if (s.r < .02) discard; float m = s.b / s.r, chaud = s.g / s.r, cote = s.a / s.r; vec2 e = vQ * 2. - 1.; vec3 p = oeil.xyz + (avant.xyz + (droite.xyz * e.x * ecran.x + haut.xyz * e.y) / avant.w) * m; vec2 q = vec2(dot(p, droite.xyz), p.y) * max(1., 2.5 / m);
      vec2 w = vec2(texture(bruit, q * .9 - vec2(0, temps * .55)).r, texture(bruit, q * .9 + vec2(.4, -temps * .5)).g) - .5; q += w * .10;
      float n = (texture(bruit, q * vec2(.34, .22) - vec2(0, temps * .22)).r - .5) * .9 + (texture(bruit, q * vec2(1.25, .7) - vec2(0, temps * .62)).g - .5) * .75 + (texture(bruit, q * vec2(3.2, 1.9) - vec2(0, temps * 1.3)).b - .5) * .35;
      float d = 1. - exp(-s.r * .62), k = d * (.70 + .22 * min(chaud, 1.)) - .10 * max(cote, 0.) + n * (.62 - .12 * d), a = smoothstep(.17, .25, k); if (a < .01) discard;
      vec3 c = mix(vec3(1.05, .10, .01), vec3(2.1, .52, .04), smoothstep(.20, .34, k)); c = mix(c, vec3(2.6, 1.15, .13), smoothstep(.36, .56, k)); c = mix(c, vec3(2.8, 1.95, .62), smoothstep(.70, .92, k + .10 * (chaud - .6)));
      // Une grosse boule se creuse : des bourrelets clairs, des plis rouges et sombres qui gagnent quand elle refroidit.
      float masse = smoothstep(1.2, 4., s.r); if (masse > 0.) { vec2 g = e * vec2(ecran.x, 1) / avant.w * 1.7 + w * .22 - vec2(0, temps * .18); float b1 = 1. - abs(texture(bruit, g).r * 2. - 1.), b2 = 1. - abs(texture(bruit, g * 2.3 + .37 + b1 * .06).g * 2. - 1.), b3 = texture(bruit, g * 5.1 - vec2(0, temps * .3)).b;
        float t = .33 + (b1 - .62) * .85 + (b2 - .62) * .55 + (b3 - .5) * .35 + .55 * (min(chaud, 1.) - .62) - .16 * cote; vec3 f = mix(vec3(.30, .035, .012), vec3(1.25, .17, .015), smoothstep(.10, .30, t)); f = mix(f, vec3(2.2, .62, .05), smoothstep(.30, .48, t)); f = mix(f, vec3(2.6, 1.25, .16), smoothstep(.50, .68, t)); f = mix(f, vec3(2.8, 1.95, .62), smoothstep(.78, .95, t)); c = mix(c, f, masse); } o = vec4(sortir(air(c, p)).rgb * a, a * mix(.55, .93, smoothstep(.2, .5, k))); }`],
  eclat: [ENTETE + QUAT + `layout(location=0) in vec4 iP; layout(location=1) in vec4 iQ; layout(location=2) in vec4 iC; layout(location=3) in vec4 iD; out vec3 vN, vP; flat out vec3 vC; void main() { int f = gl_VertexID / 6, k = gl_VertexID % 6; vec2 q = vec2[6](vec2(-1), vec2(1, -1), vec2(1), vec2(-1), vec2(1), vec2(-1, 1))[k]; float s = f < 3 ? 1. : -1.; int a = f % 3; vec3 p, n = vec3(0); p[a] = s; p[(a + 1) % 3] = q.x; p[(a + 2) % 3] = q.y; n[a] = s; vec3 d = vec3(iP.w, iC.w, iD.x); vP = iP.xyz + tourner(iQ, p * d * (1. - .35 * abs(p.yzx) * step(.5, fract(iD.y * .37)))); vN = tourner(iQ, n); vC = iC.rgb; gl_Position = VP * vec4(vP, 1); }`,
    LUMIERE + `in vec3 vN, vP; flat in vec3 vC; out vec4 o; void main() { vec3 n = normalize(vN); o = sortir(air(eclairer(vC, vP, n, ombre(vP, n)), vP)); }`],
  // Ce qu'une balle arrache : des grains que l'air freine, puis un voile de poudre.
  gerbe: [ENTETE + `uniform vec4 G[6]; uniform int voile; out vec2 vQ; out vec3 vP; flat out vec4 vC; flat out float vI; float h(float n) { return fract(sin(n * 12.9898 + G[5].w * .731) * 43758.5453); }
    void main() { vQ = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.; float i = float(gl_InstanceID) + .5; vI = h(i + 53.); float t = G[0].w; vec3 a = normalize(G[1].xyz), b = normalize(cross(a, abs(a.y) < .9 ? vec3(0, 1, 0) : vec3(1, 0, 0))), c = cross(a, b); float o = G[1].w * (voile == 1 ? 1.1 : 1.) * sqrt(-2. * log(h(i) + .002)), f = h(i + 91.) * 6.283, v = G[2].x * mix(.25, 1., h(i + 37.)) * (voile == 1 ? .35 : 1.); vec3 d = normalize(a * cos(min(o, 1.5)) + (b * cos(f) + c * sin(f)) * sin(min(o, 1.5)));
      float k = voile == 1 ? 7. : 2.2 + 3. * h(i + 5.), e = (1. - exp(-k * t)) / k; vec3 p = G[0].xyz + d * v * e + vec3(0, -.5 * G[4].w * t * t * (voile == 1 ? .02 : .8), 0) + G[3].xyz * (t - e) * (voile == 1 ? .8 : .2); float vie = t / G[3].w, r = voile == 1 ? (.06 + .5 * sqrt(G[2].w) + .9 * G[2].y) * (1. + 5. * (1. - exp(-4. * t))) * (.6 + .8 * h(i + 3.)) : (.004 + .012 * h(i + 11.)) * (1. + 12. * G[2].y);
      r = max(r, voile == 1 ? 0. : .0011 * length(p - oeil.xyz) / avant.w); vP = p + (droite.xyz * vQ.x + haut.xyz * vQ.y) * r; vC = voile == 1 ? vec4(G[5].rgb, .34 * pow(1. - clamp(vie, 0., 1.), 1.3)) : vec4(G[4].rgb * (.7 + .6 * h(i + 2.)), 1. - smoothstep(.7, 1., vie)); gl_Position = VP * vec4(vP, 1); }`,
    LUMIERE + `in vec2 vQ; in vec3 vP; flat in vec4 vC; flat in float vI; out vec4 o; uniform int voile; uniform vec4 G[6]; uniform sampler2D profondeur; void main() { float r = length(vQ), a = voile == 1 ? smoothstep(.95, .35, r + 1.3 * (texture(bruit, vQ * .22 + vec2(vI * 7.3, vI * 3.1)).r - .5)) * smoothstep(1., .55, r) : step(r, 1.); float z = texelFetch(profondeur, ivec2(gl_FragCoord.xy), 0).r, N = droite.w, F = haut.w; a *= vC.a * smoothstep(-.02, voile == 1 ? .9 : .01, N * F / (F - z * (F - N)) - dot(vP - oeil.xyz, avant.xyz)); if (voile == 1) a *= mix(1., smoothstep(0., .35, vP.y - G[0].y), smoothstep(.5, .9, G[1].y)); if (a < .01) discard; o = vec4(sortir(air((voile == 1 ? vC.rgb * mix(vec3(.62, .66, .78), vec3(1.32, 1.18, .96), smoothstep(-.6, .7, vQ.y + .5 * vQ.x * soleil.x + 1.2 * (texture(bruit, vQ * .35 + vI * 5.).r - .5))) : vC.rgb), vP)).rgb * a, a); }`],
  // Un trait qui fait face à l'œil : balles, étincelles, jets de liquide, feu d'un canon.
  trait: [ENTETE + `layout(location=0) in vec4 iA; layout(location=1) in vec4 iB; layout(location=2) in vec4 iC; out vec2 vQ; flat out vec4 vC; out vec3 vP; void main() { vQ = vec2(float(gl_VertexID >> 1), float(gl_VertexID & 1) * 2. - 1.); vec3 p = mix(iA.xyz, iB.xyz, vQ.x), s = cross(iB.xyz - iA.xyz, p - oeil.xyz); s /= max(length(s), 1e-5); float w = max(mix(iA.w, iB.w, vQ.x), iC.a < 0. ? .0009 * length(p - oeil.xyz) / avant.w : 0.); vP = p + s * vQ.y * w; vC = iC; gl_Position = VP * vec4(vP, 1); }`,
    LUMIERE + `in vec2 vQ; flat in vec4 vC; in vec3 vP; out vec4 o; uniform sampler2D profondeur; void main() { float a = 1. - vQ.y * vQ.y; float q = abs(vC.a); if (q > 1.5) { float n = texture(bruit, vec2(vQ.x * .3 + q, vQ.y * .2)).r; a = smoothstep(.0, .35, (1. - abs(vQ.y)) * sqrt(max(1. - vQ.x, 0.)) * 1.3 + (n - .5) * .7); q = 1.; } float z = texelFetch(profondeur, ivec2(gl_FragCoord.xy), 0).r, N = droite.w, F = haut.w; a *= q * step(dot(vP - oeil.xyz, avant.xyz), N * F / (F - z * (F - N)) + .03); if (a < .01) discard; o = vec4(sortir(vC.rgb).rgb * a, a * .6); }`],
  tableau: [ENTETE + `out vec2 vQ; void main() { vQ = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; gl_Position = vec4(vQ * 2. - 1., 0, 1); }`, `in vec2 vQ; out vec4 o; uniform sampler2D image, bruit; uniform vec4 reglage; void main() { vec2 q = vQ, u = (q - .5) * vec2(ecran.x, 1); vec3 c = texture(image, q).rgb; vec2 e = .75 / vec2(textureSize(image, 0)); vec3 f = .25 * (texture(image, q + e).rgb + texture(image, q - e).rgb + texture(image, q + vec2(e.x, -e.y)).rgb + texture(image, q - vec2(e.x, -e.y)).rgb); c += (c - f) * .35; float l = dot(c, vec3(.3, .59, .11)); c = mix(vec3(l), c, 1.08); c = mix(c, c * c * (3. - 2. * c), .22);
      c *= 1. - .20 * smoothstep(.45, 1.05, length(u)); c = mix(c, vec3(.45, .04, .02), reglage.x * smoothstep(.35, .95, length(u))); c = mix(c, vec3(dot(c, vec3(.33))) * .6, reglage.y); o = vec4(c, 1); }`],
};
const PEINT = LUMIERE + `in vec3 vP, vN; in vec4 vT; in vec2 vU; flat in vec4 vA, vB; flat in float vR; out vec4 o; uniform sampler2DArray teintes, teintesFines, reliefs; uniform float propre;
void main() {
  vec3 c = vA.y > .5 ? texture(teintesFines, vec3(vU, vA.x)).rgb : texture(teintes, vec3(vU, vA.x)).rgb; vec4 r = texture(reliefs, vec3(vU, vA.z));
  vec3 v = normalize(oeil.xyz - vP), n = normalize(vN); if (vB.w < .5 && !gl_FrontFacing) n = -n; vec3 t = vT.xyz - n * dot(vT.xyz, n); vec2 xy = r.xy * 2. - 1.; if (dot(t, t) > 1e-5) { t = normalize(t); n = normalize(n * sqrt(max(1. - dot(xy, xy), .05)) + t * xy.x + cross(n, t) * vT.w * xy.y); }
  float s = floor(vR) / 255., b = fract(vR), g = clamp(r.z, .05, 1.), m = vB.y; c = mix(c, vec3(.018, .016, .017), s * .92);
  float om = propre > .5 ? 1. : ombre(vP, n); if (propre > .5) { vec3 q = (O[0] * vec4(vP + n * .2, 1)).xyz; om = texture(ombre0, q); }
  vec3 k = eclairer(c * (1. - .35 * m), vP, n, om); if (vB.w > .5) k += c * vec3(.9, .8, .2) * .30 * pow(max(dot(-v, soleil.xyz), 0.), 2.) * om;
  vec3 h = normalize(v + soleil.xyz); float e = exp2(10. * (1. - g) + 1.), sp = pow(max(dot(n, h), 0.), e); sp = mix(sp, smoothstep(.25, .6, sp), .6) * (1. - g * .75) * om; vec3 f0 = mix(vec3(.05), c, m); float fr = pow(1. - max(dot(n, v), 0.), 4.);
  k += SOLEIL * sp * (f0 * 2.2 + .10 * vB.z) * (1. - s); vec3 rf = reflect(-v, n); k += mix(HERBE, CIEL * 1.9, smoothstep(-.25, .35, rf.y)) * mix(f0 * m * .75, vec3(.38), fr * (1. - .7 * g)) * (1. - s);
  k += (CIEL * .5 + SOLEIL * .28 * om) * c * fr * .9; k += b * vec3(2.2, .45, .05) * step(.45, texture(bruit, vU * 2.).r + b * .5);
  float al = 1.; if (vA.w > .3) { float w = fract(dot(vP, vec3(1.1, 1.6, .9)) * 1.3), tr = smoothstep(.10, .13, w) * smoothstep(.30, .27, w) + .6 * smoothstep(.36, .38, w) * smoothstep(.44, .42, w); al = min(.34 + .5 * fr + .26 * tr, .9); k = mix(k * .5, vec3(.50, .74, .92), .55 + .4 * fr) + vec3(.35) * tr + SOLEIL * sp; } o = sortir(propre > .5 ? k : air(k, vP)); o.a = al; }`;
PROGRAMMES.objet[1] = PROGRAMMES.decor[1] = PEINT;
// De loin, un arbre est une plaque : on l'a photographié une fois sous huit angles, couleur et relief.
PROGRAMMES.portrait = [PROGRAMMES.decor[0], `in vec3 vN; in vec2 vU; flat in vec4 vA; layout(location=0) out vec4 o; layout(location=1) out vec4 oN; uniform sampler2DArray teintes; void main() { vec3 n = normalize(vN); o = vec4(texture(teintes, vec3(vU, vA.x)).rgb, 1); o.rgb = pow(o.rgb, vec3(1. / 2.2)); oN = vec4(n * .5 + .5, 1); }`];
PROGRAMMES.plaque = [ENTETE + QUAT + `layout(location=8) in vec4 iP; layout(location=9) in vec4 iQ; uniform vec3 p0, p1; uniform mat4 M; out vec2 vU; out vec3 vP; flat out float vV; flat out vec4 vQ;
  void main() { vec2 k = vec2(gl_VertexID & 1, gl_VertexID >> 1); vec3 c = (p0 + p1) * .5; float l = length(p1.xz - p0.xz) * .5, h = (p1.y - p0.y) * .5; vec3 m = iP.xyz + tourner(iQ, c) * iP.w; vec2 d = normalize(oeil.xz - m.xz); vec3 e = tourner(vec4(-iQ.xyz, iQ.w), vec3(d.x, 0, d.y)); vV = atan(e.x, e.z) / 6.2831853 * 8.; vP = m + (vec3(d.y, 0, -d.x) * (k.x * 2. - 1.) * l + vec3(0, (k.y * 2. - 1.) * h, 0)) * iP.w; vU = k; vQ = iQ; gl_Position = M * vec4(vP, 1); }`,
  LUMIERE + QUAT + `in vec2 vU; in vec3 vP; flat in float vV; flat in vec4 vQ; out vec4 o; uniform sampler2DArray portraits, portraitsN; void main() { float v = floor(vV + .5); v = mod(v + 8., 8.); vec4 c = texture(portraits, vec3(vU, v)); if (c.a < .42) discard; vec3 n = normalize(tourner(vQ, texture(portraitsN, vec3(vU, v)).xyz / max(c.a, .3) * 2. - 1.)); c.rgb = pow(c.rgb / c.a, vec3(2.2)); o = sortir(air(eclairer(c.rgb, vP, n, ombre(vP, n * 3.)) * 1.06, vP)); }`];
const SORTIE = LUMIERE.slice(LUMIERE.indexOf("vec4 sortir("));
PROGRAMMES.herbe[1] = PROGRAMMES.herbe[1].replace("%SORTIR%", SORTIE);
export const TETE_F = ENTETE;
