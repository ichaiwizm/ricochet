#version 450
#include "commun.glsl"
layout(binding=6) uniform sampler2D profondeur;
layout(location=0) flat in vec4 l;
layout(location=1) flat in vec3 teinte;
layout(location=2) in vec2 q;
layout(location=0) out vec4 sortie;
void main(){
    vec2 uv=gl_FragCoord.xy/vec2(textureSize(profondeur,0));
    float d=texture(profondeur,uv).x; float loin=d==1.?1e4:dot(monde(uv,d)-oeil.xyz,avant.xyz), z=dot(l.xyz-oeil.xyz,avant.xyz);
    float r=length(q); float k=pow(sat(1.-r),2.6);
    sortie=vec4(teinte*k*rebond.w*.16*smoothstep(-l.w*.6,l.w*.4,loin-z),0.);
}
