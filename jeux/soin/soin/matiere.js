// La pâte et les couches posées sur la peau. Tout se calcule sur la carte graphique, dans le plan de face du visage.
import * as T from 'three';
import { APPUI } from './gestes/rouleau.js';

export const COTE = 2.6;                                      // côté du carré de peau couvert par les couches
export const BRUIT = /* glsl */`
float ha(vec3 p){ p = fract(p*.3183099+.1); p *= 17.; return fract(p.x*p.y*p.z*(p.x+p.y+p.z)); }
float br(vec3 x){ vec3 i=floor(x), f=fract(x); f=f*f*(3.-2.*f);
  return mix(mix(mix(ha(i),ha(i+vec3(1,0,0)),f.x),mix(ha(i+vec3(0,1,0)),ha(i+vec3(1,1,0)),f.x),f.y),
             mix(mix(ha(i+vec3(0,0,1)),ha(i+vec3(1,0,1)),f.x),mix(ha(i+vec3(0,1,1)),ha(i+vec3(1,1,1)),f.x),f.y),f.z); }
`;
// Relief de pâte : bosses molles des doigts, puis quelques empreintes en arcs fins.
const GRAIN = /* glsl */`
float relief(vec3 p){
  float b = br(p*3.1)*.62 + br(p*8.)*.2;
  float zone = smoothstep(.56,.78,br(p*1.9+7.));
  float arc = sin((length(p.xy-floor(p.xy*1.3+.5)/1.3)+br(p*2.5)*.12)*190.);
  return b*.05 + arc*zone*.00055 + br(p*46.)*.0012;
}`;

// Ce qui appuie sur la peau : un creux sous l'outil et un bourrelet autour.
export const appui = { uAppui: { value: new T.Vector4(0, 0, .3, 0) }, uTire: { value: new T.Vector2() }, uNez: { value: 0 } };
export { APPUI };

// Une matière de pâte. `suit` la fait bouger avec la peau.
export function pate(couleur, o = {}) {
  const { suit, grain = 1, tricot, ...reste } = o;
  const m = new T.MeshPhysicalMaterial({ color: couleur, roughness: .62, clearcoat: .12, clearcoatRoughness: .55, sheen: .35, sheenRoughness: .6, sheenColor: new T.Color(couleur).lerp(new T.Color('#ffd9cf'), .5), ...reste });
  m.onBeforeCompile = h => {
    Object.assign(h.uniforms, appui);
    h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;' + (suit ? APPUI : ''))
      .replace('#include <beginnormal_vertex>', '#include <beginnormal_vertex>\n' + (suit ? 'objectNormal=roulerNormale(position,objectNormal);' : ''))
      .replace('#include <begin_vertex>', `#include <begin_vertex>\nvP = position; ${suit ? 'transformed = presser(transformed);' : ''}`);
    h.fragmentShader = h.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;\nuniform mat3 normalMatrix;' + BRUIT + GRAIN + (tricot ? TRICOT : ''))
      .replace('#include <normal_fragment_maps>', `{ const float e=.004; float r0=${tricot ? 'maille(vP)' : 'relief(vP)'};
        vec3 g=vec3(${['e,0,0', '0,e,0', '0,0,e'].map(d => `${tricot ? 'maille' : 'relief'}(vP+vec3(${d}))-r0`).join(',')})/e;
        normal=normalize(normal-normalMatrix*g*${(tricot ? 1 : grain * 1.15).toFixed(2)}); }`)
      .replace('#include <color_fragment>', `#include <color_fragment>\ndiffuseColor.rgb *= .93+.13*br(vP*2.3)${tricot ? '*(.72+.4*maille(vP)*28.)' : ''};`);
  };
  m.customProgramCacheKey = () => `pate${!!suit}${grain}${!!tricot}`;
  return m;
}
const TRICOT = /* glsl */`
float maille(vec3 p){ float a=atan(p.x,p.z+1.2)*13.; vec2 q=vec2(a,p.y*11.); float c=fract(q.x)-.5; q.y+=abs(c)*1.5; float l=fract(q.y)-.5;
  return .034*sqrt(max(0.,1.-3.2*l*l))*smoothstep(.0,.13,abs(c))*smoothstep(.5,.36,abs(c)); }`;

