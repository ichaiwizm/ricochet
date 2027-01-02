// Un sillage lent et une seconde écriture plus fine suivent le courant.
float jpEcume(vec2 q,float t,float pix) {
    float a=sin(dot(q,vec2(.81,3.55))+.81*t)+.64*sin(dot(q,vec2(1.37,-2.46))-.63*t);
    float b=sin(dot(q,vec2(.51,7.23))-.56*t+a)+.43*sin(dot(q,vec2(3.2,5.2))+.7*t);
    float l=abs(sin(4.1*q.y+.64*a+.37*b+t*.55));
    float pointe=smoothstep(.04,.77,b+.37*a);
    return pointe*(1.-smoothstep(.0,.11+3.*pix,l))*.28/(.28+pix*1.7);
}
vec4 jpEau(vec3 p,vec3 n,vec3 v,vec3 teinte,float pix,float t,float ombre,bool flaque,bool cascade) {
    bool coupe=abs(n.z)<.60 && !cascade;
    float rasant=1.-abs(dot(n,v));
    vec3 menthe=vec3(.63,.82,.83), turquoise=vec3(.29,.57,.65);
    vec3 c;
    float a;
    if(cascade){
        // Des nappes irrégulières s'étirent en tombant et se trouent à leur bord.
        float chute=p.z+2.42*t;
        vec3 q=vec3(p.x*1.54,p.y*.86,chute*.31);
        float voile=jpBain(q);
        float plis=jpBain(vec3(p.x*4.86+.26*voile,chute*.71,p.y*1.2));
        float poudre=jpBain(vec3(p.x*8.9,p.y*3.4,chute*2.7));
        float front=.45*voile+.38*plis+.17*poudre;
        float eau=.18+.24*smoothstep(-.32,-.24,front)+.29*smoothstep(.04,.11,front)
                  +.23*smoothstep(.24,.32,front);
        float veine=abs(plis+.33*voile+.18);
        float trait=(1.-smoothstep(.012,.06+pix*18.,veine))*.006/(.006+pix);
        c=mix(turquoise,vec3(.89,.97,1.),eau);
        c=mix(c,vec3(.98,1.,1.),trait);
        float mousse=smoothstep(.32,.55,poudre*.55+front*.82);
        c=mix(c,vec3(.97,.99,.98),mousse*.87);
        a=.86+.13*eau;
    } else if(coupe){
        float z=p.z;
        float bord=1.-smoothstep(.007,.017+pix*1.35,abs(z+.024));
        float e=jpEcume(p.xy*.54+vec2(z,-z*.67),t,pix);
        float lumiere=.22+.11*jpBain(.74*p+vec3(0.,0.,.17*t))+.17*jpPositif(1.+z*.32);
        c=mix(vec3(.12,.49,.59),menthe,lumiere)+.24*e;
        c=mix(c,vec3(.83,.99,.96),.87*bord);
        a=.53+.39*bord;
    } else {
        vec2 q=p.xy;
        float eau=flaque?0.:jpBain(vec3(q*vec2(.84,1.52),.14*t+p.z));
        float onde=jpBain(vec3(q*vec2(1.22,3.64),-t*.17));
        float nappe=.12+.21*eau+.24*smoothstep(-.19,.18,onde+.36*eau)+.2*rasant;
        float e=flaque?0.:jpEcume(q,t,pix);
        c=mix(turquoise,menthe,nappe);
        c=mix(c,teinte,.31);
        c+=.073*smoothstep(.34,.42,onde)+.06*smoothstep(.44,.55,eau);
        c=mix(c,vec3(.33,.56,.67),.36*ombre);
        a=.61+.23*rasant;
        if(flaque){
            c=mix(vec3(.64,.71,.83),vec3(.93,.97,1.),.66*rasant+.33*smoothstep(.03,.16,onde));
            a=.47+.31*rasant;
        }
        c=mix(c,vec3(.92,1.,.98),e);
        a+=.29*e;
    }
    return vec4(c,jpPositif(a));
}

