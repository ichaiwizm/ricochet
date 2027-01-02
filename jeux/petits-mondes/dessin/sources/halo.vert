#version 430
uniform mat4 cadre;
uniform vec2 rendu;
uniform float pas;
uniform bool perspective;
uniform int effet;
in vec4 lanterne;
flat out vec4 centre;
flat out vec4 source;
out vec2 delta;
void main(){
    vec3 foyer=lanterne.xyz+max(0.,-lanterne.w)*vec3(.39,.17,2.);
    vec4 p=cadre*vec4(foyer,1.);
    gl_Position=vec4(2.,2.,2.,1.);
    if (p.w<.04 || p.z<=-p.w) return;
    source=lanterne;
    centre=vec4(p.xyz/p.w,p.w);
    delta=vec2((gl_VertexID&2)==0?-1.:1., (gl_VertexID&1)==0?-1.:1.);
    if(effet==1) {
        vec4 q=cadre*vec4(lanterne.xyz-vec3(0.,0.,6.),1.);
        if(q.w<.04) return;
        vec2 a=p.xy/p.w,b=q.xy/q.w;
        float largeur=(.76+.18*lanterne.w)/(pas*(perspective?min(p.w,q.w):1.));
        p=vec4((a+b)*.5+delta*(.5*abs(a-b)+vec2(largeur)/rendu),.0,1.);
    } else {
        p.xy += delta*2.*max(max((JPClimat==3?1.66:1.)*lanterne.w,-2.62*lanterne.w)/(pas*(perspective?p.w:1.)),13.)*p.w/rendu;
    }
    gl_Position=p;
}
