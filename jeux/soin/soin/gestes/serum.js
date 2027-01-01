// Le sérum : un compte-gouttes, des gouttes qui pendent, tombent, tremblent, se rejoignent et s'écrasent.
// Une bille se dessine en une fois, sans relire l'image : la peau se voit au travers, le reste est calculé dans sa matière.
import * as T from 'three';
import { FUCHSIA, CREME, ROSE, tourne, galet, boudin, mets } from '../formes.js';
import { pate, appui, APPUI, BRUIT, COTE } from '../matiere.js';

const MAX = 24, GROS = .26, HAUTEUR = .42, CHUTE = .17, FIL = .3, ECHELLE = .8;
const { min, max, exp, sqrt, cbrt, hypot, random, abs } = Math, borne = (x, a, b) => min(b, max(a, x)), doux = x => (x = borne(x, 0, 1), x * x * (3 - 2 * x));

export const passes = {
  flaque: /* glsl */`float bo=(br(vec3(p*6.,uGraine))-.5)*.7+(n-.5)*.35; float s=1.-smoothstep(uR*.62,uR*.95,d+bo*uR*.55); t.b=max(t.b,s*uForce);`,
};

// --- La matière ambrée : peau vue au travers, liseré doré, lumière ramassée du côté opposé à la lampe, reflet net.
const lampe = { uLampe: { value: new T.Vector3(-.4, .6, .7) }, uLampeVue: { value: new T.Vector3(-.4, .6, .7) } };
const VERS = /* glsl */`varying vec3 vSol; varying vec3 vInfo;`;      // vInfo : opacité, coupe entre deux billes, graine
const AMBRE = /* glsl */`{
  if(vInfo.y<0.) discard;
  vec3 V=normalize(vViewPosition), nn=normalize(vNormal); float bord=1.-clamp(dot(nn,V),0.,1.);
  vec3 lp=uLampeVue-V*dot(uLampeVue,V); float s=dot(nn,-normalize(lp+1e-5));
  float veine=br(vec3(nn.xy*2.6+vInfo.z,vInfo.z*3.)), foyer=smoothstep(.12,.78,s+(veine-.5)*.3)*(1.-smoothstep(.88,1.,s));
  vec3 c=mix(vec3(.80,.235,.105),vec3(.80,.33,.05),smoothstep(.2,.8,bord));
  c*=mix(1.,.72,smoothstep(.15,.95,-s)); c*=.84+.34*veine;
  c=mix(c,vec3(1.25,.80,.26),foyer*.86); float vif=smoothstep(.55,.72,s)*(1.-smoothstep(.76,.9,s))*smoothstep(.35,.7,veine+.1); c+=vec3(1.1,.95,.6)*vif*.8;
  c=mix(c,vec3(.42,.10,.02),smoothstep(.62,1.,bord)*(.62-.42*smoothstep(0.,.8,s)));
  diffuseColor=vec4(c,clamp(mix(.38,.93,smoothstep(.08,.7,bord))+foyer*.3,0.,1.)); }`;
