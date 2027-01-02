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

// Les formes sont lues dans un seul tableau de sommets. La pose et le mobile viennent de textures.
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
${MOBILE}#endif
void jpLire(){
    jpLirePose(premierePose+gl_InstanceID);
    position=jpPosition; normale=jpNormal.xyz; couleur=jpCouleur; encre=jpMatiere;
#ifdef MOBILE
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
// L'heure de la ville et l'atlas de son ciel. Ailleurs cmCiel reste vide, ce qui raccourcit la compilation.
const CIEL=`struct JPHeure { vec4 astre,bord,ombre,brume,papier; };
uniform JPHeure heure;
uniform sampler2D atlasCiel;
#if CIEL
#include "ciel.glsl"
#else
vec3 cmCiel(vec3 d,float t,sampler2D carte){ return vec3(0.); }
#endif
`;
// La ville s'arrête net au bord de sa dalle. Ce qui bouge et la dépasse s'y coupe.
const COUPE_SOMMET=`#if defined(MOBILE) && CIEL
out vec2 jpPlan;
#define COUPER(q) jpPlan=celeste?vec2(0.):q.xy;
#else
#define COUPER(q)
#endif
`;
const COUPE_FRAGMENT=`#if defined(MOBILE) && CIEL
in vec2 jpPlan;
uniform float decoupe;
#define COUPER if(max(abs(jpPlan.x),abs(jpPlan.y))>decoupe) discard;
#else
#define COUPER
#endif
`;
const COUPES=["forme", "eau", "vitre", "miroir", "trait"];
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
  if(avant) {
    avant+=COUPE_SOMMET;
    const fin=t.lastIndexOf("}");
    t=t.slice(0, fin)+"    COUPER("+(base==="trait" ? "(debut?a:b)" : "p")+")\n"+t.slice(fin);
  }
  if(base==="halo") {
    // Une lampe sortie de la dalle s'éteint avec ce qui la porte.
    avant="uniform float decoupe;\n";
    t=exiger(t, "    vec3 foyer=", "    if(abs(lanterne.w)<.001 || effet==0 && max(abs(lanterne.x),abs(lanterne.y))>decoupe) { gl_Position=vec4(2.,2.,2.,1.); return; }\n    vec3 foyer=");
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
  // Le ciel de la ville ralentit le temps au passage de la comète : il suit son heure propre, comme dans l'application.
  t=t.replace(/cmCiel\((.*),t,atlasCiel\)/g, "cmCiel($1,heure.papier.w,atlasCiel)");
  // La comète de la maquette vient du papier et y retourne, à l'heure du ciel. Le dessin n'en refait pas un second fondu.
  if(nom==="dessin") t=exiger(exiger(t, /\n *float phase=fract\(t\/180\.\)\*180\.;/, ""), /\n *float presence=[^\n]*\n( *)eclat=[^\n]*presence\);/, "\n$1eclat=c.rgb;");
  // Le lac garde son ciel ouvert tant que la vue est au-dessus de la maquette, et le ciel de nuit s'éclaire vers le bas.
  if(nom==="eau") {
    t=exiger(t, "if(!perspective){", "if(part<.995){").replaceAll("if(!perspective){", "if(part<.995){");
    t=exiger(t, "retour=normalize(vec3(.604", "retour=mix(normalize(vec3(.604"); t=exiger(t, "*(q.y-.195)));", "*(q.y-.195))),retour,part);");
  }
  if(nom==="dessin") t=exiger(t, "-oeil),uv,pas,t,", "-oeil),vec2(uv.x,1.-uv.y),pas,t,");
  if(nom==="forme") {
    t=exiger(t, "fract(t/180.)*180.", "heure.papier.w");
    t=exiger(t, "if(phase<=57. || phase>=154.) discard;", "if(phase<=57. || phase>=154.) discard;\n        teinte.rgb=mix(heure.papier.rgb,min(teinte.rgb*1.117,1.),smoothstep(57.,80.,phase)-smoothstep(139.,154.,phase));");
    t=exiger(t, "void main(){", "void main(){\n    vec4 teinte=c;");
    t=exiger(t, "vec4(c.rgb,", "vec4(teinte.rgb,");
    avant+="struct JPHeure { vec4 astre,bord,ombre,brume,papier; };\nuniform JPHeure heure;\n"; }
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
  if(COUPES.includes(nom)) { avant+=COUPE_FRAGMENT; t=exiger(t, "void main(){", "void main(){\n    COUPER"); }
  if(/\bhauteurs\b/.test(t)) { t=retirer(t, ["hauteurs"]); avant+=HAUTEURS; }
  t=hauteurs(await deplier(t));
  if(/textureGather|textureQuery|image2D|gl_ClipDistance/.test(t)) throw Error("Fonction absente du navigateur dans "+nom+".frag");
  return PRECISIONS+"//CONSTANTES\n"+await deplier(avant)+t;
}

const sortie={};
for(const nom of ["forme", "miroir", "eau", "vitre", "dessin", "pieds", "trait", "halo", "rayon", "pluie"])
  sortie[nom]={sommet:await sommet(nom), fragment:await fragment(nom)};
const rien=PRECISIONS+"void main(){}\n";
const coupe=PRECISIONS+"//CONSTANTES\n"+COUPE_FRAGMENT+"void main(){ COUPER }\n";
sortie.carte={sommet:await sommet("carte"), fragment:coupe};
sortie.fond={sommet:sortie.eau.sommet, fragment:coupe};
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
