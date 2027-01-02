#version 430
#include "lavis.glsl"
#include "ville.glsl"
#include "vitre.glsl"
uniform vec3 oeil,avant;
uniform float pas,t;
uniform bool perspective;
in vec3 p,n,teinte;
out vec4 sortie;
void main(){
    vec3 v=perspective?normalize(oeil-p):-avant;
    float pix=pas*(perspective?dot(avant,p-oeil):1.);
    sortie=jpVerre(p,normalize(n),v,teinte,pix);
    if(JPStyle){
        vec3 miroir=reflect(-v,normalize(n));
        sortie.rgb=mix(sortie.rgb,jpAzur(miroir,t),.73);
        // Un verre clair vu de face laisse lire les yeux, le reflet prend le bord au ras du verre.
        float angle=1.-abs(dot(v,normalize(n)));
        float fresnel=.038+.962*pow(jpPositif(angle),5.);
        float densite=1.-min(teinte.x,min(teinte.y,teinte.z));
        sortie.a=jpPositif(fresnel+(.044+.293*densite)*sortie.a);
    }else if(JPClimat==3){
        if(abs(p.z)<.09 && abs(n.z)>.66){
            sortie=vec4(mix(vec3(.91,.935,.997),heure.bord.rgb,.29),.23-.13*heure.astre.w);
            return;
        }
        vec3 miroir=reflect(-v,normalize(n));
        vec3 reflet=cmCiel(miroir,t,atlasCiel);
        float soleil=smoothstep(.82,.994,dot(miroir,heure.astre.xyz));
        sortie.rgb=mix(sortie.rgb,reflet,.79)+.18*soleil*heure.bord.rgb;
        sortie.a=jpPositif(.133+.68*sortie.a+.26*soleil);
    }
}