function ambre(vertex, cle) {
  const m = new T.MeshPhysicalMaterial({ color: '#fff', roughness: 1, specularIntensity: 0, clearcoat: 1, clearcoatRoughness: .07, transparent: true });
  m.onBeforeCompile = h => {
    Object.assign(h.uniforms, appui, lampe);
    h.vertexShader = h.vertexShader.replace('#include <common>', `#include <common>\n${VERS}${APPUI}${vertex}`)
      .replace('#include <beginnormal_vertex>', 'vec3 gP,gN; forme(gP,gN); vec3 objectNormal=gN; vSol=normalMatrix*vSol;')
      .replace('#include <begin_vertex>', 'vec3 transformed=gP;');
    h.fragmentShader = h.fragmentShader.replace('#include <common>', `#include <common>\n${VERS}uniform vec3 uLampeVue;${BRUIT}`)
      .replace('#include <color_fragment>', AMBRE)
      .replace('#include <normal_fragment_maps>', 'normal=normalize(mix(normalize(vSol),normal,.35));')
      .replace('#include <lights_physical_fragment>', '#include <lights_physical_fragment>\nmaterial.clearcoatF90=.5;')
      .replace('#include <opaque_fragment>', `diffuseColor.a=vInfo.x*max(diffuseColor.a,clamp(dot(clearcoatSpecularDirect+clearcoatSpecularIndirect,vec3(.5)),0.,1.));\n#include <opaque_fragment>`);
  };
  m.customProgramCacheKey = () => 'ambre' + cle; return m;
}
// Une bille : galet mou posé sur la peau, penché, ovale, ridé, relié à sa voisine par un col.
const REPERE = /* glsl */`void axes(vec3 n, out vec3 t, out vec3 b){ t=normalize(cross(vec3(0,1,0),n)+vec3(1e-4,0,0)); b=cross(n,t); }`;
const BILLE = /* glsl */`
attribute vec4 iA,iB,iC,iD,iV,iW;
${REPERE}
float ell(vec3 q, vec3 r){ float a=length(q/r), b=length(q/(r*r)); return a*(a-1.)/max(b,1e-4); }
float champ(vec3 o){
  vec3 q=o; float r=iC.x, h=iC.y, seul=1.-iW.z;
  q.xy-=iC.zw*(q.z/h+.35)*seul; float y=clamp(q.y/r,-1.3,1.3)*seul; q.x*=1.+.07*y; q.z*=1.+.16*y;
  q.xy=mat2(1.-iD.x,-iD.y,-iD.y,1.+iD.x)*q.xy;
  float d=ell(q,vec3(r,r,h))-iD.z*r*sin(length(q.xy)/r*9.-iD.w)*seul;
  if(iW.y>0.){ float e=ell(o-iV.xyz,vec3(iV.w,iV.w,iW.x)), k=iW.y, m=max(k-abs(d-e),0.)/k; d=min(d,e)-m*m*k*.25; }
  return d;
}
void forme(out vec3 P, out vec3 N){
  vec3 t,b,n=iB.xyz; axes(n,t,b); vec3 u=normalize(position), r=vec3(iC.x,iC.x,iC.y);
  float l=1./length(u/r); for(int i=0;i<7;i++) l=max(l-champ(u*l)*.92,.002);
  vec3 q=u*l; float e=iC.x*.02; vec3 g=vec3(champ(q+vec3(e,0,0))-champ(q-vec3(e,0,0)),champ(q+vec3(0,e,0))-champ(q-vec3(0,e,0)),champ(q+vec3(0,0,e))-champ(q-vec3(0,0,e)));
  g=normalize(g+vec3(0,0,1e-6)); N=t*g.x+b*g.y+n*g.z; P=presser(iA.xyz+n*iC.y*.35+t*q.x+b*q.y+n*q.z); vSol=n;
  float D=length(iV.xyz); vInfo=vec3(iA.w,iW.y>0.?D*iC.x/(iC.x+iV.w)-dot(q,iV.xyz/max(D,1e-4))+.0015:1.,iB.w);
}`;
// La goutte en l'air : un fil qui s'affine depuis le bec, puis une boule.
const PEND = /* glsl */`
attribute vec4 iA,iC;
float prof(float h, float L){
  float R=iC.w, s=sqrt(max(0.,R*R-(h-L)*(h-L))); if(h>=L) return s;
  float x=h/max(L,1e-4), w=iA.w*(1.-.45*sin(3.1416*min(1.,x*1.1)))*smoothstep(-.02,.06,x), k=min(R*.8,L*.6)+1e-4, m=max(k-abs(s-w),0.)/k; return max(s,w)+m*m*k*.25*x;
}
void forme(out vec3 P, out vec3 N){
  vec3 d=iC.xyz-iA.xyz; float L=length(d); d/=max(L,1e-4); vec3 a=normalize(cross(d,vec3(0,0,1))+vec3(1e-4,0,0)), b=cross(d,a);
  float v=uv.y, H=L+iC.w, h=H*(1.-(1.-v)*(1.-v)), e=iC.w*.03, r=prof(h,L); vec3 o=a*cos(uv.x*6.28318)+b*sin(uv.x*6.28318);
  float p=(prof(min(h+e,H),L)-prof(max(h-e,0.),L))/(2.*e); N=v>.999?d:normalize(o-d*p); P=iA.xyz+d*h+o*r; vSol=vec3(0,0,1); vInfo=vec3(1.,1.,iC.w*40.);
}`;
// Sous chaque bille : une ombre rousse, décalée, avec la lumière concentrée en son milieu. Multiplie la peau par deux fois sa valeur.
const OMBRE = {
  vertexShader: /* glsl */`attribute vec4 iA,iB,iC; uniform sampler2D uSol; uniform vec3 uLampe; varying vec2 vG,vO; varying float vF;
    ${APPUI}${REPERE}
    void main(){ vec3 t,b,n=iB.xyz; axes(n,t,b); vec2 g=position.xy*2.1; vec3 P=iA.xyz+(t*g.x+b*g.y)*iC.x; float z=texture2D(uSol,P.xy/${COTE.toFixed(1)}+.5).r;
      vG=g; vO=-vec2(dot(uLampe,t),dot(uLampe,b))*iC.y*1.2/iC.x/max(dot(uLampe,n),.4); vF=iA.w*smoothstep(.12,.3,z)*(1.-smoothstep(.12,.3,abs(z-P.z)));
      P.z=z; gl_Position=projectionMatrix*modelViewMatrix*vec4(presser(P)+n*.004,1.); }`,
  fragmentShader: /* glsl */`varying vec2 vG,vO; varying float vF;
    void main(){ float o=1.-smoothstep(.62,1.42,length(vG-vO*.6)), c=1.-smoothstep(.86,1.22,length(vG)); vec2 q=vG-vO*.95; float f=exp(-dot(q,q)*4.2);
      vec3 k=mix(vec3(1.),vec3(.82,.60,.52),o*.85)*mix(vec3(1.),vec3(.86,.66,.60),c*.6)+vec3(.22,.30,.17)*f;
      gl_FragColor=vec4(mix(vec3(1.),k,vF)*.5,1.); }`,
};