// Couches : R mousse, V masque, B brillance, A saleté.
export const LIBRE = /* glsl */`
float ov(vec2 p, vec2 c, vec2 r){ return length((p-c)/r); }
float libre(vec2 p){                                          // là où le masque a le droit d'aller
  vec2 q=vec2(abs(p.x),p.y);
  float t = 1.-smoothstep(.93,1.,ov(p,vec2(0.,.02),vec2(.93,.93)));
  t *= smoothstep(1.,1.16,ov(q,vec2(.385,.2),vec2(.205,.265)));
  t *= smoothstep(1.,1.2,ov(p,vec2(0.,-.4),vec2(.19,.115)));
  return t;
}`;
const POSE = /* glsl */`
precision highp float; varying vec2 vUv; uniform sampler2D uT; uniform vec2 uA,uB,uDir; uniform float uR,uForce,uGraine; uniform int uMode;
${BRUIT}${LIBRE}
void main(){
  vec4 t=texture2D(uT,vUv); vec2 p=(vUv-.5)*${COTE.toFixed(1)};
  vec2 ab=uB-uA; float k=clamp(dot(p-uA,ab)/max(dot(ab,ab),1e-7),0.,1.); vec2 v=p-uA-ab*k; float d=length(v);
  float n=br(vec3(p*11.,uGraine)), f=1.-smoothstep(uR*.55,uR,d+(n-.5)*uR*.35);
  __PASSES__
  gl_FragColor=t;
}`;
export class Couches {
  constructor(rendu, passes, n = 1024) {                      // passes : { nom: glsl }, voir CONTRAT.md
    this.noms = Object.keys(passes); const corps = this.noms.map((k, i) => `${i ? 'else ' : ''}if(uMode==${i}){ ${passes[k]} }`).join('\n');
    this.rendu = rendu;
    const o = { type: T.HalfFloatType, minFilter: T.LinearFilter, magFilter: T.LinearFilter, depthBuffer: false };
    this.a = new T.WebGLRenderTarget(n, n, o); this.b = new T.WebGLRenderTarget(n, n, o);
    this.u = { uT: { value: null }, uA: { value: new T.Vector2() }, uB: { value: new T.Vector2() }, uDir: { value: new T.Vector2(1, 0) }, uR: { value: .2 }, uForce: { value: 1 }, uGraine: { value: 0 }, uMode: { value: 0 } };
    this.scene = new T.Scene(); this.cam = new T.OrthographicCamera(-1, 1, 1, -1, 0, 1);
    this.scene.add(new T.Mesh(new T.PlaneGeometry(2, 2), new T.ShaderMaterial({ uniforms: this.u, vertexShader: 'varying vec2 vUv; void main(){ vUv=uv; gl_Position=vec4(position.xy,0.,1.); }', fragmentShader: POSE.replace('__PASSES__', () => corps), depthTest: false, depthWrite: false, blending: T.NoBlending })));
    this.texture = { value: null }; this.passer('debut', { x: 9, y: 9 }, { x: 9, y: 9 }, .1, 1);
  }
  passer(mode, a, b, r, force, dir) {
    const u = this.u; u.uMode.value = this.noms.indexOf(mode); u.uA.value.set(a.x, a.y); u.uB.value.set(b.x, b.y); u.uR.value = r; u.uForce.value = force; u.uGraine.value = Math.random() * 40; if (dir) u.uDir.value.copy(dir);
    u.uT.value = this.a.texture; this.rendu.setRenderTarget(this.b); this.rendu.render(this.scene, this.cam); this.rendu.setRenderTarget(null);
    [this.a, this.b] = [this.b, this.a]; this.texture.value = this.a.texture;
  }
}

const LIRE = /* glsl */`uniform sampler2D uC; vec4 couche(vec2 p){ return texture2D(uC,p/${COTE.toFixed(1)}+.5); }`;
const axes = h => {
  h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;')
  h.fragmentShader = h.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;\nuniform mat3 normalMatrix;' + BRUIT + GRAIN + LIRE);
};

