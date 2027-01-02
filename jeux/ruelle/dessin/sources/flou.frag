#version 450
#include "commun.glsl"
layout(binding=6) uniform sampler2D profondeur;
layout(binding=8) uniform sampler2D creuxBrut;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 creux;
void main(){
    vec2 e=1./vec2(textureSize(creuxBrut,0));
    float z=1./(1.-texture(profondeur,uv).x+1e-7); vec4 s=vec4(0.); float w=0.;
    for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){
        vec2 o=uv+e*vec2(i,j);
        float y=1./(1.-texture(profondeur,o).x+1e-7);
        float k=exp(-60.*abs(y-z)/z)+1e-4;
        s+=k*texture(creuxBrut,o); w+=k;
    }
    creux=s/w;
}
