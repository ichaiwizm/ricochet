// Écrire les nuanceurs du navigateur (GLSL ES 3.00) depuis ceux de l'atelier (GLSL 4.30), sans les recopier.
// node dessin/nuanceurs.mjs lit dessin/sources et écrit scene/nuanceurs.js.
import {readFile, writeFile} from "node:fs/promises";
import {dirname, join} from "node:path";
import {fileURLToPath} from "node:url";

const ici=dirname(fileURLToPath(import.meta.url));
const source=nom=>readFile(join(ici, "sources", nom), "utf8");
const exiger=(texte, motif, par)=>{
  const r=texte.replace(motif, par);
  if(r===texte) throw Error("Passage introuvable dans une source du dessin : "+motif);
  return r;
};

const PRECISIONS=`#version 300 es
precision highp float;
precision highp int;
precision highp sampler2D;
precision highp sampler2DShadow;
precision highp usampler2D;
`;

// Les formes sont lues dans un seul tableau de sommets. La pose, le mobile et les os viennent de textures.
const POSES=`uniform sampler2D jpPoses;
uniform int premierePose;
mat3 tour;
vec4 pose;
int numero;
bool celeste;
void jpLirePose(int rang){
    ivec2 k=ivec2((rang%512)*2,rang/512);
    pose=texelFetch(jpPoses,k,0);
    vec4 q=texelFetch(jpPoses,k+ivec2(1,0),0);
    tour=mat3(q.x,q.y,0.,-q.y,q.x,0.,0.,0.,1.);
    numero=int(q.z);
    celeste=int(q.w)>=2;
}
`;
// Même calcul que jpDeplacer et jpNormaleMobile dans Encre.h.
const MOBILE=`uniform vec4 mobile[7];     // rigide avant, rigide après, puis la nage
vec3 jpAppliquer(int r,vec4 p){ return vec3(dot(mobile[r],p),dot(mobile[r+1],p),dot(mobile[r+2],p)); }
vec3 jpDeplacer(vec3 q){
    vec4 p=vec4(q,1.), nage=mobile[6];
    if(nage.x!=0.){
        p.xyz=jpAppliquer(0,p);
        float d=clamp((nage.w-p.x)*nage.y,0.,1.);
        p.y+=nage.x*d*d*sin(nage.z-6.28318530718*d);
    }
    return jpAppliquer(3,p);
}
vec3 jpNormaleMobile(vec3 q,vec3 v){
    vec4 p=vec4(q,1.), n=vec4(v,0.), nage=mobile[6];
    if(nage.x!=0.){
        p.xyz=jpAppliquer(0,p);
        n.xyz=jpAppliquer(0,n);
        float d=(nage.w-p.x)*nage.y;
        if(d>0. && d<=1.){
            float a=nage.z-6.28318530718*d;
            n.x+=n.y*nage.x*nage.y*d*(2.*sin(a)-6.28318530718*d*cos(a));
            if(dot(n.xyz,n.xyz)>0.) n.xyz=normalize(n.xyz);
        }
    }
    return jpAppliquer(3,n);
}
`;
const FORME=`layout(location=0) in vec3 jpPosition;
layout(location=1) in vec4 jpNormal;
layout(location=2) in vec4 jpCouleur;
layout(location=3) in vec4 jpMatiere;
vec3 position, normale;
vec4 couleur, encre;
${POSES}#ifdef MOBILE
${MOBILE}uniform ivec4 peau;         // nombre de sommets, premier, premier lien, premier os
uniform usampler2D jpLiens;
uniform sampler2D jpOs;
#endif
void jpLire(){
    jpLirePose(premierePose+gl_InstanceID);
    position=jpPosition; normale=jpNormal.xyz; couleur=jpCouleur; encre=jpMatiere;
#ifdef MOBILE
    int rang=gl_VertexID-peau.y;
    if(rang>=0 && rang<peau.x){
        int l=peau.z+rang;
        uvec2 lien=texelFetch(jpLiens,ivec2(l%4096,l/4096),0).xy;
        vec4 x=vec4(0.), y=vec4(0.), z=vec4(0.);
        for(int k=0;k<4;++k){
            uint poids=(lien.y>>uint(8*k))&255u;
            if(poids==0u) continue;
            int o=peau.w+int((lien.x>>uint(8*k))&255u);
            ivec2 q=ivec2((o%256)*3,o/256);
            float part=float(poids)/255.;
            x+=part*texelFetch(jpOs,q,0);
            y+=part*texelFetch(jpOs,q+ivec2(1,0),0);
            z+=part*texelFetch(jpOs,q+ivec2(2,0),0);
        }
        vec4 repos=vec4(position,1.);
        position=vec3(dot(x,repos),dot(y,repos),dot(z,repos));
        vec3 v=vec3(dot(x.xyz,normale),dot(y.xyz,normale),dot(z.xyz,normale));
        if(dot(v,v)>1.e-10) normale=normalize(v);
    }
    normale=jpNormaleMobile(position,normale);
    position=jpDeplacer(position);
#endif
}
`;
const TRAIT=`${POSES}#ifdef MOBILE
${MOBILE}#endif
uniform sampler2D jpTraits;
uniform int premierTrait, nombreTraits;
vec3 origine, fin;
vec2 mine;
void jpLire(){
    jpLirePose(premierePose+gl_InstanceID/nombreTraits);
    int k=premierTrait+gl_InstanceID%nombreTraits;
    ivec2 q=ivec2((k%2048)*2,k/2048);
    vec4 a=texelFetch(jpTraits,q,0), b=texelFetch(jpTraits,q+ivec2(1,0),0);
    origine=a.xyz; fin=b.xyz; mine=vec2(a.w,b.w);
#ifdef MOBILE
    origine=jpDeplacer(origine); fin=jpDeplacer(fin);
#endif
}
`;
// Deux cartes au lieu d'une, comme dans l'application : ce qui ne bouge jamais, puis ce qui bouge.
const SOLEIL=`uniform sampler2DShadow soleil, ombreMobile;
vec3 jpEcart=vec3(0.);
float jpSoleil(vec3 q){ return min(texture(soleil,q),texture(ombreMobile,q+jpEcart)); }
`;
const HAUTEURS=`uniform sampler2D hauteurs, toitMobile;
float jpDessus(vec2 q){ return min(textureLod(hauteurs,q,0.).x,textureLod(toitMobile,q,0.).x); }
vec4 jpQuatre(vec2 uv){
    ivec2 cote=textureSize(hauteurs,0), autre=textureSize(toitMobile,0), q=ivec2(floor(uv*vec2(cote)-.5));
    const ivec2 coins[4]=ivec2[](ivec2(0,1),ivec2(1,1),ivec2(1,0),ivec2(0,0));
    vec4 r;
    for(int k=0;k<4;++k){
        ivec2 t=clamp(q+coins[k],ivec2(0),cote-1);
        r[k]=min(texelFetch(hauteurs,t,0).x,texelFetch(toitMobile,ivec2((vec2(t)+.5)/vec2(cote)*vec2(autre)),0).x);
    }
    return r;
}
`;
const CIEL=`struct JPHeure { vec4 astre,bord,ombre,brume,papier; };
uniform JPHeure heure;
uniform sampler2D atlasCiel;
vec3 cmCiel(vec3 d,float t,sampler2D carte){ return vec3(0.); }
`;
const SOMMETS={vitre:"eau", miroir:"forme", pieds:"dessin"};

