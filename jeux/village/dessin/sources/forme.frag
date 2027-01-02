#version 430
#include "lavis.glsl"
in vec3 n;
uniform float t;
in vec4 c;
flat in vec3 e;
layout(location=0) out vec4 peinture;
layout(location=1) out vec4 volumes;
void main(){
    if(JPClimat==3 && e.x>14.5){
        float phase=fract(t/180.)*180.;
        if(phase<=57. || phase>=154.) discard;
    }
    peinture=vec4(c.rgb,(round(e.x)*16.+round(c.a*15.))/255.);
    volumes=vec4(jpOcta(n),e.yz);
}
