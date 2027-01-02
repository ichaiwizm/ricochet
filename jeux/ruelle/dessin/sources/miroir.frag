#version 450
// Le monde retourné sous la mer, simplifié.
#include "commun.glsl"
#include "lumiere.glsl"
layout(binding=0) uniform sampler2DArray livre0;
layout(binding=1) uniform sampler2DArray livre1;
layout(binding=2) uniform sampler2DArray livre2;
layout(location=0) in vec3 p;
layout(location=1) in vec3 n;
layout(location=2) in vec4 c;
layout(location=3) flat in vec4 e;
layout(location=4) in vec2 q;
layout(location=5) flat in vec4 m;
layout(location=0) out vec4 sortie;
void main(){
    if(p.z<-.02) discard;
    vec3 col=c.rgb;
    if(m.x>=0.){
        vec4 t=m.x<.5?texture(livre0,vec3(q,m.y),2.):(m.x<1.5?texture(livre1,vec3(q,m.y),2.):texture(livre2,vec3(q,m.y),2.));
        if(t.a<.5) discard; col=min(vec3(1.),t.rgb*c.rgb*2.);
    }
    col=lineaire(col); vec3 u=normalize(n);
    vec3 k=col*(jour(p,u)*(.35+.65*c.a)+astre.rgb*sat(dot(u,soleil.xyz))*portee(p,u));
    if(e.x==10.&&lum(col)<.12) k+=allumee(p)*1.5;      // les fenêtres du bourg tremblent dans l'eau
    if(e.x==10.) k+=col*vec3(1.,.6,.24)*(.5+3.*rebond.w);
    sortie=vec4(air(k,p),1.);
}
