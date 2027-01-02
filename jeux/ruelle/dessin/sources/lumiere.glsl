// Le soleil, l'ombre et le jour : une seule écriture pour les formes, l'eau, les vitres et le reflet.
layout(binding=9) uniform sampler2DShadow ombreProche;
layout(binding=10) uniform sampler2DShadow ombreLoin;
layout(binding=11) uniform sampler2D ciel;
layout(binding=12) uniform sampler3D sondes;      // jour rebondi, couleur
layout(std140,binding=1) uniform Lampes { vec4 lampe[24]; vec4 lueur[24]; vec4 combien; vec4 baie[24]; };

const vec2 cercle[12]=vec2[12](vec2(-.326,-.406),vec2(-.840,-.074),vec2(-.696,.457),vec2(-.203,.621),vec2(.962,-.195),vec2(.473,-.480),
    vec2(.519,.767),vec2(.185,-.893),vec2(.507,.064),vec2(.896,.412),vec2(-.322,-.933),vec2(-.792,-.598));
// Ombre portée : bord net près de ce qui la porte, large quand le toit est haut.
float portee(vec3 p,vec3 n){
    float ndl=sat(dot(n,soleil.xyz));
    vec3 a=p+n*texel.x*(1.6+2.2*(1.-ndl));
    vec3 q=(ombre[0]*vec4(a,1.)).xyz*.5+.5;
    vec2 bord=abs(q.xy-.5);
    float loin=smoothstep(.46,.495,max(bord.x,bord.y));
    float s=1.;
    if(loin<1.){
        float z=q.z-.35*texel.x/texel.z, r=max(1.1*texel.x,.0)*1.;
        s=0.; vec2 e=vec2(max(1.3,.018/texel.x)/float(textureSize(ombreProche,0).x));
        for(int i=0;i<12;i++) s+=texture(ombreProche,vec3(q.xy+cercle[i]*e,z));
        s/=12.;
        // La distance à ce qui porte l'ombre l'élargit : quelques lectures plus haut vers le soleil.
        float large=0.; vec2 E=vec2(.07/texel.x)/float(textureSize(ombreProche,0).x);
        for(int i=0;i<12;i++) large+=texture(ombreProche,vec3(q.xy+cercle[i]*E,z));
        float haut=1.-texture(ombreProche,vec3(q.xy,z-2.6/texel.z));
        s=mix(s,large/12.,haut);
    }
    if(loin>0.){
        vec3 b=p+n*texel.y*2.; vec3 u=(ombre[1]*vec4(b,1.)).xyz*.5+.5; float z=u.z-.5*texel.y/texel.w, l=0.;
        if(max(abs(u.x-.5),abs(u.y-.5))<.5){ for(int i=0;i<6;i++) l+=texture(ombreLoin,vec3(u.xy+cercle[i]*1.4/float(textureSize(ombreLoin,0).x),z)); l/=6.; } else l=1.;
        s=mix(s,l,loin);
    }
    return s;
}
vec2 versCiel(vec3 d){ return vec2(atan(d.x,-d.y)/6.2831853+.5, sqrt(sat(asin(clamp(d.z,-1.,1.))/1.5707963))); }
vec3 leCiel(vec3 d){ vec3 c=textureLod(ciel,versCiel(d),0.).rgb; return c*c*2.; }
// Six faces rangées l'une sur l'autre dans la hauteur du volume : +x -x +y -y +z -z.
vec3 face(vec3 q,float k){ float h=float(textureSize(sondes,0).z)/6.; return textureLod(sondes,vec3(q.xy,(k+clamp(q.z,.5/h,1.-.5/h))/6.),0.).rgb; }
// Le jour sans le soleil : bleu d'en haut, clair des côtés, chaud d'en bas. Entre les maisons, les sondes savent ce qui est bouché et ce que le soleil renvoie.
vec3 jour(vec3 p,vec3 n){
    vec3 a=mix(horizon.rgb,zenith.rgb,smoothstep(-.15,.95,n.z));
    a=mix(a,rebond.rgb,1.-smoothstep(-.85,.15,n.z));
    if(volumeBas.w>.5){
        vec3 t=volumeHaut.xyz-volumeBas.xyz, q=(p+n*volumeHaut.w*.85-volumeBas.xyz)/t;
        vec3 b=min(q,1.-q)*t; float dedans=sat(min(b.x,min(b.y,b.z))/(2.*volumeHaut.w));
        if(dedans>0.){
            vec3 g=vec3(textureSize(sondes,0))*vec3(1.,1.,1./6.); q=(q*(g-1.)+.5)/g;
            vec3 w=n*n, s=face(q,n.x<0.?1.:0.)*w.x+face(q,n.y<0.?3.:2.)*w.y+face(q,n.z<0.?5.:4.)*w.z;
            a=mix(a,s,dedans);
        }
    }
    return a*mix(vec3(1.),vec3(.90,1.05,1.),astre.w);   // de jour, l'ombre prend le bleu-vert de la mer, pas le mauve
}
// La nuit tombée, ce qu'on allume. Toutes les fenêtres ne le sont pas, et la lumière ne tient pas droite dans une pièce.
float nuit(){return smoothstep(.6,1.,rebond.w);}
vec3 allumee(vec3 p){
    float ici=smoothstep(-.25,-.05,sin(p.x*.83+1.1)+sin(p.y*.61+p.x*.17+.4)+.35*sin(p.y*1.7));
    float fond=.62+.38*bruit(vec3(p.xy*2.3,p.z*1.7));
    return vec3(1.,.56,.21)*ici*fond*nuit();
}
// La lampe d'une pièce passe par sa fenêtre et s'allonge sur les dalles et le mur d'en face, avec ses croisillons, de plus en plus douce en s'éloignant.
vec3 fenetres(vec3 p,vec3 n,float enveloppe){
    vec3 s=vec3(0.);
    if(nuit()<=0.) return s;
    for(int i=0;i<int(combien.z);i++){
        vec4 a=baie[3*i], b=baie[3*i+1], o=baie[3*i+2]; vec3 f=vec3(b.xy,0.);
        float devant=dot(p-a.xyz,f), recul=dot(a.xyz-o.xyz,f);
        if(devant<.03||devant>8.) continue;
        vec3 d=p-o.xyz; float k=recul/(recul+devant);
        vec3 w=o.xyz+d*k-a.xyz;                                              // où ce rayon traverse la vitre
        vec2 q=vec2(dot(w,vec3(-b.y,b.x,0.)),w.z), demi=vec2(a.w,b.z);
        float flou=.006+.045*(1.-k);
        vec2 bord=smoothstep(-flou,flou,demi-abs(q)); float vu=bord.x*bord.y;
        if(vu<=0.) continue;
        vec2 c=vec2(floor(b.w/16.),mod(b.w,16.)), pas=2.*demi/c, t=(q+demi)/pas;
        vec2 bois=abs(t-clamp(round(t),vec2(1.),max(c-1.,1.)))*pas+step(c,vec2(1.5))*9.;   // jusqu'au croisillon voisin, pas jusqu'au cadre
        vec2 libre=mix(vec2(1.),smoothstep(.017-flou,.017+flou,bois),min(1.,.030/flou));
        float l=length(d), face=sat((dot(n,-d/l)+enveloppe)/(1.+enveloppe));
        s+=vec3(1.,.60,.24)*o.w*vu*libre.x*libre.y*face*6./(.6+l*l)*(1.-smoothstep(4.,8.,devant));
    }
    return s*rebond.w*nuit();
}
vec3 lampes(vec3 p,vec3 n,float enveloppe){
    vec3 s=vec3(0.);
    for(int i=0;i<int(combien.x);i++){
        vec3 l=lampe[i].xyz-p; float d=length(l), r=lampe[i].w*max(1.,combien.y);
        if(d>r*4.) continue;
        float f=sat((dot(n,l/d)+enveloppe)/(1.+enveloppe));
        s+=lueur[i].rgb*f/(1.+pow(d/(.35*r),2.))*sat(1.-pow(d/(4.*r),4.));
    }
    return s*rebond.w;
}
// Sur un personnage, les lampes donnent deux tons, comme le soleil : toutes ensemble elles font une seule direction, et la bascule y est franche.
vec3 lampesFranches(vec3 p,vec3 n){
    vec3 s=vec3(0.), vers=vec3(0.);
    for(int i=0;i<int(combien.x);i++){
        vec3 l=lampe[i].xyz-p; float d=length(l), r=lampe[i].w*max(1.,combien.y);
        if(d>r*4.) continue;
        vec3 k=lueur[i].rgb/(1.+pow(d/(.35*r),2.))*sat(1.-pow(d/(4.*r),4.)); float w=lum(k);
        s+=k; vers+=l/d*w*w;
    }
    float f=dot(n,vers/max(length(vers),1e-6));
    return s*rebond.w*mix(.34,mix(.72,.92,smoothstep(.55,.63,f)),smoothstep(.03,.09,f));
}
