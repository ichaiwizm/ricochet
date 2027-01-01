// Le masque : la spatule crème, son pot fuchsia et la nappe de crème épaisse qu'elle laisse sur la peau.
// La hauteur de crème vit dans la couche verte : la lame la racle en sillons, pousse un bourrelet devant elle et sur ses bords.
import * as T from 'three';
import { pate, appui, APPUI, BRUIT, COTE } from '../matiere.js';
import { tourne, galet, mets, CREME, FUCHSIA, ORANGE } from '../formes.js';
import { plis, PLIER } from './decolle.js';

const { sin, cos, PI, abs, exp, sqrt, max, min, pow } = Math, pas = T.MathUtils.smoothstep, glisse = T.MathUtils.lerp;
const RAYON = .21, POT = [-.42, 0, .02], HAUT_POT = .36, CONTENANCE = 5.2;      // longueur de peau couverte par une noix, en demi-visages

// --- Où la crème a le droit d'aller : z est la distance au bord libre (contour du visage, yeux avec sourcils, nez, bouche).
const ZONE = /* glsl */`
  float z, k0, k1; { vec2 q=p-vec2(0.,.013), r=vec2(.90,.925); k0=length(q/r); k1=length(q/(r*r)); z=-k0*(k0-1.)/max(k1,1e-6);
    q=vec2(abs(p.x)-.387,p.y-.215); r=vec2(.205,.262); k0=length(q/r); k1=length(q/(r*r)); z=min(z,k0*(k0-1.)/max(k1,1e-6));
    q=p-vec2(0.,-.035); r=vec2(.138,.182); k0=length(q/r); k1=length(q/(r*r)); z=min(z,k0*(k0-1.)/max(k1,1e-6));
    q=p-vec2(0.,-.41); r=vec2(.205,.118); k0=length(q/r); k1=length(q/(r*r)); z=min(z,k0*(k0-1.)/max(k1,1e-6)); }
  z+=(br(vec3(p*6.,2.))-.5)*.022;
  float a=smoothstep(0.,.03,z), ourlet=.20*exp(-pow((z-.048)/.026,2.));`;
const POSER = /* glsl */`
  float creme=max(neuf,min(t.g,plein)); if(creme<.1) creme=0.;
  t.g=mix(t.g,creme,s); float la=s*smoothstep(.12,.3,t.g); t.b=max(t.b,la*.92); t.a*=1.-la*.6; t.r*=1.-la;`;
export const passes = {
  masque: ZONE + /* glsl */`
  vec2 u=vec2(-uDir.y,uDir.x); float l=dot(p-uB,u)/uR, av=dot(p-uB,uDir)/uR, ar=dot(p-uA,uDir)/uR;
  float w=d/uR*(1.+(br(vec3(p*7.,3.))-.5)*.13), lent=br(vec3(p*3.4,9.));
  float s=(1.-smoothstep(.86,1.,w))*smoothstep(-.14,.02,ar);
  float sil=.55+.11*cos(l*5.4+.9+lent*1.4)+.06*cos(l*12.+lent*3.)+.22*(lent-.5)+.20*exp(-pow((abs(l)-.76)/.16,2.));
  float nez=.66+.24*exp(-pow((w-.68)/.2,2.)), h=mix(sil,nez,smoothstep(.0,.45,av));
  float plein=min(1.,h+ourlet)*a, sec=1.-uForce;
  float neuf=max(0.,h-sec*(.25+1.25*smoothstep(.25,.7,br(vec3(l*5.,dot(p,uDir)*1.7,1.)))))*a;` + POSER,
  // La crème se détend juste après le passage : les marches fondent, les grands sillons restent, les bords ne coulent pas.
  masqueDetend: `if(t.g>.14&&d<uR){ float s=0., k=0.; for(int i=0;i<8;i++){ float q=float(i)*.7854; float g=texture2D(uT,vUv+vec2(cos(q),sin(q))*(i%2==0?.0065:.0042)).g; float o=smoothstep(.12,.3,g); s+=g*o; k+=o; }
    if(k>.5) t.g=mix(t.g,max(s/k,.15),uForce*(1.-smoothstep(uR*.6,uR,d))*k/8.); }`,
  masqueNoix: ZONE + /* glsl */`
  vec2 c=p-uB; float w=length(c)/uR*(1.+(br(vec3(p*7.,3.))-.5)*.16), s=1.-smoothstep(.84,1.,w);
  float h=.62+.26*exp(-w*w*3.)+.09*cos(atan(c.y,c.x)+w*9.), plein=min(1.,h+ourlet)*a, neuf=plein*uForce;` + POSER,
};

