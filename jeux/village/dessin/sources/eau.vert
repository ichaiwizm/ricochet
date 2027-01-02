#version 430
uniform mat3 tour;
uniform mat4 cadre;
uniform vec4 pose;
in vec3 position,normale;
in vec4 couleur;
out vec3 p,n,teinte;
out float lisiere;
void main(){
    p=pose.xyz+tour*position*pose.w;
    n=tour*normale;
    teinte=couleur.rgb;
    lisiere=couleur.a;
    gl_Position=cadre*vec4(p,1.);
}
