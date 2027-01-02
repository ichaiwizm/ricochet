#version 430
// Effet « pieds », à demi-taille : ce qui touche le sol y prend une ombre serrée, et un toit ou une table garde sa pénombre.
// Seize tours différents par carré de quatre points. dessin.frag relit le carré entier : aucun grain ne reste.
#include "lavis.glsl"
uniform sampler2D volumes, profondeur;
uniform mat4 inverseCadre, cadre;
uniform vec3 oeil, avant;
uniform float pas;
uniform bool perspective;
out vec4 sortie;
vec3 monde(vec2 uv, float d){
    vec4 p=inverseCadre*vec4(uv*2.-1.,d*2.-1.,1.);
    return p.xyz/p.w;
}
void main(){
    ivec2 taille=textureSize(profondeur,0), b=ivec2(gl_FragCoord.xy), q=clamp(b*2,ivec2(0),taille-1);
    float d=texelFetch(profondeur,q,0).x;
    sortie=vec4(0.,0.,-1.,1.);
    if(d==1.) return;
    vec3 p=monde((vec2(q)+.5)/vec2(taille),d), n=jpNormale(texelFetch(volumes,q,0).xy);
    float loin=dot(avant,p-oeil), pix=pas*(perspective?loin:1.);
    float tirage=(float((((b.x&3)+4*(b.y&3))*7)&15)+.5)/16.;
    // La carte du soleil est trop grosse pour ce qui touche le sol : sur douze centimètres, on suit le soleil dans l'image.
    float ombre=0.;
    if(JPEffetPieds.x>0. && pix<.03 && dot(n,JSoleil)>.03){
        vec3 depart=p+n*(.003+.6*pix), versSoleil=normalize(JSoleil);
        for(int i=0;i<9;i++){
            float chemin=.004+.0125*(float(i)+tirage);
            vec3 x=depart+versSoleil*chemin;
            vec4 h=cadre*vec4(x,1.);
            vec2 o=h.xy/h.w*.5+.5;
            if(min(o.x,o.y)<=0. || max(o.x,o.y)>=1.) break;
            ivec2 r=ivec2(o*vec2(taille));
            float z=texelFetch(profondeur,r,0).x;
            float devant=dot(x-monde((vec2(r)+.5)/vec2(taille),z),avant);
            if(devant>.004+.5*pix && devant<.16){
                ombre=(1.-smoothstep(.035,.115,chemin))*(1.-smoothstep(.015,.03,pix));   // plus loin, la carte prend la suite
                break;
            }
        }
    }
    // Le jour qui manque : un trait serré sous ce qui est posé, puis une large pénombre.
    float reste=1.;
    for(int k=0;k<2;k++){
        float rayon=k==0?.075:1.1, force=k==0?JPEffetPieds.y:JPEffetPieds.z;
        float anneau=min(rayon/max(pix,.00001),.18*float(taille.y));   // en points de l'image
        if(force<=0. || anneau<=2.) continue;
        float creux=0.;
        for(int i=0;i<10;i++){
            float angle=6.2831853*tirage+2.39996*float(i)+1.7*float(k);
            float large=anneau*sqrt((float(i)+tirage)/10.);
            ivec2 r=clamp(q+ivec2(round(large*vec2(cos(angle),sin(angle)))),ivec2(0),taille-1);
            float z=texelFetch(profondeur,r,0).x;
            vec3 h=monde((vec2(r)+.5)/vec2(taille),z)-p;
            float longueur=length(h);
            creux+=jpPositif(dot(n,h)/max(.0001,longueur)-.12)*(1.-smoothstep(.5*rayon,1.2*rayon,longueur));
        }
        reste*=1.-min(.62,(k==0?.266*smoothstep(2.,6.,anneau):.182)*force*creux);
    }
    sortie=vec4(ombre,1.-reste,loin,1.);
}
