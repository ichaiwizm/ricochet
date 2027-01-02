#version 430
#include "lavis.glsl"
#include "bassin.glsl"
#include "ville.glsl"
in vec4 c;
in vec3 n;
uniform float t;
in float auDessus;
flat in vec3 e;
out vec4 sortie;
void main(){
    if(auDessus-JPNiveau<.008) discard;
    if(JPEffetReflet.x>0.){
        // Le lieu le demande pour son eau : les formes gardent leur peinture, sans leur trait ni leurs ombres portées.
        sortie=vec4(jpPeinture(vec3(0.,0.,auDessus),normalize(n),normalize(n),c.rgb,int(round(e.x)),1.,.3,0.,1.,t),1.);
        return;
    }
    sortie=JPBassin.x>0. ? jpRefletRive(c.rgb,n,int(round(e.x)),t)
                          : jpFacade(c.rgb,int(round(e.x)),e.z,heure);
    sortie.rgb*=sortie.a;
}
