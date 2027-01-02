#version 430
uniform mat4 cadre;
uniform vec2 rendu;
uniform float pas;
uniform bool perspective;
in vec4 origine,direction;
flat out vec4 depart,axe;
void main(){
    depart=origine;
    axe=direction;
    vec4 a=cadre*vec4(origine.xyz,1.);
    vec4 b=cadre*vec4(origine.xyz+direction.xyz*origine.w,1.);
    vec2 delta=vec2((gl_VertexID&1)==0?-1.:1., (gl_VertexID&2)==0?-1.:1.);
    float r=.18+origine.w*abs(direction.w);
    vec2 bas=vec2(-1.),haut=vec2(1.);
    if(!perspective || min(a.w,b.w)>r+.05){
        vec2 marge=2./(pas*rendu);
        vec2 sa=a.xy/a.w, sb=b.xy/b.w;
        vec2 ea=.18*(marge+(perspective?abs(sa):vec2(0.)))/(perspective?a.w-.18:1.);
        vec2 eb=r*(marge+(perspective?abs(sb):vec2(0.)))/(perspective?b.w-r:1.);
        bas=max(bas,min(sa-ea,sb-eb));
        haut=min(haut,max(sa+ea,sb+eb));
    }
    gl_Position=vec4((bas+haut)*.5+delta*(haut-bas)*.5,.0,1.);
}
