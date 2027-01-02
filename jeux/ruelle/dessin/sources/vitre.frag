#version 450
// Verre : le ciel dessus, la pièce derrière. Une vitre ancienne ondule un peu.
#include "commun.glsl"
#include "lumiere.glsl"
layout(location=0) in vec3 p;
layout(location=1) in vec3 n;
layout(location=2) in vec4 c;
layout(location=3) flat in vec4 e;
layout(location=0) out vec4 sortie;
void main(){
    vec3 u=normalize(n), v=normalize(oeil.xyz-p); if(dot(u,v)<0.) u=-u;
    u=normalize(u+.018*vec3(sin(p.z*7.+e.w*40.),sin(p.x*5.+p.y*6.),sin(p.x*4.+p.z*5.+e.w*9.)));
    float fr=.06+.94*pow(1.-sat(dot(u,v)),4.);
    vec3 r=reflect(-v,u); r.z=abs(r.z)*.8+.06;
    vec3 ref=leCiel(normalize(r))*.8+jour(p,u)*.05;
    float s=portee(p,u);
    vec3 teint=lineaire(c.rgb)*(jour(p,u)*.5+astre.rgb*sat(dot(u,soleil.xyz))*s*.25);
    float a=sat(fr*.85+.16);
    vec3 vu=mix(teint,ref,sat(fr+.15));
    vec3 feu=c.a<.5?allumee(p):vec3(0.);                      // une fenêtre, pas un verre à boire ni un carillon
    vu+=feu*.80; a=max(a,min(.86,lum(feu)*1.7));
    sortie=vec4(air(vu,p),a);
}
