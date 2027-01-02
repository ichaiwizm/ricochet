// La lumière du soir, la même pour tout : un soleil bas et chaud, un ciel bleu qui remplit les ombres, une brume qui dore vers le soleil.
import * as T from "./vendor/three.module.js";
const az=-.62, h=.2;
export const SOLEIL=new T.Vector3(Math.sin(az)*Math.cos(h), Math.sin(h), -Math.cos(az)*Math.cos(h));
export const commun={soleil:{value:SOLEIL}, temps:{value:0}, lampes:{value:Array.from({length:6}, ()=>new T.Vector4(0, -999, 0, 0))}};
export const LUMIERE=/* glsl */`
uniform vec3 soleil; uniform float temps; uniform vec4 lampes[6];
float h21(vec2 p){ vec3 q=fract(p.xyx*.1031); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
float vn(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h21(i),h21(i+vec2(1,0)),f.x),mix(h21(i+vec2(0,1)),h21(i+vec2(1,1)),f.x),f.y); }
const vec3 OR=vec3(3.15,1.50,.62), HAUT=vec3(.155,.235,.60), BAS=vec3(.30,.19,.32);
vec3 ciel(vec3 d){
  float s=max(dot(d,soleil),0.), y=max(d.y,0.);
  vec3 c=mix(vec3(1.02,.46,.25),vec3(.50,.33,.52),smoothstep(0.,.24,y));
  c=mix(c,vec3(.055,.105,.33),smoothstep(.10,.70,y));
  c=mix(c,vec3(.26,.25,.52),(1.-smoothstep(-.2,.75,dot(normalize(d.xz+1e-5),normalize(soleil.xz))))*.65*(1.-smoothstep(.1,.6,y)));
  return c+vec3(1.,.46,.15)*(.42*pow(s,6.)+.75*pow(s,42.)+1.6*pow(s,420.));
}
vec3 brume(vec3 c, vec3 W){
  vec3 d=W-cameraPosition; float l=length(d); d/=l;
  float q=1.-exp(-pow(l/5200.,1.15)*clamp(1.15-(W.y+150.)*.0011,.25,1.7));
  vec3 b=ciel(normalize(vec3(d.x,abs(d.y)*.25+.015,d.z)));
  return mix(c,min(b,vec3(1.5)),clamp(q,0.,.97));
}
vec3 feux(vec3 W, vec3 N){ vec3 r=vec3(0); for(int i=0;i<6;i++){ vec3 d=lampes[i].xyz-W; float l=dot(d,d); r+=lampes[i].w*vec3(2.6,1.15,.34)*(max(dot(N,d)/sqrt(l),0.)*.8+.2)/(1.+l*.32); } return r; }
vec3 eclairer(vec3 c, vec3 N, vec3 W, float ombre, float enrobe){
  float n=clamp((dot(N,soleil)+enrobe)/(1.+enrobe),0.,1.);
  return c*(OR*n*ombre+mix(BAS,HAUT,.5+.5*N.y)*.92+feux(W,N));
}
vec3 rendre(vec3 c){ c*=.64; c=(c*(2.51*c+.03))/(c*(2.43*c+.59)+.14); c=clamp(c,0.,1.); return pow(c,vec3(1./2.2)); }
`;
const SOMMET=/* glsl */`
#define HAS_NORMAL
#include <common>
#include <shadowmap_pars_vertex>
varying vec3 vW, vN, vC; varying vec2 vU;
#ifdef AVANT
AVANT
#endif
void main(){
  vec3 objectNormal=normal, transformed=position; vC=vec3(1.); vU=uv;
  #ifdef USE_COLOR
    vC=color;
  #endif
  #ifdef USE_INSTANCING
    mat4 M=modelMatrix*instanceMatrix;
  #else
    mat4 M=modelMatrix;
  #endif
  vN=normalize(mat3(M)*objectNormal);
  vec3 transformedNormal=normalize(mat3(viewMatrix)*vN);
  vec4 worldPosition=M*vec4(transformed,1.), mvPosition=viewMatrix*worldPosition;
  vW=worldPosition.xyz; gl_Position=projectionMatrix*mvPosition;
  #include <shadowmap_vertex>
}`;
/// Une matière peinte par cette lumière. `teinte` : le corps d'une fonction GLSL qui rend la couleur finale à partir de c, N, W, ombre, V.
export function matiere(teinte, {uniforms={}, tete="", ...suite}={}) {
  return new T.ShaderMaterial({
    lights:true, vertexShader:SOMMET, ...suite,
    uniforms:{...T.UniformsUtils.clone(T.UniformsLib.lights), ...commun, ...uniforms},
    fragmentShader:`#include <common>\n#include <bsdfs>\n#include <lights_pars_begin>\n#include <shadowmap_pars_fragment>\n#include <shadowmask_pars_fragment>\nvarying vec3 vW, vN, vC; varying vec2 vU;\n${LUMIERE}\n${tete}
    void main(){ vec3 W=vW, c=vC, N=normalize(vN), V=normalize(cameraPosition-W); if(!gl_FrontFacing) N=-N; float ombre=getShadowMask(), alpha=1.; ${teinte} gl_FragColor=vec4(rendre(brume(c,W)),alpha); }`
  });
}
export const unie=(o={})=>matiere("c=eclairer(c,N,W,ombre,.18)+c*OR*.22*pow(1.-max(dot(N,V),0.),3.)*ombre;", {vertexColors:true, ...o});