// --- La matière. Deux fenêtres se reflètent dans la crème : elles s'étirent le long des sillons.
const REFLETS = /* glsl */`
float carreau(vec2 r, vec2 c, vec2 t, float m){ vec2 q=abs(r-c)-t; return 1.-smoothstep(-m,m,length(max(q,0.))+min(max(q.x,q.y),0.)); }
vec3 fenetres(vec3 n, vec3 v){ vec3 r=reflect(-v,n); r.xy/=sqrt(max(.02,(1.+r.z)*.5));
  float f=carreau(r.xy,vec2(-.56,.80),vec2(.25,.15),.07)*1.15+carreau(r.xy,vec2(.98,.30),vec2(.05,.34),.06)*.42+carreau(r.xy,vec2(.1,1.28),vec2(.55,.03),.08)*.35
    +carreau(r.xy,vec2(-.15,-.62),vec2(.6,.035),.13)*.16;
  return vec3(1.,.95,.92)*f; }`;
const lueur = { uLueur: { value: 1 } };
const LUIRE = /* glsl */`#include <opaque_fragment>
  gl_FragColor.rgb+=fenetres(normal,normalize(vViewPosition))*uLueur*(gl_FrontFacing?1.:.35);`;
const cremeux = o => new T.MeshPhysicalMaterial({ color: '#c4195c', roughness: .34, clearcoat: 1, clearcoatRoughness: .09, sheen: .35, sheenRoughness: .45, sheenColor: new T.Color('#ff4f93'), ...o });
function crème() {                                               // la noix sur la lame et le contenu du pot
  const m = cremeux({ side: T.DoubleSide });
  m.onBeforeCompile = h => { Object.assign(h.uniforms, lueur); h.fragmentShader = h.fragmentShader.replace('#include <common>', '#include <common>\nuniform float uLueur;' + REFLETS).replace('#include <opaque_fragment>', LUIRE); };
  m.customProgramCacheKey = () => 'cremeSeule'; return m;
}

const LIRE = /* glsl */`uniform sampler2D uC;
float haut(vec2 p){ float x=clamp((texture2D(uC,p/${COTE.toFixed(1)}+.5).g-.12)/.88,0.,1.2); return .088*sqrt(x)*(.45+.55*x); }
// Pour la forme seulement : la même hauteur sans marche plus raide que le maillage. Le rond du bord vient de la lumière.
float masse(vec2 p){ const float m=.011; return min(haut(p),(haut(p+vec2(m,0.))+haut(p-vec2(m,0.))+haut(p+vec2(0.,m))+haut(p-vec2(0.,m))+haut(p+m)+haut(p-m)+haut(p+vec2(m,-m))+haut(p+vec2(-m,m)))*.125); }`;
export function couche(couches, ombre) {
  const m = ombre ? new T.MeshDepthMaterial({ depthPacking: T.RGBADepthPacking, side: T.DoubleSide }) : cremeux({ side: T.DoubleSide, alphaToCoverage: true });
  m.onBeforeCompile = h => {
    Object.assign(h.uniforms, appui, plis, lueur, { uC: plis.uMasque ?? couches.texture }); // copie figée pendant le décollage
    h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;' + APPUI + LIRE + PLIER)
      .replace('#include <begin_vertex>', /* glsl */`vP=position; vec3 nn=normalize(normal);
        vec3 transformed=presser(position+normalize(nn*.3+vec3(0.,0.,1.))*(masse(position.xy)+.0025)); plier(transformed,nn,position.xy);`)
      .replace('#include <defaultnormal_vertex>', ombre ? '#include <defaultnormal_vertex>' : /* glsl */`{ vec3 pp=position, n2=normalize(normal); plier(pp,n2,position.xy); objectNormal=n2; }\n#include <defaultnormal_vertex>`);
    h.fragmentShader = h.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vP; varying float vLeve; uniform float uLueur;\nuniform mat3 normalMatrix;' + LIRE + REFLETS)
      .replace('#include <clipping_planes_fragment>', /* glsl */`#include <clipping_planes_fragment>
        float gc=texture2D(uC,vP.xy/${COTE.toFixed(1)}+.5).g; if(gc<.13||vP.z<-.05) discard;`);
    if (ombre) return;
    h.fragmentShader = h.fragmentShader.replace('#include <color_fragment>', /* glsl */`#include <color_fragment>
        diffuseColor.a=clamp((gc-.13)/max(fwidth(gc),1e-4),0.,1.);
        const float e=.0052, E=.021; float hc=haut(vP.xy);
        vec2 pente=vec2(haut(vP.xy+vec2(e,0.))-haut(vP.xy-vec2(e,0.)),haut(vP.xy+vec2(0.,e))-haut(vP.xy-vec2(0.,e)))/(2.*e);
        float autour=(haut(vP.xy+vec2(E,0.))+haut(vP.xy-vec2(E,0.))+haut(vP.xy+vec2(0.,E))+haut(vP.xy-vec2(0.,E)))*.25;
        diffuseColor.rgb*=clamp(1.02+(hc-autour)*16.,.66,1.16);                       // le fond des sillons s'assombrit
        diffuseColor.rgb=mix(diffuseColor.rgb*vec3(1.12,1.5,1.25)+vec3(.05,.004,.012),diffuseColor.rgb,smoothstep(.006,.04,hc));  // mince, elle laisse passer la peau
        if(!gl_FrontFacing) diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.86,.13,.36),.5);`)
      .replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nif(!gl_FrontFacing) roughnessFactor=.5;')
      .replace('#include <normal_fragment_maps>', /* glsl */`pente*=min(1.,2.4/max(length(pente),1e-4)); normal=normalize(normal-normalMatrix*vec3(pente,0.)*mix(.92,.42,vLeve)*(gl_FrontFacing?1.:-.5));`)
      .replace('#include <clearcoat_normal_fragment_maps>', 'clearcoatNormal=normal;')
      .replace('#include <opaque_fragment>', LUIRE);
  };
  m.customProgramCacheKey = () => 'masqueCreme' + !!ombre;
  return m;
}