vec3 jpMiroir(vec3 p,vec3 v,float t){
    float ride=sin(39.*p.y+28.*p.x+t+1.9*sin(18.*p.x-22.*p.y));
    float lavis=jpBain(vec3(p.xy*3.,.24*t));
    return normalize(vec3(-v.xy+vec2(.056*ride,.044*lavis),abs(v.z)+.058*ride+.087*lavis));
}

vec4 jpGlacis(vec4 eau,vec3 p,vec3 v,vec3 rayon,int mat,float t,bool flaque){
    float voile=jpBain(vec3(p.xy*vec2(1.7,2.4),t*.08));
    vec3 reflet=mix(vec3(.64,.74,.92),vec3(.99,.97,.99),smoothstep(.13,.25,voile));
    if(mat>=0){
        reflet=vec3(.51,.43,.58);
        if(mat==5) reflet=vec3(.39,.55,.47);
        if(mat==2) reflet=vec3(.38,.47,.68);
        if(mat==1) reflet=vec3(.62,.42,.46);
        if(mat==3) reflet=vec3(.85,.76,.76);
        if(mat==10) reflet=vec3(1.,.76,.39);
        reflet+=.09*voile;
    }
    float part=(flaque?.83:.44)*(1.-.77*abs(v.z))*(.91+.09*rayon.z);
    eau.rgb=mix(eau.rgb,reflet,part);
    return eau;
}

// Les vraies crêtes et les teintes de haut-fond viennent des formes de la mer.
// Quelques traits de lumière s'éloignent de leur crête, sans répéter la vague.
vec4 jpMer(vec3 p,vec3 n,vec3 v,vec3 teinte,float pix,float t,float ombre){
    vec3 ecume=vec3(1.,.973,.918);
    float rasant=1.-abs(dot(v,n));
    if(abs(n.z)<.55){
        float profondeur=jpPositif(-p.z/6.);
        float surface=1.-smoothstep(.0,.066+pix,abs(p.z+.033+.035*sin(3.*p.x+2.7*p.y+t)));
        float trait=jpEcume(vec2(p.x+p.y,p.z*.7),t,pix)*.25;
        vec3 c=mix(vec3(.203,.819,.825),vec3(.068,.417,.641),profondeur);
        c=mix(c,teinte,.23)+.057*jpBain(vec3(p.xy*.41,p.z+.05*t));
        return vec4(mix(c,ecume,max(trait,.87*surface)),.34+.16*profondeur+.47*surface);
    }
    vec2 mer=vec2(dot(p.xy,vec2(.89,.46)),dot(p.xy,vec2(-.46,.89)));
    float creux=jpBain(vec3(mer*vec2(.49,.85),t*.09));
    float courant=sin(mer.y*4.8+.79*sin(mer.x*1.35+.4*t)+.99*creux+1.23*t);
    float rive=smoothstep(.35,.68,teinte.r);
    float ciel=jpPositif(.42*rasant+.54*smoothstep(.05,.17,n.x+.12*creux));
    vec3 turquoise=teinte*vec3(.76,1.083,1.127)+vec3(.016,.039,.037);
    vec3 c=mix(turquoise,vec3(.594,.938,.909),ciel*.64);
    c=mix(c,vec3(.127,.419,.642),.42*ombre+.085*smoothstep(.13,.21,-creux));
    float rides=jpEcume(mer,t,pix);
    float dentelle=1.-smoothstep(.0,.046+pix*2.,abs(courant+.39*creux));
    float roule=smoothstep(.043,.142,p.z+.077*creux);
    float liseron=jpPositif(rides*.80+dentelle*(.055+.42*roule)+.23*roule);
    float reflet=dot(reflect(-v,n),normalize(JSoleil));
    float or_=smoothstep(.57,.98,reflet);
    float eclats=smoothstep(.67,.89,courant+.59*creux+.21*n.x);
    eclats*=1.-smoothstep(.016,.072+pix*.96,abs(sin(mer.y*9.1+.92*sin(mer.x*2.9)+creux+1.6*t)));
    float orFin=jpPositif(.22*or_+(.86+.4*or_)*eclats);
    c=mix(c,ecume,liseron);
    c=mix(c,vec3(1.,.903,.628),orFin);
    return vec4(c,jpPositif(.56+.248*rasant-.15*rive+.36*liseron+.48*orFin));
}
