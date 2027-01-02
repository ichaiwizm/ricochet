#version 450
// Ce qui dépasse le blanc bave un peu. Deux passages, un par axe.
layout(binding=0) uniform sampler2D image;
layout(location=0) uniform vec2 axe;
layout(location=1) uniform float seuil;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 sortie;
void main(){ vec3 s=vec3(0.); float w=0.;
    for(int i=-10;i<=10;i++){ float k=exp(-float(i*i)/34.); vec3 c=texture(image,uv+axe*float(i)).rgb; s+=k*max(vec3(0.),c-seuil); w+=k; }
    sortie=vec4(s/w,1.); }