// --- Les formes.
function grille(f, nu, nv) {
  const p = [], ix = [], w = nu + 1; for (let j = 0; j <= nv; j++) for (let i = 0; i <= nu; i++) p.push(...f(i / nu, j / nv));
  for (let j = 0; j < nv; j++) for (let i = 0; i < nu; i++) { const a = j * w + i, b = a + 1, c = a + w, d = c + 1; ix.push(a, b, d, a, d, c); }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(p, 3)); g.setIndex(ix); g.computeVertexNormals();
  const n = g.attributes.normal, v = new T.Vector3(); for (let j = 0; j <= nv; j++) { const a = j * w, b = a + nu; v.set(n.getX(a) + n.getX(b), n.getY(a) + n.getY(b), n.getZ(a) + n.getZ(b)).normalize(); n.setXYZ(a, v.x, v.y, v.z); n.setXYZ(b, v.x, v.y, v.z); }
  return g;
}
export function spatule() {                                             // palette large et ronde, col, manche dodu ; un seul morceau de pâte
  const L = 1.1, rond = (c, q) => Math.sign(c) * pow(abs(c), q);
  return grille((u, v) => {
    const y = L * (v < .5 ? 2 * v * v * 1.0 : 1 - 2 * (1 - v) * (1 - v)), a = u * 2 * PI, m = pas(y, .3, .62);
    let w = glisse(.198 + .008 * sin(y * 9), .092 + .035 * pas(y, .66, .98), m), e = glisse(.024, .078, pas(y, .22, .7));
    const bout = y < .15 ? sqrt(max(0, 1 - pow(1 - y / .15, 2.3))) : y > L - .1 ? sqrt(max(0, 1 - pow((y - L + .1) / .1, 2.4))) : 1; w *= bout; e *= y < .15 ? glisse(.45, 1, bout) * min(1, bout * 4) : bout;
    return [w * rond(sin(a), .9) + .035 * sin(y * 2.6), y, e * rond(cos(a), .9) + .07 * y * y + .02 * exp(-pow((y - .3) / .2, 2))];
  }, 44, 96);
}
export function pot() {
  const g = new T.Group(), H = HAUT_POT, terre = pate(FUCHSIA, { roughness: .5, clearcoat: .35 });
  g.add(mets(tourne([[.001, 0], [.2, 0], [.255, .025], [.275, .09], [.272, .18], [.245, .235], [.222, .25], [.222, .262], [.246, .272], [.25, .285], [.226, .298], [.226, .306], [.25, .318], [.254, H - .012], [.236, H + .004], [.21, H - .01], [.204, H - .06], [.001, H - .08]], 72), terre));
  const coeur = mets(grille((u, v) => {                          // la crème monte en tourbillon et finit en pointe couchée
    const r = v * .207, a = u * 2 * PI, k = v, t = sin(a - v * 12.5), y = .105 * pow(max(0, 1 - k * k), .8) + .017 * t * min(1, k * 5) * (1 - pow(k, 6)) + .05 * exp(-k * k * 60);
    return [r * cos(a) + .035 * exp(-k * k * 40), H - .02 + y, r * sin(a)];
  }, 72, 44), g.creme = crème()); g.add(coeur); return { g, coeur, matiere: g.creme };
}

