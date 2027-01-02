#version 430
#include "lavis.glsl"
#include "averse.glsl"
uniform sampler2D hauteurs;
uniform vec2 zCarte;
uniform vec4 carte;
uniform float t;
flat in vec4 geste;
in vec3 monde;
in vec2 delta;
out vec4 sortie;
void main(){
    float encre=geste.y;
    vec3 clair=vec3(.982,.995,1.);
    if(geste.x==4.){
        float r=length(delta);
        float bord=1.-smoothstep(.39,1.,r);
        float penche=delta.y+.45*delta.x;
        clair=mix(vec3(.99,.976,.956),vec3(.76,.79,.93),.6*smoothstep(.0,.5,penche));
        encre*=bord;
    }else if(geste.x==3.){
        float r=length(delta);
        encre*=jpCercle(delta,geste.w,max(.002,.73*fwidth(r)),geste.z);
    } else {
        if(geste.x==0.){
            clair=mix(clair,vec3(.54,.55,.69),geste.w*step(.47,geste.z));
            vec2 uv=(monde.xy-carte.xy)*carte.zw;
            float toit=zCarte.x-texture(hauteurs,uv).r/zCarte.y;
            if(toit>monde.z || min(uv.x,uv.y)<.0 || max(uv.x,uv.y)>1.) discard;
            encre*=smoothstep(.0,.13,delta.y)*(1.-smoothstep(.47,1.,delta.y));
            encre*=1.-smoothstep(.20,1.,abs(delta.x));
        } else if (geste.x==1.){
            float g=length(vec2(delta.x,delta.y*1.89-.83));
            encre*=1.-smoothstep(.60,1.,g);
            clair=mix(clair,vec3(.50,.59,.78),smoothstep(.32,.68,g)*.86);
        } else {
            float perle=sin(28.*monde.z+13.*t+geste.z*35.);
            encre*=.48+.38*perle;
            encre*=1.-smoothstep(.36,1.,abs(delta.x+.12*perle));
        }
    }
    sortie=vec4(clair,encre);
}
