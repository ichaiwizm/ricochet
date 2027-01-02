#version 450
// La mer : houle courte, hauts fonds turquoise, large bleu, miroir brisé, écume là où elle touche.
#include "commun.glsl"
#include "lumiere.glsl"
layout(binding=0) uniform sampler2D image;       // ce qui est déjà éclairé
layout(binding=1) uniform sampler2D miroir;
layout(binding=6) uniform sampler2D profondeur;
layout(location=0) in vec3 p;
layout(location=1) in vec3 n0;
layout(location=2) in vec4 c0;                   // r : hauts fonds (1) ou large (0)
layout(location=3) flat in vec4 e;
layout(location=0) out vec4 sortie;
// Une vague : crête serrée, creux large. Rend hauteur et pente.
vec3 vague(vec2 q,vec2 d,float l,float v,float t){
    float k=6.2831853/l, f=k*dot(q,d)-v*k*t, s=sin(f), h=exp(1.3*(s-1.));
    return vec3(h,d*k*l*.055*cos(f)*h*1.3);
}
vec3 houle(vec2 q,float t,float pix){
    vec3 s=vec3(0.); vec2 g=q;
    float a=2.2, l=9.; float poids=1.;
    for(int i=0;i<9;i++){
        a+=2.39996; vec2 d=normalize(vec2(sin(a)*.62,cos(a)*.4+.75));
        float vu=1.-smoothstep(.18,.5,pix/l);
        if(vu>0.) s+=poids*vu*vague(g,d,l,.42*sqrt(l),t+float(i)*3.7);
        g+=s.yz*.35*l*.12; l*=.66; poids*=.80;
    }
    return s;
}
float crete(vec2 p,float t,float e){
    vec2 h=(p+vec2(t*.10,-t*.12))/e;
    return smoothstep(.70,.84,bruit(vec3(h*vec2(1.1,8.5)+.5*bruit(vec3(h*2.1,3.)),t*.35)))*smoothstep(.40,.66,bruit(vec3(h*vec2(4.7,19.)+11.,t*.5)))*smoothstep(.50,.78,bruit(vec3(h*.33+7.,t*.12)));
}
void main(){
    vec2 taille=vec2(textureSize(profondeur,0)), uv=gl_FragCoord.xy/taille;
    vec3 v=oeil.xyz-p; float dist=length(v); v/=dist;
    float pix=avant.w*dist*rendu.w/max(.03,v.z);          // étirement vers l'horizon
    float t=rendu.z;
    vec3 w=houle(p.xy,t,pix*.45);
    float calme=mix(1.,.35,smoothstep(40.,400.,dist));
    vec3 n=normalize(vec3(-w.yz*mer.w*calme,1.));
    // Fond réfracté et épaisseur d'eau traversée.
    vec2 o=uv+n.xy*vec2(1.,-1.)*.020/(1.+dist*.02);
    float d=texture(profondeur,o).x; vec3 f=monde(o,d);
    if(f.z>p.z+.01){o=uv;d=texture(profondeur,o).x;f=monde(o,d);}
    float epais=d==1.?40.:length(f-p), verticale=d==1.?9.:max(0.,p.z-f.z);
    float droit=texture(profondeur,uv).x; vec3 g=monde(uv,droit); float contact=droit==1.?9.:p.z-g.z;
    float s=portee(p,vec3(0.,0.,1.));
    vec3 lum0=jour(p,vec3(0.,0.,1.))*1.05+astre.rgb*sat(soleil.z)*s*.75;
    // La couleur vient de ce que l'eau garde : le rouge part en un mètre, le vert reste.
    float large=smoothstep(6.,150.,length(p.xy-vec2(0.,-44.)))*(1.-c0.r*.65);
    vec3 corps=mix(rive.rgb,mer.rgb,large);
    corps*=mix(.82,1.20,sat(w.x*.42));                    // la crête laisse passer le jour
    vec3 fond=texture(image,o).rgb*exp(-epais*vec3(.95,.24,.20));
    vec3 c=mix(fond,corps*lum0,1.-exp(-verticale*1.15-epais*.10));
    // Reflet : les formes de près, le ciel plus loin, par touches horizontales.
    float fr=.025+.975*pow(1.-sat(dot(n,v)),5.); fr=min(fr,.60)*mix(1.,.62,smoothstep(60.,500.,dist));
    vec3 r=reflect(-v,n); r.z=abs(r.z)+.02;
    vec3 ref=leCiel(normalize(r));
    vec4 m=texture(miroir,vec2(uv.x,uv.y)+vec2(n.x*.045,n.y*.085)/(1.+dist*.012));
    ref=mix(ref,m.rgb,m.a);
    c=mix(c,ref,fr*rive.w);
    // Éclats : le soleil sur le dos des vagues, traits clairs et courts.
    float dos=dot(normalize(vec3(n.xy*2.6,n.z)),normalize(v+soleil.xyz));
    float eclat=smoothstep(.985,.999,dos);
    // Crêtes : des traits courts, bien plus plats que larges, déchirés, jamais une tache.
    // Leur taille double par paliers avec la distance : réglée en continu, elle les dresserait vers l'horizon.
    float palier=log2(max(1.,dist*.022)), bas=floor(palier), cretes=crete(p.xy,t,exp2(bas));
    if(palier>bas) cretes=mix(cretes,crete(p.xy,t,exp2(bas+1.)),smoothstep(0.,1.,palier-bas));
    cretes*=1.-smoothstep(260.,700.,dist);
    c+=astre.rgb*s*(eclat*.55+cretes*.20)*(.4+.6*astre.w)*smoothstep(3.,14.,dist);
    // Écume : un ourlet qui respire contre la pierre, puis un second, plus mince.
    float bat=.5+.5*sin(t*.9+p.x*.35+p.y*.2), ouate=bruit(vec3(p.xy*5.5,t*.45))*.6+bruit(vec3(p.xy*15.,t*.7))*.4;
    float ourlet=1.-smoothstep(.02,.16+.10*bat,contact+ouate*.16);
    ourlet=max(ourlet,.55*(1.-smoothstep(.0,.05,abs(contact-.30-.14*bat-ouate*.12)-.012)));
    c=mix(c,vec3(.86,.93,.94)*lum0,ourlet*.80*step(-.05,contact));
    sortie=vec4(mix(c,air(c,p),.62),1.);                      // l'eau garde sa couleur plus loin que la terre
}
