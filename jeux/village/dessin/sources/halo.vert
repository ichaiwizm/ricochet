#version 430
uniform mat4 cadre;
uniform vec2 rendu;
uniform float pas;
uniform bool perspective;
uniform int effet;
in vec4 lanterne;
flat out vec4 centre;
flat out vec4 source;
// Ce que l’image montre à la place de la lampe : le même point pour toute la lueur, lu une seule fois.
flat out vec3 cache;
uniform sampler2D profondeur;
uniform mat4 inverseCadre;
vec3 montre(vec2 uv){
    vec4 a=inverseCadre*vec4(2.*uv-1.,2.*textureLod(profondeur,uv,0.).r-1.,1.);
    return a.xyz/a.w;
}
out vec2 delta;
void main(){
    vec3 foyer=lanterne.xyz+max(0.,-lanterne.w)*vec3(.39,.17,2.);
    vec4 p=cadre*vec4(foyer,1.);
    gl_Position=vec4(2.,2.,2.,1.);
    // Un mur proche reste éclairé par la lampe que l'on dépasse. Le disque
    // couvre alors toute la sphère de lumière, pas seulement son milieu.
    bool nappe=effet==0 && perspective && JPEffetFoyers.y>0. && lanterne.w>0.;
    if(nappe && p.w<1.25*lanterne.w){
        if(p.w<=-lanterne.w) return;
        vec2 coin=vec2((gl_VertexID&2)==0?-1.:1., (gl_VertexID&1)==0?-1.:1.);
        float avance=max(p.w,.04);
        source=lanterne;
        centre=p.w<.04?vec4(3.,3.,0.,1.):vec4(p.xyz/p.w,p.w);
        cache=montre(centre.xy*.5+.5);
        // Derrière l'œil, elle éclaire encore les murs mais n'a plus de lueur à l'image.
        delta=p.w<.04?vec2(9.):(coin-centre.xy)*rendu*pas*avance/(2.*lanterne.w);
        gl_Position=vec4(coin,0.,1.);
        return;
    }
    if (p.w<.04 || p.z<=-p.w) return;
    source=lanterne;
    centre=vec4(p.xyz/p.w,p.w);
    cache=montre(centre.xy*.5+.5);
    delta=vec2((gl_VertexID&2)==0?-1.:1., (gl_VertexID&1)==0?-1.:1.);
    if(effet==1) {
        vec4 q=cadre*vec4(lanterne.xyz-vec3(0.,0.,6.),1.);
        if(q.w<.04) return;
        vec2 a=p.xy/p.w,b=q.xy/q.w;
        float largeur=(.76+.18*lanterne.w)/(pas*(perspective?min(p.w,q.w):1.));
        p=vec4((a+b)*.5+delta*(.5*abs(a-b)+vec2(largeur)/rendu),.0,1.);
    } else {
        if(nappe) delta*=1.12*p.w/sqrt(p.w*p.w-lanterne.w*lanterne.w);
        p.xy += delta*2.*max(max((JPClimat==3?1.66:1.)*lanterne.w,-2.62*lanterne.w)/(pas*(perspective?p.w:1.)),13.)*p.w/rendu;
    }
    gl_Position=p;
}
