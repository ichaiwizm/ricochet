#version 450
// De la lumière à l'écran : les clairs se tassent sans virer au blanc, les ombres gardent leur bleu.
#include "commun.glsl"
layout(binding=0) uniform sampler2D image;
layout(binding=1) uniform sampler2D halo;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 sortie;
vec3 tasser(vec3 x){ // droite jusqu'à .62, puis une épaule douce
    vec3 y=max(x-.55,0.); return min(x,.55)+.45*(1.-exp(-y/.45*.86));
}
void main(){
    vec3 c=texture(image,uv).rgb*encre.w;
    c+=texture(halo,uv).rgb*encre.w*.055;
    float l=lum(c);
    vec3 r=tasser(c);
    r=mix(r,vec3(lum(r)),.10*smoothstep(.7,2.2,l));
    // Contraste léger autour du gris moyen, en valeurs d'écran.
    vec3 s=srgb(r); s=mix(s,s*s*(3.-2.*s),.16);
    sortie=vec4(s,1.);
}