// --- Le compte-gouttes et son flacon.
const verre = (couleur, fond, bords) => {
  const m = new T.MeshPhysicalMaterial({ color: couleur, roughness: .12, clearcoat: 1, clearcoatRoughness: .05, transparent: true, depthWrite: false });
  m.onBeforeCompile = h => { h.fragmentShader = h.fragmentShader.replace('#include <lights_physical_fragment>', '#include <lights_physical_fragment>\nmaterial.clearcoatF90=.4;').replace('#include <opaque_fragment>', `{ float b=1.-abs(dot(normalize(vNormal),normalize(vViewPosition))); diffuseColor.a=clamp(mix(${fond.toFixed(2)},${bords.toFixed(2)},smoothstep(.25,.95,b))+dot(clearcoatSpecularDirect+clearcoatSpecularIndirect,vec3(.4)),0.,1.); }\n#include <opaque_fragment>`); };
  m.customProgramCacheKey = () => 'verre' + fond + bords; return m;
};
function instrument() {
  const g = new T.Group(), corps = new T.Group(), rose = pate(ROSE, { roughness: .34, clearcoat: .7, clearcoatRoughness: .25 });
  const jus = verre('#ee7a2a', .5, .96);
  const tube = mets(tourne([[.024, 0], [.036, .012], [.04, .04], [.032, .085], [.04, .13], [.07, .19], [.08, .26], [.08, .58]]), verre('#ffe4da', .16, .8), false); tube.renderOrder = 6;
  const plein = mets(tourne([[.001, .02], [.014, .03], [.016, .1], [.03, .15], [.054, .21], [.058, .27], [.058, .42], [.05, .432], [.001, .428]]), jus, false); plein.renderOrder = 4;
  const bague = mets(tourne([[.001, .53], [.1, .53], [.14, .55], [.152, .6], [.152, .7], [.138, .755], [.09, .775], [.001, .775]]), rose);
  const poire = mets(tourne([[.001, .75], [.075, .755], [.09, .8], [.103, .88], [.106, .97], [.092, 1.06], [.05, 1.115], [.001, 1.125]]), pate(FUCHSIA, { roughness: .4, clearcoat: .55, clearcoatRoughness: .3 }));
  corps.add(plein, tube, bague, poire); g.add(corps); return { g, corps, plein, poire };
}
function flacon() {
  const g = new T.Group(), v = mets(tourne([[.001, 0], [.19, 0], [.25, .03], [.262, .12], [.258, .33], [.215, .43], [.128, .478], [.112, .53], [.13, .56], [.135, .595], [.112, .612], [.094, .6], [.09, .54]], 56), verre('#f7a27a', .3, .92)); v.renderOrder = 7; v.castShadow = true;
  const jus = mets(tourne([[.001, .035], [.17, .035], [.222, .06], [.234, .13], [.232, .27], [.222, .282], [.001, .28]], 48), new T.MeshPhysicalMaterial({ color: '#ee8436', roughness: .3, clearcoat: .6, emissive: '#b23f14', emissiveIntensity: .25 }), false);
  const e = []; for (let i = 0; i <= 10; i++) { const a = (i / 10 - .5) * 1.5; e.push(new T.Vector3(.262 * Math.sin(a), .2, .262 * Math.cos(a))); }
  const et = mets(boudin(e, .085, { n: 40, m: 20, plat: .22, dehors: p => new T.Vector3(p.x, 0, p.z).normalize() }), pate(CREME), false), rond = mets(galet(.045, .045, .018, 2.2, 24), pate(FUCHSIA), false); rond.position.set(0, .2, .284);
  g.add(jus, v, et, rond); g.scale.setScalar(ECHELLE); return g;
}

