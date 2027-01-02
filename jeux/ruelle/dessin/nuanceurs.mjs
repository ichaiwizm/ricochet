// Écrire les nuanceurs du navigateur (GLSL ES 3.00) depuis ceux de l'application (GLSL 4.50), sans les recopier.
// node dessin/nuanceurs.mjs lit dessin/sources et écrit scene/nuanceurs.js.
import {readFile, writeFile} from "node:fs/promises";
import {dirname, join} from "node:path";
import {fileURLToPath} from "node:url";
const ici=dirname(fileURLToPath(import.meta.url)), source=nom=>readFile(join(ici, "sources", nom), "utf8");

const ENTETE=`#version 300 es
precision highp float;
precision highp int;
precision highp sampler2D;
precision highp sampler3D;
precision highp sampler2DArray;
precision highp sampler2DShadow;
precision highp usampler2D;
`;
// Les points sont serrés sur vingt octets. Les places, les liens et les os viennent de textures.
const FORME=`layout(location=0) in vec3 jpPoint;
layout(location=1) in vec2 jpNormale;
layout(location=2) in vec4 jpCouleur;
layout(location=3) in vec4 jpEncre;
layout(location=4) in vec2 jpUv;
uniform vec4 cadrage[3];      // origine puis étendue de la forme et de son image
uniform vec4 matiere;
uniform ivec4 genre;          // 0 posé, 1 en route, 2 vivant ; premier sommet, premier lien, premier os
uniform int premierePose;
uniform vec4 route[4];
uniform sampler2D jpPoses;
vec3 position, normale, ancien;
vec4 couleur, encreForme, place, tour, placeAvant, tourAvant;
vec2 uv;
#ifdef VIVANT
uniform usampler2D jpLiens;
uniform sampler2D jpOs, jpOsAvant;
vec3 jpPorter(sampler2D os,ivec4 o,vec4 p,vec4 q){
    vec3 s=vec3(0.);
    for(int k=0;k<4;k++){
        if(p[k]<=0.) continue;
        ivec2 a=ivec2((o[k]%256)*3,o[k]/256);
        s+=p[k]*vec3(dot(texelFetch(os,a,0),q),dot(texelFetch(os,a+ivec2(1,0),0),q),dot(texelFetch(os,a+ivec2(2,0),0),q));
    }
    return s;
}
#endif
void jpLire(){
    position=cadrage[0].xyz+vec3(cadrage[0].w,cadrage[1].xy)*jpPoint;
    uv=cadrage[1].zw+cadrage[2].xy*jpUv;
    vec2 a=jpNormale*(255./254.)*2.-1.; normale=vec3(a,1.-abs(a.x)-abs(a.y));
    float b=max(-normale.z,0.); normale.x+=normale.x<0.?b:-b; normale.y+=normale.y<0.?b:-b; normale=normalize(normale);
    couleur=jpCouleur; encreForme=jpEncre;
    ivec2 k=ivec2(((premierePose+gl_InstanceID)%512)*2,(premierePose+gl_InstanceID)/512);
    place=texelFetch(jpPoses,k,0); tour=texelFetch(jpPoses,k+ivec2(1,0),0);
    placeAvant=place; tourAvant=tour; ancien=position;
    if(genre.x==1){ place=route[0]; tour=route[1]; placeAvant=route[2]; tourAvant=route[3]; }
#ifdef VIVANT
    if(genre.x==2){
        int l=(genre.z+gl_VertexID-genre.y)*2; ivec2 ou=ivec2(l%2048,l/2048);
        ivec4 o=ivec4(texelFetch(jpLiens,ou,0))+genre.w; vec4 p=vec4(texelFetch(jpLiens,ou+ivec2(1,0),0))/255.;
        vec4 repos=vec4(position,1.);
        position=jpPorter(jpOs,o,p,repos); ancien=jpPorter(jpOsAvant,o,p,repos);
        normale=normalize(jpPorter(jpOs,o,p,vec4(normale,0.)));
    }
#endif
}
`;
const ATTRIBUTS=/^layout\(location=\d+\) in \w+ (position|normale|couleur|encreForme|uv|place|tour|matiere|ancien|placeAvant|tourAvant);.*\n/gm;
const attaches={};                       // à quelle place chaque image se lit, comme dans l'application
async function deplier(texte) {
  const l=[];
  for(const x of texte.split("\n")) { const i=/^#include "(.+)"/.exec(x); l.push(i ? await source(i[1]) : x); }
  return l.join("\n");
}
function adapter(t, nom) {
  for(const m of t.matchAll(/layout\(binding=(\d+)\) uniform sampler\w+ (\w+)/g)) (attaches[nom]??={})[m[2]]=Number(m[1]);
  return t.replace(/^#version.*\n/m, "").replace(/#ifdef VULKAN[\s\S]*?#endif\n/g, "")
    .replace(/layout\(std140,binding=\d+\)/g, "layout(std140)").replace(/layout\(binding=\d+\) /g, "").replace(/layout\(location=\d+\) uniform/g, "uniform");
}
/// Les deux étages se parlent par le nom : celui du second est donné au premier.
function accorder(s, f, nom) {
  const lus=new Map([...f.matchAll(/^layout\(location=(\d+)\) (?:flat )?in \w+ (\w+);/gm)].map(m=>[m[1], m[2]]));
  const i=Math.max(s.lastIndexOf("layout(location=0) out"), s.lastIndexOf("layout(location=0) flat out")), tete=s.slice(0, i); let corps=s.slice(i);
  for(const m of [...corps.matchAll(/^layout\(location=(\d+)\) (?:flat )?out \w+ (\w+);/gm)]) {
    const voulu=lus.get(m[1]); if(voulu && voulu!==m[2]) corps=corps.replace(new RegExp("(?<!\\.)\\b"+m[2]+"\\b", "g"), voulu);
  }
  corps=corps.replace(/^layout\(location=\d+\) ((?:flat )?out)/gm, "$1");
  f=f.replace(/^layout\(location=\d+\) ((?:flat )?in)/gm, "$1");
  return [tete+corps, f];
}
const PAIRES={forme:["forme","forme"], carte:["carte","carte"], miroir:["miroir","miroir"], eau:["forme","eau"], vitre:["forme","vitre"], trait:["trait","trait"], halo:["halo","halo"],
  occlusion:["ecran","occlusion"], flou:["ecran","flou"], dessin:["ecran","dessin"], tenir:["ecran","tenir"], lueur:["ecran","lueur"], final:["ecran","final"]};
const sortie={};
for(const [nom,[a,b]] of Object.entries(PAIRES)) {
  let s=await source(a+".vert"); const pose=ATTRIBUTS.test(s) && a!=="trait"; ATTRIBUTS.lastIndex=0;
  if(pose) { s=s.replace(ATTRIBUTS, ""); s=s.replace("void main(){", "void main(){\n    jpLire();"); }
  s=adapter(await deplier(s), nom); let f=adapter(await deplier(await source(b+".frag")), nom);
  [s, f]=accorder(s, f, nom);
  sortie[nom]={sommet:ENTETE+"//CHOIX\n"+(pose ? FORME : "")+s, fragment:ENTETE+"//CHOIX\n"+f, attaches:attaches[nom]??{}};
}
await writeFile(join(ici, "../scene/nuanceurs.js"), "// Écrit par dessin/nuanceurs.mjs. Ne pas corriger ici.\nexport default "+JSON.stringify(sortie, null, 1)+";\n");
console.log(Object.keys(sortie).length+" nuanceurs écrits");
