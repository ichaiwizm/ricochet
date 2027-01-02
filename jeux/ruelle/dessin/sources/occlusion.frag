#version 450
// Le jour qui manque dans les creux : deux tailles, le joint sous la main et l'avancée du toit.
#include "commun.glsl"
layout(binding=0) uniform sampler2D peinture;
layout(binding=6) uniform sampler2D profondeur;
layout(binding=7) uniform sampler2D volumes;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 creux;                // joint, toit, contact d'un habitant, libre
bool habitant(vec2 o){return abs(texelFetch(peinture,ivec2(o*vec2(textureSize(peinture,0))),0).a*255.-16.)<.5;}
void main(){
    float d=texture(profondeur,uv).x;
    if(d==1.){creux=vec4(1.);return;}
    vec3 p=monde(uv,d), n=normaleDe(texture(volumes,uv).xy);
    float z=dot(p-oeil.xyz,avant.xyz), pas=avant.w*z;
    vec2 f=gl_FragCoord.xy;
    float tour=6.2831853*fract(52.9829189*fract(dot(f,vec2(.06711056,.00583715))));
    float a=0.,b=0.,touche=0.; bool sol=!habitant(uv);
    p+=n*(.0025+pas*.8);
    for(int k=0;k<2;k++){
        float rayon=k==0?.16:1.10;
        float r=min(rayon/(avant.w*z)/rendu.y, .22);     // part de la hauteur d'image
        const int N=14; float s=0.;
        for(int i=0;i<N;i++){
            float g=(float(i)+.5)/float(N), an=tour+2.39996*float(i)+float(k)*1.7;
            vec2 o=uv+r*sqrt(g)*vec2(cos(an)/oeil.w,sin(an));
            if(any(lessThan(o,vec2(0.)))||any(greaterThanEqual(o,vec2(1.)))) continue;
            vec3 h=monde(o,texture(profondeur,o).x)-p; float l=length(h);
            float poids=k==0&&sol&&habitant(o)?1.3:1.;          // le corps assombrit un peu autour de lui
            s+=poids*max(0.,dot(n,h)/max(l,1e-4)-.09)*(1.-smoothstep(.45*rayon,1.25*rayon,l));
        }
        s/=float(N);
        if(k==0) a=s; else b=s;
    }
    // Le contact : un trait d'ombre serré là où la patte, le pied ou la cuisse se pose, puis un voile léger à une main autour.
    if(sol){
        float serre=0., mini=2.6/rendu.y;
        for(int k=0;k<2;k++){
            float large=k==0?.042:.15, r=clamp(large/(avant.w*z)/rendu.y,mini,.2);
            for(int i=0;i<12;i++){
                float an=tour+2.39996*float(i)+float(k); vec2 o=uv+r*sqrt((float(i)+.5)/12.)*vec2(cos(an)/oeil.w,sin(an));
                if(any(lessThan(o,vec2(0.)))||any(greaterThanEqual(o,vec2(1.)))||!habitant(o)) continue;
                float l=length(monde(o,texture(profondeur,o).x)-p);
                if(k==0) serre+=1.-smoothstep(.014,.042,l); else touche+=1.-smoothstep(.020,.155,l);
            }
        }
        touche=1.-sat(1.-serre*.60)*sat(1.-touche*.07);
    }
    creux=vec4(sat(1.-2.3*a),sat(1.-2.1*b),1.-touche,1.);
}
