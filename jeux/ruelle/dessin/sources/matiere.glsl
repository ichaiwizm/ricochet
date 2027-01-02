// Les images peintes sont rangées par taille dans trois livres. Le feuillet donne l'image, le relief est dans son canal voisin.
layout(binding=0) uniform sampler2DArray livre0;   // 512
layout(binding=1) uniform sampler2DArray livre1;   // 1024
layout(binding=2) uniform sampler2DArray livre2;   // 2048
layout(binding=3) uniform sampler2DArray relief0;
layout(binding=4) uniform sampler2DArray relief1;
layout(binding=5) uniform sampler2DArray relief2;
vec4 lire(vec4 m,vec2 q){
    if(m.x<.5) return texture(livre0,vec3(q,m.y));
    if(m.x<1.5) return texture(livre1,vec3(q,m.y));
    return texture(livre2,vec3(q,m.y));
}
vec2 pente(vec4 m,vec2 q){
    vec2 r=m.x<.5?texture(relief0,vec3(q,m.y)).rg:(m.x<1.5?texture(relief1,vec3(q,m.y)).rg:texture(relief2,vec3(q,m.y)).rg);
    return (r*2.-1.)*m.z;
}