// La peau : pâte pêche, joues roses, saleté, ombre des couches, puis l'éclat mouillé.
export function peau(couches) {
  const m = new T.MeshPhysicalMaterial({ color: '#f3b590', roughness: .6, clearcoat: 1, clearcoatRoughness: .2, sheen: .5, sheenRoughness: .5, sheenColor: new T.Color('#ff9a80') });
  m.onBeforeCompile = h => {
    axes(h); Object.assign(h.uniforms, appui, { uC: couches.texture });
    h.vertexShader = h.vertexShader.replace('varying vec3 vP;', 'varying vec3 vP;' + APPUI).replace('#include <begin_vertex>', '#include <begin_vertex>\nvP=position; transformed=presser(transformed);');
    h.fragmentShader = h.fragmentShader.replace('varying vec3 vP;', 'varying vec3 vP; uniform vec4 uAppui; float gEclat;')
      .replace('#include <color_fragment>', /* glsl */`#include <color_fragment>
        vec4 c=vP.z>-.1?couche(vP.xy):vec4(0.); gEclat=c.b;
        vec2 q=vec2(abs(vP.x),vP.y);
        float joue=1.-smoothstep(.08,.33,length(q-vec2(.56,-.25))+(br(vP*7.)-.5)*.03);
        float nez=(1.-smoothstep(.09,.19,length((vP.xy-vec2(0.,-.03))*vec2(1.2,.9))))*step(.5,vP.z);
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.93,.235,.19),joue*.72);
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.90,.27,.19),nez*.7);
        diffuseColor.rgb*=.95+.09*br(vP*2.3);
        float app=exp(-pow(length(vP.xy-uAppui.xy)/uAppui.z,2.)*1.2)*clamp(uAppui.w*6.,0.,1.)*step(0.,vP.z);
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.95,.33,.25),app*.35);
        float sale=smoothstep(.25,.7,c.a); diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.20,.105,.06)*(.8+.5*br(vP*18.)),sale*.82);
        float o=0.; for(int i=1;i<5;i++){ vec2 s=vP.xy+vec2(-.018,.026)*float(i); vec4 l=couche(s); o+=smoothstep(.05,.5,max(l.r,l.g)); }
        diffuseColor.rgb*=mix(vec3(1.),vec3(.60,.40,.40),o*.2*step(-.1,vP.z));
        diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*vec3(1.05,.98,.95)+vec3(.02,.008,.004),gEclat);`)
      .replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nroughnessFactor=mix(.62,.34,gEclat);')
      .replace('#include <normal_fragment_maps>', /* glsl */`{ const float e=.004; float r0=relief(vP); vec3 g=vec3(relief(vP+vec3(e,0,0))-r0,relief(vP+vec3(0,e,0))-r0,relief(vP+vec3(0,0,e))-r0)/e;
        float s0=smoothstep(.2,.7,couche(vP.xy).a); vec2 gs=vec2(smoothstep(.2,.7,couche(vP.xy+vec2(e,0)).a)-s0,smoothstep(.2,.7,couche(vP.xy+vec2(0,e)).a)-s0)/e*.02*step(0.,vP.z);
        normal=normalize(normal-normalMatrix*(g*mix(.9,.35,gEclat)+vec3(gs,0.))); }`)
      .replace('#include <clearcoat_normal_fragment_maps>', '#include <clearcoat_normal_fragment_maps>\nclearcoatNormal=normalize(mix(clearcoatNormal,normal,.6));')
      .replace('#include <lights_physical_fragment>', '#include <lights_physical_fragment>\nmaterial.clearcoat=.06+.8*gEclat; material.clearcoatRoughness=mix(.5,.17,gEclat);');
  };
  return m;
}