const attributs = (g, noms, n) => { const a = {}; for (const k of noms) { a[k] = new T.InstancedBufferAttribute(new Float32Array(n * 4), 4); a[k].setUsage(T.DynamicDrawUsage); g.setAttribute(k, a[k]); } return a; };
const instances = b => { const g = new T.InstancedBufferGeometry(); g.index = b.index; for (const k in b.attributes) g.setAttribute(k, b.attributes[k]); g.instanceCount = 0; return g; };

export function creer(ctx) {
  const { tete, scene, couches, surface } = ctx, o = instrument(), { g } = o;
  const repos = [.4, .075, 0]; g.scale.setScalar(ECHELLE);
  const fl = flacon(); fl.position.set(repos[0], -1.8, 1.62); scene.add(fl);

  // relief de la peau, lu par l'ombre des billes
  const N0 = 160, sol = new Uint16Array(N0 * N0); for (let j = 0; j < N0; j++) for (let i = 0; i < N0; i++) sol[j * N0 + i] = T.DataUtils.toHalfFloat(surface(((i + .5) / N0 - .5) * COTE, ((j + .5) / N0 - .5) * COTE));
  const carte = new T.DataTexture(sol, N0, N0, T.RedFormat, T.HalfFloatType); carte.minFilter = carte.magFilter = T.LinearFilter; carte.needsUpdate = true;

  const gb = instances(new T.SphereGeometry(1, 56, 30, 0, Math.PI * 2, 0, Math.PI * .8).rotateX(Math.PI / 2)), A = attributs(gb, ['iA', 'iB', 'iC', 'iD', 'iV', 'iW'], MAX);
  const go = instances(new T.PlaneGeometry(2, 2, 12, 12)); for (const k of ['iA', 'iB', 'iC']) go.setAttribute(k, A[k]);
  const gp = instances(new T.PlaneGeometry(1, 1, 28, 44)), P = attributs(gp, ['iA', 'iC'], 3);
  const mb = new T.Mesh(gb, ambre(BILLE, 'bille')), mp = new T.Mesh(gp, ambre(PEND, 'pend')), mo = new T.Mesh(go, new T.ShaderMaterial({ ...OMBRE, uniforms: { ...appui, ...lampe, uSol: { value: carte } }, transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -8, blending: T.CustomBlending, blendSrc: T.DstColorFactor, blendDst: T.SrcColorFactor, blendSrcAlpha: T.ZeroFactor, blendDstAlpha: T.OneFactor, toneMapped: false }));
  mp.material.side = T.DoubleSide; mb.receiveShadow = true; mo.renderOrder = 2; mb.renderOrder = 3; mp.renderOrder = 5; for (const m of [mo, mb, mp]) { m.frustumCulled = false; m.raycast = () => {}; tete.add(m); }

  // --- les billes : réserve fixe, `billes` ne contient que les vivantes
  const billes = [], reserve = Array.from({ length: MAX }, () => ({ x: 0, y: 0, r: 0, S: new T.Vector3(), N: new T.Vector3() }));
  let t = 0, dernierPlop = -1, soleil = null; const de = { x: 0, y: 0 };
  const naitre = (x, y, r) => {
    if (!reserve.length) { let v = billes[0]; for (const b of billes) if (b.ne < v.ne) v = b; retirer(v); }
    const b = reserve.pop(); Object.assign(b, { x, y, r, e: 1, ev: 0, px: 0, py: 0, pu: 0, pv: 0, qa: 0, qb: 0, qu: 0, qv: 0, vx: 0, vy: 0, lien: 0, ami: null, ride: 0, phase: 0, plat: 0, op: 1, graine: random() * 9, ne: t, tx: x, ty: y }); billes.push(b); return b;
  };
  const seule = b => { if (b.ami) { b.ami.ami = null; b.ami.lien = 0; } b.ami = null; b.lien = 0; };
  const retirer = b => { const i = billes.indexOf(b); if (i < 0) return; seule(b); billes[i] = billes[billes.length - 1]; billes.pop(); reserve.push(b); };
  const flaque = (b, r, f) => couches.passer('flaque', b, b, r, f);
  const ecran = x => borne(x * .5, -1, 1);

  function poser(x, y, R) {                                        // une goutte touche la peau, ou une bille déjà là
    const r = 1.36 * R; let b = null; for (const c of billes) { if (c.plat) continue; const d = hypot(c.x - x, c.y - y); if (d < c.r * .75) b = c; else if (d < .6) { c.ev -= 1.6 * (1 - d / .6); c.pv -= .25 * (1 - d / .6); } }
    ctx.son.jouer('goutte', { x: ecran(x), force: borne(R / .11, .5, 1.2), hauteur: borne(.11 / R, .8, 1.3) * (b ? .88 : 1) * (.95 + random() * .1) });
    if (b) { const v = b.r ** 3 + r ** 3, k = r ** 3 / v; b.pu += (x - b.x) * 3; b.pv += (y - b.y) * 3 - .5; b.x += (x - b.x) * k; b.y += (y - b.y) * k; b.e *= .9; b.r = min(GROS, cbrt(v)); b.ev += 5.5; b.ride = .03; b.phase = 0; b.qv += random() - .5; }
    else { b = naitre(x, y, r); b.e = 1.35; b.ev = -8; b.vy = -.3; b.pv = -1; b.ride = .022; b.qu = -1.2; flaque(b, r * 1.15, .4); }
  }
  function ecraser(p, rayon = .15) {                               // rend le nombre de billes écrasées par cet appel
    let n = 0; for (let i = billes.length - 1; i >= 0; i--) {
      const b = billes[i], dx = b.x - p.x, dy = b.y - p.y, d = hypot(dx, dy);
      if (b.plat) continue; if (d > rayon + b.r * .45) { if (d < rayon + b.r * 1.6) { b.pu += dx * .5; b.pv += dy * .5; } continue; }
      seule(b); b.plat = 1e-3; b.vx = dx * 1.2; b.vy = dy * 1.2; flaque(b, b.r * 2.1, 1); n++;
      if (t - dernierPlop > .09) { dernierPlop = t; ctx.son.jouer('plop', { x: ecran(b.x), force: borne(b.r / .15, .5, 1.3), hauteur: borne(.15 / b.r, .75, 1.3) }); }
    } return n;
  }
  function apparier() {
    for (const b of billes) if (b.ami && hypot(b.x - b.ami.x, b.y - b.ami.y) > 1.3 * (b.r + b.ami.r)) seule(b);
    for (;;) { let m = 1.1, u, v; for (let i = 0; i < billes.length; i++) { const a = billes[i]; if (a.ami || a.plat) continue; for (let j = i + 1; j < billes.length; j++) { const b = billes[j]; if (b.ami || b.plat) continue; const d = hypot(a.x - b.x, a.y - b.y) / (a.r + b.r); if (d < m) { m = d; u = a; v = b; } } } if (!u) return; u.ami = v; v.ami = u; u.lien = v.lien = 0; }
  }
  function fondre(a, b) {                                          // deux billes n'en font plus qu'une, encore allongée
    const va = a.r ** 3, vb = b.r ** 3, k = vb / (va + vb), dx = b.x - a.x, dy = b.y - a.y, d = max(1e-4, hypot(dx, dy)), al = .17; seule(a);
    a.x += dx * k; a.y += dy * k; a.vx += (b.vx - a.vx) * k; a.vy += (b.vy - a.vy) * k; a.r = min(GROS, cbrt(va + vb)); a.qa = al * (dx * dx - dy * dy) / d / d; a.qb = al * 2 * dx * dy / d / d; a.qu = a.qv = 0; a.e = .98; a.ev = 1.5; a.px = a.py = 0; a.ne = t; retirer(b);
  }
  function bouger(dt) {
    apparier();
    for (let i = billes.length - 1; i >= 0; i--) {
      const b = billes[i]; if (!b) continue;
      if (b.plat) { b.plat += dt / .34; b.op = 1 - doux((b.plat - .35) / .65); b.e += (.14 - b.e) * min(1, dt * 20); b.x += b.vx * dt; b.y += b.vy * dt; if (b.plat >= 1) retirer(b); continue; }
      const a = b.ami; if (a) {
        b.lien = min(1, b.lien + dt * 1.15); const dx = a.x - b.x, dy = a.y - b.y, d = max(1e-4, hypot(dx, dy)); if (d < .6 * max(a.r, b.r)) { const g = a.r >= b.r ? a : b; fondre(g, g === a ? b : a); continue; }
        const part = a.r ** 3 / (a.r ** 3 + b.r ** 3), v = (.012 + .2 * b.lien * b.lien) * part; b.x += dx / d * v * dt; b.y += dy / d * v * dt;
      }
      b.ev += ((1 - b.e) * 520 - b.ev * 5) * dt; b.e = borne(b.e + b.ev * dt, .5, 1.8);
      const lim = b.r * .45; b.pu += (-b.px * 390 - b.pu * 4.6) * dt; b.pv += ((-b.r * .1 - b.py) * 390 - b.pv * 4.6) * dt; b.px = borne(b.px + b.pu * dt, -lim, lim); b.py = borne(b.py + b.pv * dt, -lim, lim);
      b.qu += (-b.qa * 610 - b.qu * 5) * dt; b.qv += (-b.qb * 610 - b.qv * 5) * dt; b.qa = borne(b.qa + b.qu * dt, -.3, .3); b.qb = borne(b.qb + b.qv * dt, -.3, .3);
      b.ride *= exp(-dt * 3.4); b.phase += dt * 26;
      const fr = exp(-dt * 9), bas = surface(b.x, b.y - b.r * .8) > .3 ? 1 : 0; b.vx *= fr; b.vy *= fr;
      const pente = (.0035 + .9 * max(0, b.r - .15) ** 1.5) * (.55 + .45 * Math.sin(t * .8 + b.graine * 3)) * bas; b.x += b.vx * dt; b.y += (b.vy * bas - pente) * dt;
      if (hypot(b.x - b.tx, b.y - b.ty) > .035) { de.x = b.tx; de.y = b.ty; couches.passer('flaque', de, b, b.r * .72, .5); b.tx = b.x; b.ty = b.y; }
    }
  }
  const socle = b => { const e = .05, x = b.x, y = b.y; b.S.set(x, y, surface(x, y)); b.N.set(surface(x - e, y) - surface(x + e, y), surface(x, y - e) - surface(x, y + e), 2 * e).normalize(); b.N.z = max(b.N.z, .3); b.N.normalize(); };
  const rayonVu = b => b.r / sqrt(max(b.e, .36)), hautVu = b => max(.004, b.r * (.8 - .9 * b.r) * b.e);
  const Tg = new T.Vector3(), Bg = new T.Vector3(), V = new T.Vector3(), HAUTY = new T.Vector3(0, 1, 0);
  function ecrire() {
    const n = billes.length; gb.instanceCount = go.instanceCount = n; mb.visible = mo.visible = n > 0; if (!n) return;
    for (const b of billes) socle(b);
    for (let i = 0; i < n; i++) {
      const b = billes[i], a = b.ami, r = rayonVu(b), h = hautVu(b);
      A.iA.setXYZW(i, b.S.x, b.S.y, b.S.z, b.op); A.iB.setXYZW(i, b.N.x, b.N.y, b.N.z, b.graine); A.iC.setXYZW(i, r, h, b.px, b.py); A.iD.setXYZW(i, b.qa, b.qb, b.ride, b.phase);
      if (a) { const ra = rayonVu(a), ha = hautVu(a); Tg.crossVectors(HAUTY, b.N).normalize(); Bg.crossVectors(b.N, Tg); V.copy(a.S).addScaledVector(a.N, ha * .35).sub(b.S).addScaledVector(b.N, -h * .35); A.iV.setXYZW(i, V.dot(Tg), V.dot(Bg), V.dot(b.N), ra); A.iW.setXYZW(i, ha, .75 * min(r, ra) * doux(b.lien * 1.6) + 1e-4, doux(b.lien * 3), 0); } else A.iW.setXYZW(i, 0, 0, 0, 0);
    }
    for (const k in A) A[k].needsUpdate = true;
  }

  // --- la goutte au bec, puis les gouttes en l'air
  const bec = new T.Vector3(), becAvant = new T.Vector3(), lag = new T.Vector2(), lagV = new T.Vector2(), C = new T.Vector3(), Q = new T.Quaternion(), leve = new T.Vector3(), Nw = new T.Vector3();
  const chutes = [0, 1].map(() => ({ vif: false, k: 0, R: 0, q: 0, de: new T.Vector3(), a: new T.Vector3(), c: new T.Vector3() }));
  let R = .026, L = .02, Lv = 0, but = .11, etire = false, voulue = false, tenue = 0, presse = 0, contact = 0;
  function goutte(dt, tenu, active, presseOn, e) {
    if (!tenu) voulue = etire = false;
    const pousse = active && (presseOn || voulue) && e.sur;
    if (etire) { Lv += (1.2 + Lv * 9) * dt; L += Lv * dt; if (L > FIL) lacherGoutte(e); }
    else if (pousse) { R += (but * 1.06 - R) * min(1, dt * 5.2); L = R * .82; if (R >= but) { etire = true; Lv = .05; } }
    else { R += ((active ? .03 : .02) - R) * min(1, dt * 7); L = R * .7; }
  }
  function lacherGoutte(e) {
    const c = chutes.find(c => !c.vif); etire = false; if (!c) return; c.vif = true; c.k = 0; c.R = R; c.q = L * .8; c.c.copy(C); c.de.copy(C); c.a.set(e.p.x, e.p.y, surface(e.p.x, e.p.y) + R * .5);
    R = .02; L = .02; Lv = 0; but = .098 + random() * .026; voulue = false; lagV.y += .6;
  }
  function tomber(dt) {
    let n = 1; for (const c of chutes) {
      if (!c.vif) continue; c.k += dt / CHUTE; if (c.k >= 1) { c.vif = false; poser(c.a.x, c.a.y, c.R); continue; }
      const s = c.k * (.35 + .65 * c.k), z = c.k ** 1.6; c.c.set(c.de.x + (c.a.x - c.de.x) * s, c.de.y + (c.a.y - c.de.y) * s, c.de.z + (c.a.z - c.de.z) * z); c.q += (c.R * 1.25 - c.q) * min(1, dt * 16);
      P.iA.setXYZW(n, c.c.x, c.c.y + c.q, c.c.z, .003); P.iC.setXYZW(n, c.c.x, c.c.y, c.c.z, c.R * .97); n++;
    } return n;
  }

  return {
    id: 'serum', g, flacon: fl, billes, ecraser, rayon: .13, incline: [.42, 0, -.86], repos, haut: 1.1, appui: 0, recul: 0, son: null,
    appuyer() { voulue = true; },
    vider() { while (billes.length) { const b = billes.pop(); b.ami = null; reserve.push(b); } for (const c of chutes) c.vif = false; R = .02; etire = voulue = false; ecrire(); },
    temps(dt, tenu, e) {
      const boite = g.parent; if (!soleil) { scene.traverse(x => { if (x.isDirectionalLight && (!soleil || x.castShadow && !soleil.castShadow)) soleil = x; }); soleil ??= { position: new T.Vector3(-3, 4.2, 5) }; }
      const touche = tenu && e.contact; tenue += ((tenu ? 1 : 0) - tenue) * min(1, dt * 11); contact += ((touche ? 1 : 0) - contact) * min(1, dt * 24);
      // le bec reste au-dessus du point visé, au même endroit doigt posé ou non
      Nw.set(0, 0, 1); if (e.sur) { const x = e.p.x, y = e.p.y, d = .03; Nw.set(surface(x - d, y) - surface(x + d, y), surface(x, y - d) - surface(x, y + d), 2 * d).normalize(); }
      leve.set(0, HAUTEUR, .06).addScaledVector(Nw, .2 * contact).multiplyScalar(tenue).applyQuaternion(Q.copy(boite.quaternion).invert()); g.position.copy(leve); g.scale.setScalar(ECHELLE + (1 - ECHELLE) * tenue);
      presse += ((touche || voulue && tenu ? .55 + .45 * min(1, R / but) : 0) - presse) * min(1, dt * 13); o.poire.scale.set(1 - .2 * presse, 1 - .03 * presse, 1 + .06 * presse); o.plein.scale.y = 1 - .13 * presse;
      // position du bec dans le repère du visage, et retard de la goutte qui pend
      bec.copy(leve).applyQuaternion(boite.quaternion).add(boite.position); tete.worldToLocal(bec); const vx = (bec.x - becAvant.x) / max(dt, 1e-3), vy = (bec.y - becAvant.y) / max(dt, 1e-3); becAvant.copy(bec);
      const n = Math.ceil(dt / .017), h = dt / n; t += dt;
      for (let i = 0; i < n; i++) { lagV.x += ((borne(-vx * .16, -.9, .9) - lag.x) * 260 - lagV.x * 7) * h; lag.x += lagV.x * h; lagV.y += (-lag.y * 420 - lagV.y * 8) * h; lag.y = borne(lag.y + lagV.y * h, -.3, .3); bouger(h); }
      C.set(bec.x + lag.x * L, bec.y - L * (1 + lag.y) / sqrt(1 + lag.x * lag.x), bec.z); goutte(dt, tenu, tenu && tenue > .6, touche, e);
      if (!tenu && e.contact) ecraser(e.p, (ctx.outils?.[ctx.enMain]?.rayon ?? .18) * .6);   // tout autre outil, ou le doigt, les écrase
      const w = etire ? .024 * (1 - doux(L / FIL)) + .006 : min(.024, R * .8); P.iA.setXYZW(0, bec.x, bec.y, bec.z, w); P.iC.setXYZW(0, C.x, C.y, C.z, R);
      gp.instanceCount = tomber(dt); P.iA.needsUpdate = P.iC.needsUpdate = true; ecrire();
      lampe.uLampe.value.copy(soleil.position); if (soleil.target) lampe.uLampe.value.sub(soleil.target.position); lampe.uLampe.value.normalize(); lampe.uLampeVue.value.copy(lampe.uLampe.value).transformDirection(ctx.cam.matrixWorldInverse);
    },
  };
}
