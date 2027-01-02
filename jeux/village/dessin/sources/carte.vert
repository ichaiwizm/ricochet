#version 430
uniform mat3 tour;
uniform vec4 pose,carte;
uniform vec2 inclinaison;
uniform vec2 zCarte;
in vec3 position;
in vec4 encre;
flat out float matiere;
void main(){
    matiere=encre.x;
    vec3 p=pose.xyz+tour*position*pose.w;
    vec2 uv=(p.xy-inclinaison*p.z-carte.xy)*carte.zw;
    gl_Position=vec4(uv*2.-1.,(zCarte.x-p.z)*zCarte.y*2.-1.,1.);
}
