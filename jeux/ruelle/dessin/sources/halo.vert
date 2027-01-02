#version 450
// L'air autour d'une lampe : une boule de brume éclairée, coupée par ce qui est devant.
#include "commun.glsl"
#ifdef VULKAN
#define gl_VertexID gl_VertexIndex
#define gl_InstanceID gl_InstanceIndex
#endif
layout(std140,binding=1) uniform Lampes { vec4 lampe[24]; vec4 lueur[24]; vec4 combien; };
layout(location=0) flat out vec4 l;
layout(location=1) flat out vec3 teinte;
layout(location=2) out vec2 q;
void main(){
    l=lampe[gl_InstanceID]; teinte=lueur[gl_InstanceID].rgb; l.w=min(l.w*lueur[gl_InstanceID].w,1.8);
    q=vec2(float(gl_VertexID&1),float(gl_VertexID>>1))*2.-1.;
    vec4 a=cadre*vec4(l.xyz,1.);
    if(a.w<.1||l.w<=0.){gl_Position=vec4(2.,2.,2.,1.);return;}
    float r=l.w/(avant.w*rendu.y*a.w)*2.; a.xy+=q*r*vec2(1./oeil.w,1.)*a.w; a.z=0.; gl_Position=a;
}
