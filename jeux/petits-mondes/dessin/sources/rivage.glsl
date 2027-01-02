// L'eau telle que la ruelle de bord de mer la dessine, pour tout lieu qui la demande. Chaque lieu garde la couleur de son eau.
float jpCendre(vec3 p){p=fract(p*.1031);p+=dot(p,p.zyx+31.32);return fract((p.x+p.y)*p.z);}
float jpFondu(vec3 p){
    vec3 i=floor(p),f=fract(p); f=f*f*(3.-2.*f);
    return mix(mix(mix(jpCendre(i),jpCendre(i+vec3(1.,0.,0.)),f.x),mix(jpCendre(i+vec3(0.,1.,0.)),jpCendre(i+vec3(1.,1.,0.)),f.x),f.y),
               mix(mix(jpCendre(i+vec3(0.,0.,1.)),jpCendre(i+vec3(1.,0.,1.)),f.x),mix(jpCendre(i+vec3(0.,1.,1.)),jpCendre(i+vec3(1.,1.,1.)),f.x),f.y),f.z);
}
// Crête serrée, creux large. Hauteur puis pente ; ce qui est plus fin qu'un point s'efface.
vec3 jpHoule(vec2 q,float t,float pix){
    vec3 s=vec3(0.); vec2 g=q; float a=2.2,l=3.4,poids=1.;
    for(int i=0;i<7;i++){
        a+=2.39996;
        vec2 d=normalize(vec2(sin(a)*.62,cos(a)*.4+.75));
        float k=6.2831853/l,f=k*dot(g,d)-.42*sqrt(l)*k*(t+float(i)*3.7),h=exp(1.3*(sin(f)-1.));
        vec3 w=poids*(1.-smoothstep(.18,.5,pix/l))*vec3(h,d*k*l*.0715*cos(f)*h);
        s+=w; g+=w.yz*.042*l; l*=.62; poids*=.80;
    }
    return s;
}
float jpSoir(float t){return JPStyle?jpNuit(t):0.;}
// eau : ce que le lieu peignait, avec son ancienne transparence. sous : le fond, vu au travers de la houle.
vec4 jpEauEpaisse(vec4 eau,vec3 sous,float verticale,float trajet,vec3 houle,vec3 v,float ombre,float t,float loin){
    vec3 simple=mix(sous,eau.rgb,eau.a);
    // Le rouge part le premier. Près du bord on voit la pierre, plus loin la couleur de l'eau, et la crête laisse passer le jour.
    vec3 traverse=sous*exp(-trajet*vec3(.42,.12,.10));
    vec3 corps=mix(eau.rgb,simple,.35)*mix(.90,1.10,jpPositif(houle.x*.42));
    vec3 c=mix(simple,mix(traverse,corps,1.-exp(-verticale*1.15-trajet*.10)),JPEffetEau.x);
    float dos=dot(normalize(vec3(-houle.yz*.24,1.)),normalize(v+normalize(JSoleil)));
    vec3 soleil=mix(JPStyle?JPLumiere:vec3(1.,.96,.85),vec3(.42,.52,.74),jpSoir(t));
    c=mix(c,max(c,soleil),JPEffetEau.z*.75*smoothstep(.985,.999,dos)*(1.-ombre)*smoothstep(1.5,8.,loin));
    return vec4(c,1.);
}
// Des traits courts, bien plus plats que larges, déchirés, jamais une tache.
float jpCretes(vec2 p,float t,float e){
    vec2 h=(p+vec2(t*.10,-t*.12))/e;
    return smoothstep(.66,.82,jpFondu(vec3(h*vec2(1.1,8.5)+.5*jpFondu(vec3(h*2.1,3.)),t*.35)))*smoothstep(.38,.64,jpFondu(vec3(h*vec2(4.7,19.)+11.,t*.5)))*smoothstep(.46,.74,jpFondu(vec3(h*.33+7.,t*.12)));
}
// contact : hauteur d'eau au-dessus de ce qu'on voit juste dessous. L'ourlet respire contre la pierre, un second le suit, plus mince,
// seulement où le fond monte doucement (plat) : sur un pieu, il ferait un anneau peint sous l'eau.
vec3 jpEcume(vec3 c,vec3 p,float contact,float plat,float t,float pix,float ombre,float loin){
    float bat=.5+.5*sin(t*.9+p.x*.35+p.y*.2), ouate=jpFondu(vec3(p.xy*5.5,t*.45))*.6+jpFondu(vec3(p.xy*15.,t*.7))*.4;
    float fin=min(.10,.5*pix);                            // de loin, le trait garde la largeur d'un point
    float ourlet=JPEffetEcume.x*(1.-smoothstep(.02,.15+.10*bat+fin,contact+ouate*.16));
    ourlet=max(ourlet,JPEffetEcume.y*.60*smoothstep(.25,.7,plat)*(1.-smoothstep(0.,.05+fin,abs(contact-.30-.14*bat-ouate*.12)-.012)));
    // La taille des crêtes double par paliers avec la distance : réglée en continu, elle les dresserait vers l'horizon.
    float palier=log2(max(1.,loin*.05)), bas=floor(palier), cretes=0.;
    if(JPEffetEcume.z>0. && contact>.25){
        cretes=mix(jpCretes(p.xy,t,exp2(bas)),jpCretes(p.xy,t,exp2(bas+1.)),smoothstep(0.,1.,palier-bas));
        cretes*=JPEffetEcume.z*.70*smoothstep(.25,.8,contact)*smoothstep(3.,14.,loin)*(1.-smoothstep(260.,700.,loin));
    }
    vec3 blanc=mix(JPStyle?mix(vec3(.95,.98,.97),JPLumiere,.25):vec3(.95,.98,.97),vec3(.34,.45,.64),jpSoir(t));
    return mix(c,blanc*(1.-.26*ombre),max(.88*ourlet,cretes)*step(-.05,contact));
}
// Un miroir d'autant plus franc que le regard rase l'eau. brise : où lire les formes retournées, plié par la houle.
vec2 jpBrise(vec3 houle,float loin){ return -houle.yz*vec2(.022,.040)*JPEffetReflet.y/(1.+.02*loin); }
vec3 jpRenvoi(vec3 c,vec4 formes,vec3 v,vec3 houle,float t){
    vec3 n=normalize(vec3(-houle.yz*.35*JPEffetReflet.y,1.));
    float franc=min(.62,.03+.97*pow(1.-jpPositif(dot(n,v)),5.));
    vec3 d=reflect(-v,n); d=normalize(vec3(d.xy,abs(d.z)+.02));
    vec3 ciel=JPStyle?jpAzur(d,t):jpLointain(JPapier,d,1.);
    formes.rgb/=max(.012,formes.a);
    float peint=formes.a*JPEffetReflet.x;
    return mix(c,mix(ciel,formes.rgb,peint),franc*max(peint,JPEffetReflet.z*(1.-peint)));
}
