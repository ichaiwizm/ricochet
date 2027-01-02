#version 450
#include "commun.glsl"
#include "matiere.glsl"
layout(location=0) in vec3 p;
layout(location=1) in vec3 n;
layout(location=2) in vec4 c;
layout(location=3) flat in vec4 e;
layout(location=4) in vec2 q;
layout(location=5) flat in vec4 m;
layout(location=6) in vec4 mouvement;
layout(location=0) out vec4 peinture;  // couleur sRGB, nature
layout(location=1) out vec4 volume;    // normale, trait, pièce
layout(location=2) out vec4 etat;      // jour reçu, mat, normale lisse (pour le trait)
layout(location=3) out vec4 chemin;    // ce que le point a parcouru depuis l'image précédente, et 1 s'il bouge
// Un feuillage vu de loin se peint en pans : chaque touche a sa pente et son ton. Rien n'est à fournir, la touche tient à l'arbre.
vec3 touche(vec3 x,out float ton){
    vec3 i=floor(x),f=fract(x),g=vec3(0.); float pres=9.; ton=0.;
    for(int a=-1;a<2;a++)for(int b=-1;b<2;b++)for(int d=-1;d<2;d++){
        vec3 o=vec3(float(a),float(b),float(d)),k=i+o;
        vec3 h=vec3(hash3(k),hash3(k+17.3),hash3(k+41.7)), r=o+h-f; r.z*=1.5;   // plus large que haute : le geste du pinceau
        float l=dot(r,r);
        if(l<pres){pres=l;g=vec3(hash3(k+5.1),hash3(k+29.9),hash3(k+63.2))-.5;ton=hash3(k+83.4);}
    }
    return g;
}
void main(){
    vec3 col=c.rgb, u=normalize(n);
    vec3 v=normalize(oeil.xyz-p);
    vec3 lisse=u;
    if(m.x>=0.){
        vec4 t=lire(m,q);
        if(t.a<.5) discard;
        col=min(vec3(1.),t.rgb*c.rgb*2.);
        if(m.z>0.){
            // Repère de l'image, tiré de la façon dont elle est posée : aucun vecteur à fournir.
            vec3 dx=dFdx(p),dy=dFdy(p); vec2 a=dFdx(q),b=dFdy(q);
            float k=a.x*b.y-a.y*b.x;
            if(abs(k)>1e-14){
                vec3 tu=(dx*b.y-dy*a.y)/k, tv=(dy*a.x-dx*b.x)/k;
                tu=normalize(tu-u*dot(tu,u)); tv=normalize(tv-u*dot(tv,u));
                vec2 h=pente(m,q);
                u=normalize(u-h.x*tu-h.y*tv);
            }
        }
    }
    if(e.x==5. && m.x<0.){
        float loin=smoothstep(12.,60.,distance(oeil.xyz,p));
        if(loin>0.){
            float t1,t2; vec3 x=p+.35*vec3(bruit(p*1.7),bruit(p*1.7+9.),bruit(p*1.7+21.));
            vec3 g=touche(x*.62,t1)*1.45+touche(x*1.55+7.,t2)*.55;
            u=normalize(u+loin*g);
            float h=t1*.7+t2*.3-.5;
            col*=mix(vec3(1.),vec3(.80,.98,1.12),loin)*(1.+loin*h*vec3(.75,.60,.35));                    // les tons clairs tirent au jaune, les sombres au bleu
        }
    }
    // Tout près, l'image peinte s'arrête : un grain fin prend la suite, dans la même matière.
    float maille=length(dFdx(p))+length(dFdy(p));
    if(m.x>=0. && (m.w>.8 || e.x==16.) && maille<.0045 && e.x!=5. && e.x!=4.){
        float k=1.-smoothstep(.0012,.0045,maille);
        vec3 g=mat3(.36,.48,-.80,-.80,.60,0.,.48,.64,.60)*p+.012*vec3(bruit(p*41.),bruit(p*41.+9.),bruit(p*41.+17.));  // de biais : jamais de trame sur un mur droit
        float g1=bruit(g*210.)-.5, g2=bruit(g*640.+7.)-.5;
        col*=1.+k*(.085*g1+.07*g2);
        if(e.x!=16.) u=normalize(u+k*.16*(vec3(bruit(g*330.+3.),bruit(g*330.+11.),bruit(g*330.+23.))-.5));          // jamais sur un personnage : ses deux tons se touchent d'un trait net
    }
    if(e.x==5.?!gl_FrontFacing:(e.x==4. && dot(lisse,v)<0.)){u=-u;lisse=-lisse;}  // une feuille mêle la normale du buisson : seul son sens dit son dos
    chemin=mouvement;
    peinture=vec4(col,e.x/255.);
    volume=vec4(octa(u),e.z,e.w);
    etat=vec4(c.a,m.x>=0.?m.w:1.,octa(lisse));
}
