#version 450
// L'image se souvient de la précédente : chaque instant vise un peu à côté du dernier, et la moyenne montre ce qui est plus fin qu'un point.
#include "commun.glsl"
layout(binding=0) uniform sampler2D image;
layout(binding=1) uniform sampler2D memoire;
layout(binding=6) uniform sampler2D profondeur;
layout(binding=7) uniform sampler2D chemins;   // mètres parcourus par chaque point depuis l'image précédente, et 1 s'il bouge de lui-même
uniform mat4 hier;       // monde vers l'image précédente
uniform vec4 pas;        // xy : décalage de cet instant en points, z : part gardée de la mémoire
layout(location=0) out vec4 sortie;   // la couleur, puis la distance à l'œil de ce qui bouge, 0 pour le décor
vec3 serrer(vec3 c){return c/(1.+max(c.r,max(c.g,c.b)));}
vec3 rouvrir(vec3 c){return c/max(1e-3,1.-max(c.r,max(c.g,c.b)));}
vec3 relire(vec2 uv,vec2 taille){   // Catmull-Rom en cinq lectures : la mémoire ne se floute pas à force d'être relue
    vec2 p=uv*taille, c=floor(p-.5)+.5, f=p-c;
    vec2 a=f*(-.5+f*(1.-.5*f)), b=1.+f*f*(-2.5+1.5*f), d=f*(.5+f*(2.-1.5*f)), e=f*f*(-.5+.5*f), m=b+d;
    vec2 u0=(c-1.)/taille, u1=(c+d/m)/taille, u2=(c+2.)/taille;
    vec3 s=textureLod(memoire,u1,0.).rgb*m.x*m.y+textureLod(memoire,vec2(u1.x,u0.y),0.).rgb*m.x*a.y+textureLod(memoire,vec2(u0.x,u1.y),0.).rgb*a.x*m.y
          +textureLod(memoire,vec2(u2.x,u1.y),0.).rgb*e.x*m.y+textureLod(memoire,vec2(u1.x,u2.y),0.).rgb*m.x*e.y;
    float w=m.x*m.y+m.x*a.y+a.x*m.y+e.x*m.y+m.x*e.y;
    return max(s/w,0.);
}
void main(){
    ivec2 q=ivec2(gl_FragCoord.xy), bord=textureSize(image,0)-1; vec2 taille=vec2(bord+1);
    vec3 s=vec3(0.), m1=vec3(0.), m2=vec3(0.); float w=0., d=2.; ivec2 pres=q;
    for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
        ivec2 r=clamp(q+ivec2(i,j),ivec2(0),bord);
        vec3 c=serrer(max(texelFetch(image,r,0).rgb,0.)); vec2 e=vec2(i,j)-pas.xy;
        float k=exp(-2.2*dot(e,e)), z=texelFetch(profondeur,r,0).x;
        s+=c*k; w+=k; m1+=c; m2+=c*c;
        if(z<d){d=z;pres=r;}
    }
    s/=w; m1/=9.; m2=sqrt(max(m2/9.-m1*m1,0.));
    // Où était ce point ? On suit ce qui est le plus proche autour, pour que les bords restent entiers.
    vec2 ici=(vec2(pres)+.5)/taille; vec3 x=monde(ici,d); vec4 chemin=texelFetch(chemins,pres,0), a=hier*vec4(x-chemin.xyz,1.);
    vec2 uv=gl_FragCoord.xy/taille+(a.xy/a.w*.5+.5)-(ici-pas.xy/taille);
    float garde=pas.z*(a.w>0.&&all(greaterThan(uv,vec2(0.)))&&all(lessThan(uv,vec2(1.)))?1.:0.);
    if(garde>0.){
        // Un corps est passé par là, ou en est parti : la mémoire parle d'autre chose, on l'oublie.
        float tenu=texelFetch(memoire,ivec2(uv*taille),0).a;
        if(chemin.w>.5?abs(tenu-a.w)>.08:tenu>0.) garde=0.;
    }
    if(garde>0.){
        // Ce que la mémoire dit d'impossible ici est ramené à ce que l'on voit : rien ne traîne derrière ce qui bouge.
        vec3 h=serrer(relire(uv,taille))-m1, t=abs(h)/max(m2*1.5,vec3(1e-4));
        h=m1+h/max(1.,max(t.x,max(t.y,t.z)));
        s=mix(s,h,garde);
    }
    sortie=vec4(rouvrir(s),chemin.w>.5?dot(x-oeil.xyz,avant.xyz):0.);
}
