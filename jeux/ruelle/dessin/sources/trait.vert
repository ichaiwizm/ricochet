#version 450
// Fils, cordes, haubans : jamais plus fins qu'un point, leur force baisse à la place.
#include "commun.glsl"
#ifdef VULKAN
#define gl_VertexID gl_VertexIndex
#endif
layout(location=0) in vec4 debut;   // xyz, largeur
layout(location=1) in vec4 fin;
layout(location=0) out float travers;
layout(location=1) out float force;
layout(location=2) out vec3 p;
void main(){
    vec4 a=cadre*vec4(debut.xyz,1.), b=cadre*vec4(fin.xyz,1.);
    bool premier=gl_VertexID<2; float cote=(gl_VertexID&1)==0?-1.:1.;
    if(min(a.w,b.w)<.05){gl_Position=vec4(2.,2.,2.,1.);travers=0.;force=0.;p=vec3(0.);return;}
    vec2 e=rendu.xy, u=(b.xy/b.w-a.xy/a.w)*e; u/=max(length(u),1e-4);
    vec4 s=premier?a:b; p=premier?debut.xyz:fin.xyz;
    float large=debut.w/(avant.w*s.w), vu=max(large,1.15*rendu.w);
    force=min(1.,mix(1.,large/vu,.45)); travers=cote*(vu*.5+1.)/(vu*.5);
    s.xy+=vec2(-u.y,u.x)*cote*(vu*.5+1.)*2./e*s.w; s.z-=.00002*s.w; gl_Position=s;
}