// Le masque : épais, brillant, avec les sillons de la spatule. Il se replie sur lui-même quand on le décolle.
export const decolle = { uPli: { value: new T.Vector4(1, 0, -9, 0) }, uMilieu: { value: 0 }, uChute: { value: new T.Vector4() }, uOpaque: { value: 1 } };
const EPAIS = /* glsl */`float ep(float g){ return .062*sqrt(clamp((g-.12)*1.35,0.,1.3)); }`;
const PLIER = /* glsl */`
uniform vec4 uPli; uniform float uMilieu; uniform vec4 uChute; varying float vLeve;
vec3 tourner(vec3 v, vec3 k, float a){ return v*cos(a)+cross(k,v)*sin(a)+k*dot(k,v)*(1.-cos(a)); }
void plier(inout vec3 p, inout vec3 n, vec2 q){
  vec2 d=uPli.xy, w=vec2(-d.y,d.x); float s=dot(q,d), l=dot(q,w)-uMilieu, u=uPli.z-s-uPli.w*l*l; vLeve=0.;
  if(u<=0.) return; const float r=.11; float a=min(u/r,2.75), reste=max(0.,u-2.75*r);
  float dx=u-r*sin(a)-reste*cos(a), dz=r*(1.-cos(a))+reste*sin(a);
  p.xy+=d*dx; p.z=max(p.z,.55)+dz*.9+min(u,.6)*.1; p.xy-=w*l*min(.35,reste*.22);
  n=normalize(tourner(n,vec3(w,0.),a)); vLeve=smoothstep(0.,.1,u);
}`;
export function masque(couches, ombre) {
  const m = ombre ? new T.MeshDepthMaterial({ depthPacking: T.RGBADepthPacking, side: T.DoubleSide })
    : new T.MeshPhysicalMaterial({ color: '#d3126b', roughness: .3, clearcoat: 1, clearcoatRoughness: .1, side: T.DoubleSide, sheen: .3, sheenColor: new T.Color('#ff5fa8'), transparent: false });
  m.onBeforeCompile = h => {
    Object.assign(h.uniforms, appui, decolle, { uC: couches.texture });
    h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;' + APPUI + LIRE + EPAIS + PLIER)
      .replace('#include <begin_vertex>', /* glsl */`vP=position; vec3 nn=normalize(normal); float hh=ep(couche(position.xy).g);
        vec3 transformed=presser(position+nn*(hh-.004)); plier(transformed,nn,position.xy); transformed+=uChute.xyz;`)
      .replace('#include <defaultnormal_vertex>', ombre ? '#include <defaultnormal_vertex>' : /* glsl */`{ vec3 pp=position, n2=normalize(normal); plier(pp,n2,position.xy); objectNormal=n2; }\n#include <defaultnormal_vertex>`);
    h.fragmentShader = h.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vP; varying float vLeve; uniform float uOpaque;\nuniform mat3 normalMatrix;' + LIRE + EPAIS + BRUIT)
      .replace('#include <clipping_planes_fragment>', '#include <clipping_planes_fragment>\nif(couche(vP.xy).g<.14||vP.z<-.05) discard;')
      .replace('#include <color_fragment>', '#include <color_fragment>\nfloat gg=couche(vP.xy).g; diffuseColor.rgb*=.78+.34*smoothstep(.3,1.,gg); if(!gl_FrontFacing) diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.93,.20,.45),.6);')
      .replace('#include <normal_fragment_maps>', /* glsl */`{ const float e=.0055; float a=ep(couche(vP.xy+vec2(e,0)).g)-ep(couche(vP.xy-vec2(e,0)).g), b=ep(couche(vP.xy+vec2(0,e)).g)-ep(couche(vP.xy-vec2(0,e)).g);
        normal=normalize(normal-normalMatrix*vec3(a,b,0.)/(2.*e)*mix(1.,.45,vLeve)*(gl_FrontFacing?1.:-.5)); }`)
      .replace('#include <clearcoat_normal_fragment_maps>', 'clearcoatNormal=normal;');
  };
  m.customProgramCacheKey = () => 'masque' + !!ombre;
  return m;
}

// La mousse : des paquets blancs et mats, gonflés, creusés de toutes petites bulles.
const GONFLE = /* glsl */`float mo(vec2 p){ float r=couche(p).r; float n=br(vec3(p*7.,2.))*.62+br(vec3(p*15.,5.))*.38; return .27*sqrt(clamp((r-.1)*1.2,0.,1.))*(.35+.85*n); }`;
export function mousse(couches, ombre) {
  const m = ombre ? new T.MeshDepthMaterial({ depthPacking: T.RGBADepthPacking }) : new T.MeshPhysicalMaterial({ color: '#fffaf5', roughness: .72, sheen: 1, sheenRoughness: .5, sheenColor: new T.Color('#ffe3ea') });
  m.onBeforeCompile = h => {
    Object.assign(h.uniforms, appui, { uC: couches.texture });
    h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;' + APPUI + LIRE + BRUIT + GONFLE)
      .replace('#include <begin_vertex>', 'vP=position; vec3 transformed=presser(position+normalize(normal+vec3(0,0,.5))*(mo(position.xy)-.004));');
    h.fragmentShader = h.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;\nuniform mat3 normalMatrix;' + LIRE + BRUIT + GONFLE)
      .replace('#include <clipping_planes_fragment>', '#include <clipping_planes_fragment>\nif(couche(vP.xy).r<.12||vP.z<-.05) discard;')
      .replace('#include <color_fragment>', '#include <color_fragment>\nfloat hm=mo(vP.xy); diffuseColor.rgb*=mix(vec3(.86,.74,.78),vec3(1.),smoothstep(.02,.15,hm)); diffuseColor.rgb*=.95+.05*br(vP*70.);')
      .replace('#include <normal_fragment_maps>', /* glsl */`{ const float e=.008; vec2 g=vec2(mo(vP.xy+vec2(e,0))-mo(vP.xy-vec2(e,0)),mo(vP.xy+vec2(0,e))-mo(vP.xy-vec2(0,e)))/(2.*e);
        g+=.10*vec2(br(vP*60.)-.5,br(vP*60.+9.)-.5); normal=normalize(normal-normalMatrix*vec3(g,0.)*.8); }`);
  };
  m.customProgramCacheKey = () => 'mousse' + !!ombre;
  return m;
}