function retirer(texte, noms) {
  // Une déclaration que le préambule fournit déjà quitte la source, seule ou dans une liste.
  return texte.replace(/^(\s*(?:uniform|in)\s+\w+\s+)([^;]+);/gm, (tout, debut, liste)=>{
    const gardes=liste.split(",").map(n=>n.trim()).filter(n=>!noms.includes(n));
    return gardes.length===liste.split(",").length ? tout : gardes.length ? debut+gardes.join(", ")+";" : "";
  });
}
async function deplier(texte) {
  const lignes=[];
  for(const l of texte.split("\n")) {
    const inclus=/^#include "(.+)"/.exec(l);
    lignes.push(inclus ? await source(inclus[1]) : l);
  }
  return lignes.join("\n");
}
async function sommet(nom) {
  const base=SOMMETS[nom]??nom;
  let t=(await source(base+".vert")).replace(/^#version.*\n/, "");
  let avant="";
  if(["forme", "eau", "carte"].includes(base)) {
    avant=FORME;
    t=retirer(t, ["tour", "pose", "numero", "celeste", "position", "normale", "couleur", "encre"]);
  }
  if(base==="trait") {
    avant=TRAIT;
    t=retirer(t, ["tour", "pose", "origine", "fin", "mine"]);
  }
  if(avant) t=exiger(t, "void main(){", "void main(){\n    jpLire();");
  if(base==="halo") {
    // Une lanterne jusqu'à cinq mètres du sol s'y reflète deux fois plus bas qu'elle. Le cadre descend jusque-là, sans passer derrière l'œil.
    t=exiger(t, "vec3(0.,0.,6.),1.);", "vec3(0.,0.,10.),1.);");
    t=exiger(t, "if(q.w<.04) return;", "if(q.w<.3) { if(p.w<.31) return; q=mix(p,q,(p.w-.3)/(p.w-q.w)); }");
  }
  if(base==="pluie") {
    // Une averse qui finit perd ses gouttes une à une, les toits plus tard que le ciel.
    t=exiger(t, "uniform bool toiture;", "uniform bool toiture;\nuniform float averse;");
    t=exiger(t, "    if(toiture) {", "    if(jpTirage(i*7u+911u)>=averse) return;\n    if(toiture) {");
  }
  if(base==="eau") t="invariant gl_Position;\n"+t;
  if(base==="carte") {
    t='#include "lavis.glsl"\nuniform float t;\n'+t;
    t=exiger(t, /(vec3 p=.*;)/, "$1\n    p=jpVent(p,encre.y,t);");
  }
  if(/\bhauteurs\b/.test(t)) { t=retirer(t, ["hauteurs"]); avant+=HAUTEURS; }
  return PRECISIONS+"//CONSTANTES\n"+avant+hauteurs(await deplier(t));
}
const hauteurs=t=>t.replace(/texture(?:Lod)?\(hauteurs,([\w.]+)(?:,0\.)?\)\.[xr]/g, "jpDessus($1)")
  .replace(/textureGather\(hauteurs,/g, "jpQuatre(");
async function fragment(nom) {
  let t=(await source(nom+".frag")).replace(/^#version.*\n/, ""), avant="";
  if(["dessin", "eau", "vitre", "halo", "miroir"].includes(nom)) avant+=CIEL;
  if(/\bsoleil;/.test(t)) {
    t=retirer(t, ["soleil"]).replaceAll("texture(soleil,", "jpSoleil(");
    avant+=SOLEIL;
  }
  if(nom==="dessin") {
    // La carte des mobiles est plus grosse : elle s'écarte davantage de la surface.
    t=exiger(t, /(    float z=\(zCarte\.x-x\.z.*;\n)/, `$1    float grain=1./(float(textureSize(ombreMobile,0).x)*ombres.z);
    vec3 y=p+n*(.94*grain+.0015);
    jpEcart=vec3((y.xy-JSoleil.xy*y.z-ombres.xy)*ombres.zw-uv,(zCarte.x-y.z-grain*.65)*zCarte.y-z);
`);
    // L'ombre de contact garde la même largeur à l'œil quand le calcul rapetisse.
    t=exiger(t, "clamp(.092/max(pix,.0001),2.,24.)", "clamp(.092/max(pix,.0001),2.,clamp(24.*float(taille.y)/1750.,4.,24.))");
    t=exiger(t, "    return 1.-s;", "    jpEcart=vec3(0.);\n    return 1.-s;");
  }
  if(/\bhauteurs\b/.test(t)) { t=retirer(t, ["hauteurs"]); avant+=HAUTEURS; }
  t=hauteurs(await deplier(t));
  if(/textureGather|textureQuery|image2D|gl_ClipDistance/.test(t)) throw Error("Fonction absente du navigateur dans "+nom+".frag");
  return PRECISIONS+"//CONSTANTES\n"+avant+t;
}

const sortie={};
for(const nom of ["forme", "miroir", "eau", "vitre", "dessin", "pieds", "trait", "halo", "rayon", "pluie"])
  sortie[nom]={sommet:await sommet(nom), fragment:await fragment(nom)};
const rien=PRECISIONS+"void main(){}\n";
sortie.carte={sommet:await sommet("carte"), fragment:rien};
sortie.fond={sommet:sortie.eau.sommet, fragment:rien};
sortie.tirage={
  sommet:PRECISIONS+"void main(){ gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0.,1.); }\n",
  fragment:PRECISIONS+`uniform sampler2D couleur;
uniform vec2 pixels;
out vec4 sortie;
void main(){ sortie=vec4(texture(couleur,gl_FragCoord.xy/pixels).rgb,1.); }
`};
await writeFile(join(ici, "../scene/nuanceurs.js"),
  "// Écrit par dessin/nuanceurs.mjs. Ne pas corriger ici.\nexport default "+JSON.stringify(sortie, null, 1)+";\n");
console.log(Object.keys(sortie).length+" nuanceurs écrits");
