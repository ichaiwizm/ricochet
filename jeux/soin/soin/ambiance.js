// Ce qui flotte autour d'elle : bulles, billes de mousse, éclats de pâte, vapeur, flammes du soir. Tout est en réserves fixes, rien n'est créé pendant le jeu.
import * as T from 'three';
import { mergeVertices } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate, BRUIT } from './matiere.js';
import { surface, mets, tourne } from './formes.js';
import { creerChaton } from './chaton.js';

const { min, max, sqrt, sin, cos, PI, exp, random } = Math, TABLE = -1.8;
const MAX = { bulle: 34, bille: 90, etoile: 36, rond: 36, bougie: 8 };
const lisse = (a, b, x) => { const t = min(1, max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); };
const rebond = t => t >= 1 ? 1 : 1 + 2.4 * (t - 1) ** 3 + 1.4 * (t - 1) ** 2;            // dépasse un peu puis se pose
const FIN = '\n#include <tonemapping_fragment>\n#include <colorspace_fragment>\ngl_FragColor.rgb*=gl_FragColor.a;\n';
const voile = o => new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.CustomBlending, blendSrc: T.OneFactor, blendDst: T.OneMinusSrcAlphaFactor, ...o });

// Une réserve : `n` choses vivantes, rangées en tête. Celle qui finit cède sa place à la dernière.
class Reserve {
  constructor(max, geo, mat, scene, ombre) { this.max = max; this.n = 0; for (const k of ['x', 'y', 'z', 'u', 'v', 'w', 'r', 'age', 'vie', 'g', 'a', 'b']) this[k] = new Float32Array(max); this.m = new T.InstancedMesh(geo, mat, max); this.m.count = 0; this.m.frustumCulled = false; this.m.castShadow = this.m.receiveShadow = !!ombre; this.m.instanceMatrix.setUsage(T.DynamicDrawUsage); scene.add(this.m); }
  naitre(p, r, vie) { const i = this.n < this.max ? this.n++ : -1; if (i < 0) return i; this.x[i] = p.x; this.y[i] = p.y; this.z[i] = p.z; this.r[i] = r; this.vie[i] = vie; this.age[i] = 0; this.g[i] = random(); this.u[i] = this.v[i] = this.w[i] = this.a[i] = this.b[i] = 0; return i; }
  oter(i) { const j = --this.n; if (i !== j) { for (const k of CHAMPS) this[k][i] = this[k][j]; const c = this.m.instanceColor; if (c) c.array.copyWithin(i * 3, j * 3, j * 3 + 3), c.needsUpdate = true; } }
  montrer() { this.m.count = this.n; this.m.visible = this.n > 0; if (this.n) this.m.instanceMatrix.needsUpdate = true; }
}
const CHAMPS = ['x', 'y', 'z', 'u', 'v', 'w', 'r', 'age', 'vie', 'g', 'a', 'b'];

function etoile() {                                            // cinq branches rondes et gonflées
  const g = new T.SphereGeometry(1, 100, 26); g.rotateX(PI / 2); const p = g.attributes.position;
  for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i), a = Math.atan2(x, y), R = .64 + .36 * (.5 + .5 * cos(5 * a)) ** .9, q = Math.hypot(x, y); p.setXYZ(i, x * R, y * R, p.getZ(i) * (.46 + .08 * (1 - q))); }
  g.deleteAttribute('uv'); g.deleteAttribute('normal'); const h = mergeVertices(g, 1e-4); h.computeVertexNormals(); return h;
}

