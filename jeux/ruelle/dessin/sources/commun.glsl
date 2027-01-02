// Rivage : ce que toutes les passes partagent. Repère z vers le haut, couleurs linéaires, profondeur OpenGL.
// La même source sert à l'afficheur du serveur et, par metal.py, à la puce du Mac.
layout(std140,binding=0) uniform Cadre {
    mat4 cadre, inverse, envers;      // monde vers image, son inverse, monde retourné sous z=0
    mat4 ombre[2];                    // monde vers carte d'ombre, de près puis de loin
    vec4 oeil;                        // xyz, w : aspect
    vec4 avant;                       // xyz, w : taille d'un point à un mètre de l'œil
    vec4 rendu;                       // largeur, hauteur calculées, temps en s, points calculés par point montré
    vec4 soleil;                      // direction vers le soleil, w : largeur de la pénombre par mètre de distance
    vec4 astre;                       // couleur du soleil, w : part du jour (0 la nuit)
    vec4 zenith;                      // jour venu d'en haut, w : force de l'occlusion
    vec4 horizon;                     // jour venu des côtés, w : force du trait
    vec4 rebond;                      // jour renvoyé par le sol, w : force des lampes
    vec4 brume;                       // couleur de l'air au loin, w : portée en mètres
    vec4 encre;                       // couleur du trait, w : exposition
    vec4 texel;                       // mètres par point des deux cartes d'ombre, profondeur en m des deux cartes
    vec4 volumeBas, volumeHaut;       // boîte des sondes de lumière, volumeBas.w : 1 si elles existent
    vec4 mer;                         // couleur du large, w : hauteur de la houle
    vec4 rive;                        // couleur des hauts fonds, w : part de reflet
};
float sat(float x){return clamp(x,0.,1.);}
vec3 lineaire(vec3 c){return mix(c/12.92,pow((c+.055)/1.055,vec3(2.4)),step(.04045,c));}
vec3 srgb(vec3 c){c=max(c,0.);return mix(c*12.92,1.055*pow(c,vec3(1./2.4))-.055,step(.0031308,c));}
float lum(vec3 c){return dot(c,vec3(.2126,.7152,.0722));}
vec2 octa(vec3 n){
    vec2 p=n.xy/max(1e-5,abs(n.x)+abs(n.y)+abs(n.z));
    if(n.z<0.) p=(1.-abs(p.yx))*(step(vec2(0.),p)*2.-1.);
    return p*.5+.5;
}
vec3 normaleDe(vec2 c){
    vec2 p=c*2.-1.; vec3 n=vec3(p,1.-abs(p.x)-abs(p.y));
    float a=max(-n.z,0.);
    n.x+=n.x<0.?a:-a; n.y+=n.y<0.?a:-a;
    return normalize(n);
}
float hash(vec2 p){vec3 a=fract(p.xyx*vec3(.1031,.1030,.0973));a+=dot(a,a.yzx+33.33);return fract((a.x+a.y)*a.z);}
float hash3(vec3 p){p=fract(p*.1031);p+=dot(p,p.zyx+31.32);return fract((p.x+p.y)*p.z);}
float bruit(vec3 p){
    vec3 i=floor(p),f=fract(p); f=f*f*(3.-2.*f);
    return mix(mix(mix(hash3(i),hash3(i+vec3(1,0,0)),f.x),mix(hash3(i+vec3(0,1,0)),hash3(i+vec3(1,1,0)),f.x),f.y),
               mix(mix(hash3(i+vec3(0,0,1)),hash3(i+vec3(1,0,1)),f.x),mix(hash3(i+vec3(0,1,1)),hash3(i+vec3(1,1,1)),f.x),f.y),f.z);
}
vec3 monde(vec2 uv,float d){vec4 p=inverse*vec4(uv*2.-1.,d*2.-1.,1.);return p.xyz/p.w;}
// Le vent : une rafale lente qui traverse la ruelle, une brise courte propre à chaque feuille.
vec3 vent(vec3 p,float souple,float t){
    float rafale=.55+.45*sin(.61*t+.31*p.x+.23*p.y);
    vec3 a=vec3(sin(1.7*t+1.1*p.x+.7*p.z),sin(1.3*t+.9*p.y+1.9*p.z+1.3),.4*sin(2.3*t+2.*p.x+1.4*p.y));
    vec3 b=vec3(sin(7.3*t+9.*p.y+5.*p.z),sin(6.1*t+8.*p.x),sin(8.3*t+7.*p.x+6.*p.y));
    return p+souple*souple*(.055*rafale*a+.010*rafale*b);
}
// L'air : ce qui est loin prend la couleur du ciel derrière lui, plus chaud du côté du soleil.
vec3 air(vec3 c,vec3 p){
    vec3 r=p-oeil.xyz; float d=length(r); vec3 u=r/max(d,1e-4);
    float bas=exp(-max(0.,.5*(p.z+oeil.z))/55.);
    float k=1.-exp(-pow(max(0.,d-6.)/brume.w,1.12)*(.45+.55*bas));
    vec3 teinte=mix(brume.rgb,brume.rgb*vec3(1.16,1.02,.86)+.10*astre.rgb*.3,pow(sat(dot(u,soleil.xyz)*.5+.5),4.));
    return mix(c,teinte,k);
}
