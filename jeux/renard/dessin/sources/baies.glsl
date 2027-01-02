// Effet « fenetres ». La lampe d'une pièce passe par sa fenêtre et s'allonge sur le sol et le mur d'en face, avec ses croisillons,
// de plus en plus douce en s'éloignant. a : centre de la baie, demi-largeur. b : dehors xy, demi-hauteur, carreaux (16 x largeur + hauteur).
// o : la lampe derrière, et sa force.
float jpBaie(vec3 p,vec3 n,vec4 a,vec4 b,vec4 o,float pix){
    vec3 f=vec3(b.xy,0.);
    float devant=dot(p-a.xyz,f), recul=dot(a.xyz-o.xyz,f);
    if(devant<.03 || devant>8.) return 0.;
    vec3 d=p-o.xyz;
    float k=recul/(recul+devant);
    vec3 w=o.xyz+d*k-a.xyz;                                  // où ce rayon traverse la vitre
    vec2 q=vec2(dot(w,vec3(-b.y,b.x,0.)),w.z), demi=vec2(a.w,b.z);
    float flou=max(.006+.055*(1.-k),pix*k);
    vec2 bord=smoothstep(-flou,flou,demi-abs(q));
    float vu=bord.x*bord.y;
    if(vu<=0.) return 0.;
    float rangs=floor(b.w/16.);
    vec2 c=vec2(rangs,b.w-16.*rangs), large=2.*demi/c, u=(q+demi)/large;
    vec2 bois=abs(u-clamp(round(u),vec2(1.),max(c-1.,vec2(1.))))*large+step(c,vec2(1.5))*9.;   // jusqu'au croisillon voisin, pas jusqu'au cadre
    vec2 libre=mix(vec2(1.),smoothstep(.017-flou,.017+flou,bois),min(1.,.030/flou)*JPEffetFenetres.y);
    float l=length(d), tour=.55*JPEffetFenetres.z, face=jpPositif((dot(n,-d/l)+tour)/(1.+tour));
    return o.w*vu*libre.x*libre.y*face*6./(.6+l*l)*(1.-smoothstep(4.,8.,devant));
}
// Une lampe rend à la matière sa couleur, réchauffée. Elle ne blanchit pas ce que le jour éclaire déjà.
vec3 jpLampe(vec3 c,vec3 pigment,float l){
    if(JPEffetFenetres.x<=0.) return c;
    return mix(c,max(c,min(vec3(1.),pigment*vec3(1.34,1.02,.62)+vec3(.11,.06,.01))),.94*(1.-exp(-2.1*JPEffetFenetres.x*l)));
}