export function creerAmbiance(ctx) {
  const { scene, cam, tete } = ctx, temps0 = { value: 0 }, nuit = { value: 0 }; let butNuit = 0, pret = false, silence = 0, reste = 0, resteE = 0;
  const chaton = ctx.chaton ?? (ctx.chaton = creerChaton(ctx));

  // --- bulles de savon : presque rien au centre, un bord épais et irisé, deux reflets francs
  const gB = new T.SphereGeometry(1, 40, 28), aB = new T.InstancedBufferAttribute(new Float32Array(MAX.bulle * 3), 3); aB.setUsage(T.DynamicDrawUsage); gB.setAttribute('aB', aB);
  const bulles = new Reserve(MAX.bulle, gB, voile({ uniforms: { uTemps: temps0, uNuit: nuit },
    vertexShader: /* glsl */`attribute vec3 aB; varying vec3 vN,vO,vR; varying vec3 vB; uniform float uTemps;
      void main(){ vB=aB; float g=aB.x*40.; vec3 p=position;
        p*=1.+aB.y*(.5*sin(p.y*3.+uTemps*9.+g)+.5*sin(p.x*4.-uTemps*11.+g));
        vec4 m=modelViewMatrix*instanceMatrix*vec4(p,1.); vN=normalize(normalMatrix*mat3(instanceMatrix)*normal); vR=-m.xyz; vO=position; gl_Position=projectionMatrix*m; }`,
    fragmentShader: /* glsl */`varying vec3 vN,vO,vR; varying vec3 vB; uniform float uTemps,uNuit; ${BRUIT}
      void main(){ vec3 n=normalize(vN), v=normalize(vR); float f=1.-clamp(dot(n,v),0.,1.), g=vB.x*40.;
        float film=vO.y*.55+f*f*1.15+br(vO*1.5+vec3(g,uTemps*.22,g))*.95+g;
        vec3 ir=.5+.5*cos(6.2832*(film+vec3(0.,.36,.62))); ir=mix(vec3(1.,.86,.86),ir*vec3(.95,.86,.92)+vec3(.16,.10,.12),.88);
        float bord=pow(f,2.2), jonc=smoothstep(.62,.9,f)*(1.-.35*smoothstep(.93,1.,f)), a=.05+.13*smoothstep(.12,.5,f)+.42*bord+.34*jonc;
        float r1=smoothstep(.945,.972,dot(n,normalize(vec3(-.46,.52,.72)))), r2=smoothstep(.988,.994,dot(n,normalize(vec3(-.20,.66,.72)))), r3=.55*smoothstep(.93,.99,dot(n,normalize(vec3(.52,-.56,.64))));
        float cl=clamp(max(max(r1,r2)*.92,r3*.6),0.,1.); vec3 c=mix(ir,vec3(1.,.97,.94),cl); a=max(a,cl);
        float trou=vB.z*1.25; if(trou>.01&&br(vO*3.4+g)*.75+br(vO*9.+g)*.35<trou) discard;
        gl_FragColor=vec4(c*mix(1.,.62,uNuit),a);${FIN} }` }), scene);
  bulles.m.renderOrder = 6;
  // Devant le mur, la bulle inscrit sa profondeur : sans cela l'image finale la prend pour le fond et la floute.
  const net = new T.InstancedMesh(gB, new T.ShaderMaterial({ transparent: true, colorWrite: false, vertexShader: 'void main(){ gl_Position=abs(instanceMatrix[3].x)>1.42||instanceMatrix[3].y>1.3?projectionMatrix*modelViewMatrix*instanceMatrix*vec4(position,1.):vec4(2.,2.,2.,1.); }', fragmentShader: 'void main(){ gl_FragColor=vec4(0.); }' }), MAX.bulle);
  net.instanceMatrix = bulles.m.instanceMatrix; net.frustumCulled = false; net.count = 0; net.renderOrder = 8; scene.add(net);

  // --- billes de mousse et éclats, dans la même pâte que le reste
  const boule = new T.SphereGeometry(1, 26, 18); boule.deleteAttribute('uv');
  const billes = new Reserve(MAX.bille, boule, pate('#fffaf5', { roughness: .6, sheenColor: new T.Color('#ffe3ea') }), scene, true);
  const brille = { roughness: .26, clearcoat: .9, clearcoatRoughness: .18, sheen: .2, grain: .5 };
  const etoiles = new Reserve(MAX.etoile, etoile(), pate('#ffffff', brille), scene, true), ronds = new Reserve(MAX.rond, boule, pate('#ffffff', brille), scene, true);
  const TONS = ['#f8cf7c', '#f6a9b4', '#fbe6cd', '#f2b48c', '#e8659a', '#fbe6cd'].map(c => new T.Color(c)); for (const r of [etoiles, ronds]) for (let i = 0; i < r.max; i++) r.m.setColorAt(i, TONS[0]);

  // --- vapeur : des rubans courbés, troués par l'air, qui montent du comptoir
  const gV = new T.PlaneGeometry(1, 1, 8, 20); gV.translate(0, .5, 0);
  const vapeur = new T.InstancedMesh(gV, voile({ side: T.DoubleSide, uniforms: { uTemps: temps0, uNuit: nuit },
    vertexShader: /* glsl */`varying vec2 vU; varying float vG; uniform float uTemps; void main(){ vU=uv; vG=float(gl_InstanceID)*7.3; vec3 p=position; float h=uv.y;
      p.x*=.45+.75*h; p.x+=h*(.22*sin(h*4.2-uTemps*.55+vG)+.10*sin(h*9.-uTemps*.9+vG*2.)); p.z+=.35*h*sin(uv.x*3.+h*3.-uTemps*.4+vG); gl_Position=projectionMatrix*modelViewMatrix*instanceMatrix*vec4(p,1.); }`,
    fragmentShader: /* glsl */`varying vec2 vU; varying float vG; uniform float uTemps,uNuit; ${BRUIT}
      void main(){ vec3 q=vec3(vU.x*2.2+vG,vU.y*3.2-uTemps*.42,uTemps*.1+vG); q.x+=.7*br(q*1.3+4.); float d=br(q)*.65+br(q*2.7)*.35, b=1.-abs(vU.x-.5)*2.;
        float a=smoothstep(.40,.85,d)*smoothstep(0.,.55,b)*smoothstep(0.,.16,vU.y)*(1.-smoothstep(.35,1.,vU.y)); gl_FragColor=vec4(vec3(1.,.93,.87)*mix(1.,.8,uNuit),a*.24);${FIN} }` }), 4);
  vapeur.frustumCulled = false; vapeur.renderOrder = 4; scene.add(vapeur);

  // --- flammes : une goutte de pâte lumineuse, son halo, et sa bougie si le décor n'en donne pas
  const gF = new T.LatheGeometry(new T.SplineCurve([[.001, -.02], [.035, -.008], [.056, .04], [.05, .09], [.028, .15], [.01, .2], [.001, .222]].map(p => new T.Vector2(...p))).getPoints(26), 26), aF = new T.InstancedBufferAttribute(new Float32Array(MAX.bougie), 1); aF.setUsage(T.DynamicDrawUsage);
  gF.setAttribute('aF', aF); const FLOTTE = /* glsl */`vec2 flotte(float h,float g,float t){ return h*h*vec2(sin(t*2.3+g*5.)*.8+sin(t*6.1+g*9.)*.35,.4*sin(t*2.9+g*3.)); }`;
  const flammes = new T.InstancedMesh(gF, new T.ShaderMaterial({ transparent: true, uniforms: { uTemps: temps0 },   // après le halo, qui ne la délave pas
    vertexShader: /* glsl */`attribute float aF; varying vec3 vN,vO,vR; uniform float uTemps; ${FLOTTE} void main(){ float g=float(gl_InstanceID)+1.; vec3 p=position; vO=p; p.y*=1.+.09*sin(uTemps*7.+g*4.)*sin(uTemps*3.1+g); p.xz+=flotte(max(p.y,0.)*4.5,g,uTemps)*.028; p*=aF;
      vec4 m=modelViewMatrix*instanceMatrix*vec4(p,1.); vN=normalize(normalMatrix*normal); vR=-m.xyz; gl_Position=projectionMatrix*m; }`,
    fragmentShader: /* glsl */`varying vec3 vN,vO,vR; ${BRUIT} void main(){ float d=clamp(dot(normalize(vN),normalize(vR)),0.,1.), h=vO.y/.22; vec3 c=mix(vec3(1.,.34,.05),vec3(1.,.62,.12),smoothstep(.1,.75,d));
      float coeur=smoothstep(.55,.98,d)*(1.-smoothstep(.25,.75,h)); c=mix(c,vec3(1.,.90,.52),coeur); c=mix(c,vec3(.95,.30,.22),.55*(1.-smoothstep(-.08,.12,h))); c*=.95+.12*br(vO*42.); gl_FragColor=vec4(c*1.25,1.);
      #include <tonemapping_fragment>
      #include <colorspace_fragment>
    }` }), MAX.bougie);
  const gH = new T.PlaneGeometry(1, 1); gH.setAttribute('aF', aF);
  const halos = new T.InstancedMesh(gH, new T.ShaderMaterial({ transparent: true, depthWrite: false, depthTest: false, blending: T.AdditiveBlending, uniforms: { uTemps: temps0 },
    vertexShader: /* glsl */`attribute float aF; varying vec2 vU; varying float vF; uniform float uTemps; void main(){ float g=float(gl_InstanceID)+1.; vU=position.xy*2.; vF=aF*(.92+.05*sin(uTemps*7.+g*4.)+.03*sin(uTemps*11.3+g)); vec4 m=modelViewMatrix*instanceMatrix*vec4(0.,.08,0.,1.); m.xy+=position.xy*1.75*(.7+.3*aF); m.z+=.12; gl_Position=projectionMatrix*m; }`,
    fragmentShader: /* glsl */`varying vec2 vU; varying float vF; void main(){ float r=length(vU), a=max(0.,1.-r); a*=a; a=.5*a+.32*a*a*a; gl_FragColor=vec4(vec3(1.,.54,.20)*a*vF,1.); }` }), MAX.bougie); for (const o of [flammes, halos]) { o.frustumCulled = false; o.visible = false; o.count = 0; scene.add(o); } halos.renderOrder = 7; flammes.renderOrder = 7.5;

  const M = new T.Matrix4(), Q = new T.Quaternion(), P = new T.Vector3(), S = new T.Vector3(), O = new T.Vector3(), D = new T.Vector3(), E = new T.Euler();
  for (let i = 0; i < 4; i++) vapeur.setMatrixAt(i, M.compose(P.set([-2.55, -1.75, 1.7, 2.75][i], TABLE + .02, [.95, 1.15, 1.0, .85][i]), Q.identity(), S.set(.62, 1.75 + .25 * (i % 2), 1)));

  const lieux = []; let nBougies = 0;
  function poserBougies() {                                    // `ctx.decor.bougies` : { p: bout de la mèche, taille, flou }. Celles du fond flou brûlent déjà dans sa photo
    pret = true; let d = ctx.decor?.bougies?.filter(b => !b.flou);
    if (!d?.length) { d = [new T.Vector3(-2.72, TABLE + .3, 1.35), new T.Vector3(3.12, TABLE + .36, 1.02)]; const cire = pate('#f6e3cf', { roughness: .45, clearcoat: .4 }), pied = pate('#cf1a6c', { roughness: .4, clearcoat: .6 }), meche = pate('#4a2621');
      for (const p of d) { const h = p.y - TABLE, g = new T.Group(); g.add(mets(tourne([[.001, 0], [.17, 0], [.2, .03], [.2, .08], [.15, .1], [.001, .1]], 36), pied), mets(tourne([[.001, .06], [.125, .06], [.128, h * .6], [.122, h - .06], [.1, h - .035], [.06, h - .05], [.001, h - .055]], 36), cire), mets(tourne([[.001, h - .07], [.012, h - .07], [.011, h + .005], [.001, h + .01]], 10), meche)); g.position.set(p.x, TABLE, p.z); scene.add(g); } }
    nBougies = min(MAX.bougie, d.length);
    for (let i = 0; i < nBougies; i++) { const b = d[i], p = b.p ?? b, k = b.taille ?? 1; lieux.push(p); M.makeScale(k, k, k).setPosition(p); flammes.setMatrixAt(i, M); halos.setMatrixAt(i, M); }
    flammes.count = halos.count = nBougies; flammes.instanceMatrix.needsUpdate = halos.instanceMatrix.needsUpdate = true;
  }

  const placer = (p, d) => { P.set(p.x, p.y, (p.z ?? 0) || surface(p.x, p.y) || .6); P.z += d; return tete.localToWorld(P); };
  function eclater(i, entendu) {                                // la peau se troue, quelques gouttes retombent
    const b = bulles; if (b.b[i] > 0) return; b.b[i] = .001;
    for (let k = 0, n = 3 + (b.r[i] * 22 | 0); k < n; k++) { const a = random() * 2 * PI, h = random() * 1.6 - .6, r = b.r[i]; S.set(b.x[i] + cos(a) * r * .8, b.y[i] + h * r * .7, b.z[i] + sin(a) * r * .5); const j = billes.naitre(S, .009 + random() * .013, 1.1); if (j < 0) break; billes.u[j] = cos(a) * .55 + b.u[i]; billes.v[j] = .35 + h * .35; billes.w[j] = sin(a) * .3; billes.a[j] = 1; }
    if (entendu && silence <= 0 && b.y[i] < 1.95) { silence = .06; note.x = max(-1, min(1, b.x[i] / 3)); note.force = .25 + b.r[i] * 3.2; note.hauteur = 1.5 - b.r[i] * 4; ctx.son?.jouer?.('plop', note); }
  }
  const note = { x: 0, force: 0, hauteur: 1 };

  function vivreBulles(t, dt, e) {
    const b = bulles, A = aB.array; let proche = -1, dp = 9; chaton.g.getWorldPosition(S);
    let vise = !!e && e.vitesse > .2 && Math.abs(e.p.x) < 6; if (vise) { cam.getWorldPosition(O); D.set(e.p.x, e.p.y, e.sur ? surface(e.p.x, e.p.y) : .75); tete.localToWorld(D).sub(O).normalize(); }
    for (let i = 0; i < b.n; i++) for (let j = i + 1; j < b.n; j++) { const x = b.x[j] - b.x[i], y = b.y[j] - b.y[i], z = b.z[j] - b.z[i], d2 = x * x + y * y + z * z, r = (b.r[i] + b.r[j]) * 1.03; if (d2 > r * r || d2 < 1e-8) continue; const d = sqrt(d2), k = (r - d) / d * 16 * dt, mi = b.r[j] / (b.r[i] + b.r[j]), mj = 1 - mi; b.u[i] -= x * k * mi; b.v[i] -= y * k * mi; b.w[i] -= z * k * mi; b.u[j] += x * k * mj; b.v[j] += y * k * mj; b.w[j] += z * k * mj; b.a[i] = min(.1, b.a[i] + dt * .5); b.a[j] = min(.1, b.a[j] + dt * .5); }
    for (let i = b.n - 1; i >= 0; i--) {
      const age = b.age[i] += dt, g = b.g[i] * 40, r = b.r[i];
      if (b.b[i] > 0) { b.b[i] += dt / .15; if (b.b[i] >= 1) { b.oter(i); continue; } }
      else {
        const x = b.x[i], y = b.y[i], z = b.z[i], fr = min(1, dt * 1.5), cote = x < 0 ? -1 : 1, visage = lisse(1.5, .7, Math.abs(x)) * lisse(1.5, .9, Math.abs(y));
        b.u[i] += (.13 * sin(t * .7 + g) + .07 * sin(t * 1.9 + g * 2) + cote * .26 * visage - b.u[i]) * fr; b.v[i] += (.30 + r * .7 + .06 * sin(t * 1.3 + g) - b.v[i]) * fr; b.w[i] += (.06 * sin(t * .9 + g * 3) - b.w[i]) * fr;
        const s = surface(x, y); if (s > 0 && z < s + r + .05) b.w[i] += (s + r + .05 - z) * 14 * dt;
        b.x[i] += b.u[i] * dt; b.y[i] += b.v[i] * dt; b.z[i] = min(2.2, b.z[i] + b.w[i] * dt); b.a[i] = max(.012, b.a[i] - dt * .06);
        if (age > b.vie[i] || y > 2.5) eclater(i, true);
        else if (vise && age > (e.contact ? .9 : .3)) { const X = b.x[i] - O.x, Y = b.y[i] - O.y, Z = b.z[i] - O.z, k = X * D.x + Y * D.y + Z * D.z; if (X * X + Y * Y + Z * Z - k * k < r * r * 1.1) eclater(i, true); }
        const q = Math.hypot(x - S.x, y - S.y - .5); if (q < dp) { dp = q; proche = i; }
      }
    }
    for (let i = 0; i < b.n; i++) { const p = b.b[i], k = b.r[i] * rebond(b.age[i] / .45) * (1 + p * .16), s = min(.09, b.v[i] * .05); M.makeScale(k * (1 - s), k * (1 + s), k * (1 - s)).setPosition(b.x[i], b.y[i], b.z[i]); b.m.setMatrixAt(i, M); A[i * 3] = b.g[i]; A[i * 3 + 1] = b.a[i]; A[i * 3 + 2] = p; }
    if (b.n) aB.needsUpdate = true; b.montrer(); net.count = b.n; net.visible = b.n > 0; if (proche >= 0 && proche < b.n) chaton.regarder(b.x[proche], b.y[proche], b.z[proche]);
  }

  function vivreBilles(t, dt) {                                  // a : 1 goutte qui tombe, 0 bille qui flotte ; b : temps passé posée
    const b = billes;
    for (let i = b.n - 1; i >= 0; i--) {
      const age = b.age[i] += dt, g = b.g[i] * 40, goutte = b.a[i] > .5, r = b.r[i];
      if (b.b[i] > 0) { b.b[i] += dt; if (b.b[i] > (goutte ? .5 : 2.4)) { b.oter(i); continue; } }
      else {
        if (goutte) b.v[i] -= 4.2 * dt; else { const f = min(1, dt * 1.6), mont = age < b.vie[i] * .45 ? .2 : -.24; b.u[i] += (.09 * sin(t * .8 + g) + (b.x[i] < 0 ? -.05 : .05) - b.u[i]) * f; b.v[i] += (mont + .05 * sin(t * 1.7 + g) - b.v[i]) * f; b.w[i] += (.09 - b.w[i]) * f; const s = surface(b.x[i], b.y[i]); if (s > 0 && b.z[i] < s + r) b.w[i] += (s + r - b.z[i]) * 16 * dt; }
        b.x[i] += b.u[i] * dt; b.y[i] += b.v[i] * dt; b.z[i] += b.w[i] * dt;
        if (b.y[i] < TABLE + r * .7 && b.z[i] > .72 && b.z[i] < 2.16) { b.y[i] = TABLE + r * .7; b.b[i] = .001; } else if (b.y[i] < -2.6 || age > b.vie[i] * 2.4) { b.oter(i); continue; }
      }
    }
    for (let i = 0; i < b.n; i++) { const p = b.b[i], fin = b.a[i] > .5 ? .5 : 2.4, fond = p > 0 ? lisse(0, .22, p) * .3 + lisse(fin * .4, fin, p) * .6 : 0, k = b.r[i] * rebond(b.age[i] / .3) * (1 - lisse(fin * .55, fin, p)) * (1 - lisse(b.vie[i] * 2, b.vie[i] * 2.4, b.age[i])), g = b.g[i] * 40; Q.setFromEuler(E.set(p > 0 ? 0 : g, g * 2, p > 0 ? 0 : g * 3)); S.set(k * (1 + fond * .5), k * (1 - fond), k * (1 + fond * .5)); P.set(b.x[i], b.y[i] - b.r[i] * .7 * fond, b.z[i]); b.m.setMatrixAt(i, M.compose(P, Q, S)); }
    b.montrer();
  }

  function vivreEclats(b, t, dt, plat) {
    for (let i = b.n - 1; i >= 0; i--) { if ((b.age[i] += dt) > b.vie[i]) { b.oter(i); continue; } const f = exp(-dt * 2.1); b.u[i] *= f; b.v[i] = b.v[i] * f + .09 * dt; b.w[i] *= f; b.x[i] += b.u[i] * dt; b.y[i] += b.v[i] * dt; b.z[i] += b.w[i] * dt; }
    for (let i = 0; i < b.n; i++) { const q = b.age[i] / b.vie[i], g = b.g[i] * 40, k = max(1e-4, b.r[i] * rebond(b.age[i] / .38) * (1 - lisse(.62, 1, q)) * (1 + .06 * sin(t * 5 + g))); Q.setFromEuler(E.set(.35 * sin(t * 1.3 + g), .55 * sin(t * 1.1 + g * 2), g + t * .5 * (b.g[i] > .5 ? 1 : -1))); S.set(k, k, k * plat); P.set(b.x[i], b.y[i], b.z[i]); b.m.setMatrixAt(i, M.compose(P, Q, S)); }
    b.montrer();
  }

  const api = {
    chaton, lieux, allumees: 0,                                 // `lieux` et `allumees` (0 à 1) : pour qui veut éclairer depuis les flammes
    bulles(p, n = 1) {
      reste += n; for (; reste >= 1 || random() < reste; reste--) {
        const a = random() * 2 * PI, d = .16 * sqrt(random());
        if (random() < .42) { placer(p, .12); P.x += cos(a) * d; P.y += sin(a) * d; const i = bulles.naitre(P, .045 + .125 * random() ** 1.8, 3.2 + random() * 4.5); if (i >= 0) { bulles.u[i] = cos(a) * .3; bulles.v[i] = .15 + random() * .3; bulles.w[i] = .25; bulles.a[i] = .09; } }
        else { placer(p, .1); P.x += cos(a) * d * 1.3; P.y += sin(a) * d * 1.3; const i = billes.naitre(P, .018 + .04 * random() ** 1.6, 1.8 + random() * 2.2); if (i >= 0) { billes.u[i] = cos(a) * .5; billes.v[i] = .1 + sin(a) * .45; billes.w[i] = .35; } }
        if (reste < 1) { reste = 0; break; }
      } if (reste < 0) reste = 0;
    },
    eclats(p, n = 1) {
      resteE += n; for (; resteE >= 1; resteE--) { const r = random() < .55 ? etoiles : ronds, a = random() * 2 * PI, d = .12 + .16 * random(); placer(p, .08); P.x += cos(a) * d; P.y += sin(a) * d; const i = r.naitre(P, r === etoiles ? .055 + .05 * random() : .02 + .026 * random(), 1.3 + random() * .9); if (i < 0) continue; r.u[i] = cos(a) * .42; r.v[i] = sin(a) * .42 + .14; r.w[i] = .3; r.m.setColorAt(i, TONS[random() * TONS.length | 0]); r.m.instanceColor.needsUpdate = true; }
    },
    nuit(b) { butNuit = b ? 1 : 0; },
    toucher: rayon => chaton.toucher(rayon),
    temps(t, dt, e) {
      if (!pret) poserBougies(); temps0.value = t; silence -= dt; nuit.value += (butNuit - nuit.value) * min(1, dt * 2.2);
      // les bougies s'allument l'une après l'autre
      const cible = butNuit; api.allumees += (cible > api.allumees ? 1 : -1) * min(Math.abs(cible - api.allumees), dt / 1.4); const vu = api.allumees > .001; flammes.visible = halos.visible = vu;
      if (vu) { for (let i = 0; i < nBougies; i++) aF.array[i] = max(0, rebond(min(1, max(0, api.allumees * (1 + .35 * (nBougies - 1)) - i * .35)))); aF.needsUpdate = true; }
      vivreBulles(t, dt, e); vivreBilles(t, dt); vivreEclats(etoiles, t, dt, 1); vivreEclats(ronds, t, dt, .8);
    },
  };
  return api;
}
