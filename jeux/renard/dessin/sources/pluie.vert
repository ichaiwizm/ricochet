#version 430
#include "lavis.glsl"
#include "averse.glsl"
uniform mat4 cadre;
uniform vec2 rendu, zCarte;
uniform float pas,t;
uniform bool perspective;
uniform sampler2D hauteurs, sommet;
uniform vec4 carte;
uniform ivec2 grille;
uniform bool toiture;
in vec4 source;
in vec4 pointBas;
flat out vec4 geste;
out vec3 monde;
out vec2 delta;

void filet(vec3 a,vec3 b,float largeur) {
    vec4 s=cadre*vec4(a,1.), q=cadre*vec4(b,1.);
    if(min(s.w,q.w)<.06 || min(s.z+s.w,q.z+q.w)<=.0) return;
    vec2 axe=(s.xy/s.w-q.xy/q.w)*rendu;
    vec2 n=vec2(-axe.y,axe.x)/max(.001,length(axe));
    vec4 c=mix(s,q,delta.y);
    c.xy+=n*delta.x*largeur*c.w/rendu;
    gl_Position=c;
    monde=mix(a,b,delta.y);
}
void main() {
    gl_Position=vec4(3.,3.,3.,1.);
    delta=vec2((gl_VertexID&1)==0?-1.:1., (gl_VertexID&2)==0?0.:1.);
    uint i=uint(gl_InstanceID);
    if(toiture) {
        vec4 a=cadre*vec4(source.xyz,1.);
        float pix=pas*(perspective?max(.01,a.w):1.);
        float hauteur=source.z-pointBas.z;
        if(hauteur<.01 || pix>.19) return;
        vec4 g=jpFilet(source.z,hauteur,pix,t,source.w);
        vec3 p=vec3(source.xy,g.x);
        if(pointBas.w<.19){
            // Le filet continu est fin, les perles y descendent.
            geste=vec4(2.,.57,source.w,.0);
            filet(pointBas.xyz,source.xyz,clamp(.0037/pix+.85,1.,4.));
        } else {
            geste=vec4(1.,g.w,source.w,.0);
            filet(p,p+vec3(0.,0.,g.y),g.z);
        }
        return;
    }
    vec2 cellule=vec2(ivec2(int(i)%grille.x,int(i)/grille.x));
    if(JPClimat==2){
        float taille=jpTirage(i*11u+19u);
        float vitesse=.48+.58*taille;
        float plafond=zCarte.x+4.;
        float duree=(1./zCarte.y+4.)/vitesse;
        vec4 r=jpNaissance(i,t,duree);
        vec2 uv=(cellule+r.xy)/vec2(grille);
        vec2 biais=vec2(sin(t*.79+33.*r.w),cos(t*.65+16.*r.w))*.21;
        uv+=(biais+vec2(.071,.034)*r.z)*carte.zw;
        if(min(uv.x,uv.y)<.0 || max(uv.x,uv.y)>1.) return;
        float dessus=textureLod(hauteurs,uv,0.).x;
        float toit=zCarte.x-dessus/zCarte.y;
        float hauteur=plafond-r.z*vitesse;
        if(dessus>=1. || hauteur<=toit || hauteur>toit+10.) return;
        monde=vec3(carte.xy+uv/carte.zw,hauteur);
        vec4 q=cadre*vec4(monde,1.);
        if(q.w<.14 || abs(q.x)>q.w*1.1 || abs(q.y)>q.w*1.1) return;
        float pix=pas*(perspective?q.w:1.);
        float loin=smoothstep(.002,.043,pix);
        if(jpTirage(i+617u)>.73-.54*loin) return;
        float rayon=clamp((.0028+.0051*taille)/pix+.61+.93*taille,1.,6.5);
        float poids=(.49+.44*taille)*(1.-smoothstep(6.7,10.,hauteur-toit))*smoothstep(.0,.092,hauteur-toit);
        delta.y=delta.y*2.-1.;
        geste=vec4(4.,poids,taille,r.w);
        q.xy+=delta*rayon*2.*q.w/rendu;
        gl_Position=q;
        return;
    }
    float duree=(1./zCarte.y+5.)/8.2+.65;
    vec4 r=jpNaissance(i,t,duree);
    vec2 uv=(cellule+r.xy)/vec2(grille);
    float z=textureLod(hauteurs,uv,0.).x;
    if(z>=1.) return;
    vec3 impact=vec3(carte.xy+uv/carte.zw,zCarte.x-z/zCarte.y);
    float h=z/zCarte.y+5.-r.z*8.2;
    vec3 p=impact+vec3(.37,-.16,1.)*max(0.,h);
    vec4 q=cadre*vec4(p,1.);
    if(q.w<.06 || abs(q.x)>q.w*1.35 || abs(q.y)>q.w*1.75) return;
    float pix=pas*(perspective?q.w:1.);
    float rang=jpTirage(i*11u+19u);
    if(h>=0.) {
        vec4 a=jpRideau(h,pix,r.z,r.w,rang);
        if(a.z<=.001) return;
        geste=vec4(0.,a.z,r.w,smoothstep(.013,.05,pix));
        filet(p,p+vec3(.37,-.16,1.)*a.x,a.y);
    } else {
        int mat=int(255.*textureLod(sommet,uv,0.).x+.5);
        bool eau=mat==8;
        if(!eau && mat!=0 && mat!=2 && mat!=1) return;
        float age=-h/(8.2*(eau?.61:.32));
        float proba=eau?mix(.83,.54,smoothstep(.011,.05,pix)):(mat==0?.53:.15);
        if(age>1. || rang>proba) return;
        float rayon=(eau?.24:.119)*(.78+.46*r.w);
        if(eau) rayon+=(.21+.46*r.w)*smoothstep(.014,.055,pix);
        float poids=(eau?.94:.68)*smoothstep(1.7,4.8,rayon/pix);
        if(poids<.015) return;
        delta.y=delta.y*2.-1.;
        geste=vec4(3.,poids,r.w,age);
        monde=impact+vec3(delta*rayon,.008+min(.009,pix*.22));
        gl_Position=cadre*vec4(monde,1.);
    }
}