export function creer(ctx) {
  const g = new T.Group(), { g: lePot, coeur, matiere } = pot(); lePot.position.set(POT[0], -1.8 + POT[1], 1.62 + POT[2]); ctx.scene.add(lePot);
  g.add(mets(spatule(), pate(CREME, { roughness: .55 }))); const pastille = mets(galet(.05, .085, .022, 4, 32), pate(ORANGE)); pastille.position.set(.02, .9, .135); g.add(pastille);
  const noix = mets(galet(.2, .105, .07, 2.3, 40), matiere); { const p = noix.geometry.attributes.position; for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i); p.setZ(i, p.getZ(i) * (1 + .18 * sin(x * 21 + y * 9))); p.setY(i, y + .9 * x * x); } noix.geometry.computeVertexNormals(); } g.add(noix);

  let bas = 0, charge = 1, montre = 1, tenuK = 0, trempe = 0, temps = 0, servi = false, repris = -9, bond = 0;
  const A = new T.Vector2(), B = new T.Vector2(), D = new T.Vector2(1, 0), v2 = new T.Vector2(); let pose = false;
  const X = new T.Vector3(), Y = new T.Vector3(), Z = new T.Vector3(), N = new T.Vector3(), P = new T.Vector3(), v3 = new T.Vector3(), survol = new T.Vector3(), F = new T.Vector3(0, 0, 1), M = new T.Matrix4(), W = new T.Quaternion(), R = new T.Quaternion(), S = new T.Quaternion(), I = new T.Quaternion();
  // Le manche part vers le bas et vers la joueuse, du côté de la joue travaillée.
  const orienter = (angle, leve) => { const c = cos(angle), s = sin(angle), a = cos(leve), b = sin(leve); Y.set(c * a, s * a, b); Z.set(-c * b, -s * b, a); X.crossVectors(Y, Z); return W.setFromRotationMatrix(M.makeBasis(X, Y, Z)); };
  const repos = new T.Euler().setFromQuaternion(orienter(-PI / 2 + .8, .6));
  const libre = p => (p.x / .9) ** 2 + (p.y / .93) ** 2 < 1 && ((abs(p.x) - .387) / .2) ** 2 + ((p.y - .215) / .26) ** 2 > 1 && (p.x / .2) ** 2 + ((p.y + .41) / .115) ** 2 > 1 && (p.x / .14) ** 2 + ((p.y + .035) / .18) ** 2 > 1;
  const surPot = e => {                                          // le doigt vise-t-il le pot ? comparé à l'écran
    if (e.sur) return false; P.set(e.p.x, e.p.y, .75); ctx.tete.localToWorld(P).project(ctx.cam); const x = P.x, y = P.y;
    P.copy(lePot.position); P.y += .24; P.project(ctx.cam); const px = P.x, py = P.y; P.copy(lePot.position); P.x += .33; P.y += .56; P.project(ctx.cam);
    return abs(x - px) < abs(P.x - px) && abs(y - py) < abs(P.y - py);
  };
  const o = {
    id: 'masque', g, rayon: RAYON, incline: [repos.x, repos.y, repos.z], repos: [POT[0] + .07, .2, POT[2]], couche: [0, 0, .6], haut: 1.1, son: 'creme', appui: .035, recul: .06, pot: lePot,
    charge: () => charge,
    // Un clic sur le pot, spatule en main : vrai si elle vient d'y reprendre de la crème, donc on ne la repose pas.
    tremper: () => charge < .97 || temps - repris < 1.2,
    appuyer(e) { A.copy(e.p); pose = true; if (charge > .04) { ctx.couches.passer('masqueNoix', A, A, RAYON * .92, min(1, charge * 4), D); if (libre(A)) charge = max(0, charge - .025); } },
    glisser(e) {
      if (!pose) { A.copy(e.p); pose = true; return; }
      v2.subVectors(e.p, A); const l = v2.length(); if (l < .008) return; v2.divideScalar(l);
      const n = min(5, Math.ceil(l / .06)), tourneV = min(1, l / .05 / n); B.copy(A);
      for (let i = 1; i <= n; i++) {                             // la lame pivote peu à peu : les sillons tournent avec le geste
        if (D.dot(v2) < -.6) D.copy(v2); else D.lerp(v2, tourneV * .7).normalize();
        P.set(A.x, A.y, 0); A.set(glisse(B.x, e.p.x, i / n), glisse(B.y, e.p.y, i / n)); v2.set(P.x, P.y);
        ctx.couches.passer('masque', v2, A, RAYON, pas(charge, 0, .16), D); v2.subVectors(e.p, B).divideScalar(l);
      }
      ctx.couches.passer('masqueDetend', B, e.p, RAYON * 2, min(.62, l * 5), D);
      if (libre(e.p)) charge = max(0, charge - l / CONTENANCE);
    },
    glisserDehors() { pose = false; }, lacher() { pose = false; },
    vider() { charge = 1; },
    temps(dt, tenu, e) {
      temps += dt; tenuK += ((tenu ? 1 : 0) - tenuK) * min(1, dt * 12); const b = o.boite;
      const vise = tenu && surPot(e); if (!vise) servi = false;
      const plonge = vise && !servi && (charge < .97 || trempe > .02); trempe = plonge ? min(1, trempe + dt * 2.6) : max(0, trempe - dt * 4);
      if (plonge && trempe >= 1) { charge = 1; servi = true; repris = temps; bond = 1; ctx.son?.jouer('plop', { x: -.2, force: .7 }); }
      if (!tenu && tenuK < .05) charge = 1;                      // posée dans son pot, elle se recharge
      montre += (charge - montre) * min(1, dt * (charge > montre ? 9 : 14)); const c = montre;
      noix.visible = c > .02; noix.scale.set(.7 + .3 * c, .5 + .5 * c, .3 + .7 * c); noix.position.set(0, .05 - .025 * c, -.048 - .034 * c);
      bond = max(0, bond - dt * 1.6); const r = bond * sin(bond * 15) * .16; coeur.scale.set(1 - r * .15, 1, 1 - r * .15); coeur.position.y = -.01 * bond + r * .08;
      if (tenuK > .01) {                                         // le poignet suit la joue et la pente de la peau
        bas += ((!e.sur && e.p.y < -1 ? 1 : 0) - bas) * min(1, dt * 9); if (bas > .5) orienter(PI / 2 + .7, .12); else orienter(-PI / 2 + .95 * Math.tanh(e.p.x * 2.2 + .35) + .22 * D.x * (e.contact ? 1 : 0), e.contact ? .52 : .66);
        if (e.sur) { N.copy(ctx.normaleFace(e.p.x, e.p.y)); R.setFromUnitVectors(F, N); W.premultiply(S.identity().slerp(R, .55)); }
        S.copy(b.quaternion).invert().multiply(W); g.quaternion.slerp(S, min(1, dt * 14)); g.quaternion.slerp(I, 1 - min(1, tenuK * 1.05)); g.position.z = .098 * tenuK * (e.contact ? 1 : 0);
      } else { g.quaternion.identity(); g.position.z = 0; }
      if (bas > .01 && tenuK > .01) {                             // au-dessus du comptoir : manche en l'air, devant les objets, jamais dedans
        P.set(e.p.x, e.p.y, .75); ctx.tete.localToWorld(P); v3.subVectors(ctx.cam.position, P); P.addScaledVector(v3, (1.72 - P.z) / v3.z); P.y = max(P.y + .12, -1.8 + (vise ? HAUT_POT + .24 : .1)); survol.lerp(P, bas < .1 ? 1 : min(1, dt * 20)); b.position.lerp(survol, bas * tenuK);
      }
      if (trempe > 0) {                                          // plongeon : au-dessus du pot, dedans, puis ressort chargée
        const k = pas(trempe, 0, .45), fond = pas(trempe, .4, .95); P.copy(lePot.position); P.y += glisse(.72, .27, fond); P.x += .05 * sin(trempe * 7); b.position.lerp(P, k);
        S.setFromAxisAngle(F, -.42 + .3 * fond); W.copy(S); b.quaternion.slerp(W, k); g.quaternion.slerp(I, k);
      }
      if (ctx.scene.environmentIntensity !== undefined) { o.jour ??= ctx.scene.environmentIntensity || 1; lueur.uLueur.value = min(1.2, ctx.scene.environmentIntensity / o.jour); }
    },
  };
  return o;
}
