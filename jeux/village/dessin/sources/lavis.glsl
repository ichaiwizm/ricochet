// Fonctions communes à l'afficheur et à Encre.metal. Les couleurs sont celles du papier, en sRGB.
float jpPositif(float a) { return clamp(a,0.,1.); }
float jpCarre(float a) { return a*a; }
float jpSuite(vec2 p) {
    vec3 a = fract(vec3(p.x,p.y,p.x)*vec3(.1031,.1030,.0973));
    a += dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}

vec2 jpOcta(vec3 n) {
    vec2 p = n.xy / max(.0001,abs(n.x)+abs(n.y)+abs(n.z));
    if (n.z < 0.) p = (1.-abs(p.yx)) * (step(vec2(0.),p)*2.-1.);
    return p*.5+.5;
}
vec3 jpNormale(vec2 code) {
    vec2 p = code*2.-1.;
    vec3 n = vec3(p,1.-abs(p.x)-abs(p.y));
    float a = max(-n.z,0.);
    n.x += n.x < 0. ? a : -a;
    n.y += n.y < 0. ? a : -a;
    return normalize(n);
}

vec3 jpVent(vec3 p,float souplesse,float t) {
    float souffle=.031*sin(2.07*t + dot(p,vec3(-.74,-.45,.81)));
    souffle += .011*sin(4.12*t + dot(p,vec3(-1.18,.59,2.7)));
    return p + souplesse*souffle*vec3(1.,.51,.21);
}

vec3 jpPapier(vec2 uv, float pluie) {
    vec2 d = uv-.5;
    float bord = dot(d,d);
    if(JPClimat==2) return JPapier+vec3(.039,.015,.003)*(.51-.56*d.y)-bord*vec3(.116,.097,.060);
    if(JPClimat==1) return JPapier+.009-(.063+.073*bord)*bord;
    return JPapier+pluie*vec3(-.013,-.002,.021)
           +.013-(.042+.117*bord)*bord;
}

// Deux nappes de pigment. L'auréole foncée s'arrête sur le front du lavis.
// Les formes viennent de grands gestes continus dans l'espace de l'objet.
float jpBain(vec3 p) {
    vec3 q = vec3(dot(p,vec3(2.82,-.77,1.23)),dot(p,vec3(-1.31,3.54,1.93)),dot(p,vec3(.34,-2.14,3.84)));
    vec3 vagues=sin(q);
    return .53*sin(q.x+vagues.y+.6*vagues.z)+.28*vagues.y+.19*vagues.z;
}
float jpLavis(float a,float pix) {
    float e = min(.24,.018+pix*2.7);
    return .053*smoothstep(.22-e,.22+e,a) - .035*smoothstep(.4-e,.4+e,-a)
        - .039*(1.-smoothstep(.0,e*1.72,abs(a-.22)))*(.018/e+.18);
}

// Chaque fréquence est fixée à la forme. Seules leurs parts changent au zoom.
float jpGriffure(vec3 p, float e) {
    float u=dot(p,vec3(1.,.76,.49));
    float v=dot(p,vec3(-.55,-.84,1.));
    float bande=sin(.63*u+.81*v+.85*sin(.42*v-.35*u))+.45*sin(1.43*v-.41*u);
    u+=.23*sin(.46*v-.24*u)+.088*sin(1.29*v+u);
    float phase=u+.058*sin(3.*v+sin(u))+.012*sin(8.*v);
    float d=abs(fract(phase)-.5);
    float trait=1.-smoothstep(.012,.065+e,d);
    return trait*smoothstep(.35,1.08,bande)*min(1.,.105/e);
}
float jpHachures(vec3 p,float pix) {
    float octave=log2(max(.00001,7.3*pix));
    float e=exp2(floor(octave));
    return mix(jpGriffure(p/e,pix/e),jpGriffure(p/(2.*e),pix/(2.*e)),smoothstep(.0,1.,fract(octave)));
}

float jpPression(vec3 p) {
    return .85+.15*sin(dot(p,vec3(9.3,-7.2,11.4))+sin(dot(p,vec3(31.,37.,-18.))))
              +.095*sin(dot(p,vec3(23.,17.,-11.)));
}

// Effet « tons ». La lumière bascule en deux marches au lieu de glisser, et sa bordure garde la chaleur du soleil.
float jpTons(float e,int m){
    if(JPEffetTons.x+JPEffetTons.y<=0. || m==5 || m==8 || m==10) return e;
    float demi=.34+.30*JPEffetTons.y;                     // plus le second seuil est haut, plus le demi-ton est large
    float franc=.46*smoothstep(.10,.27,e)+.54*smoothstep(demi-.05,demi+.13,e);   // une marche plus raide découpe en dents le bord de la carte du soleil
    return mix(e,franc,JPEffetTons.x);
}
vec3 jpLisiere(vec3 c,float e,int m){
    if(JPEffetTons.z<=0. || m==5 || m==8 || m==10) return c;
    float rase=smoothstep(.12,.30,e)*(1.-smoothstep(.42,.70,e));
    return c*(1.+JPEffetTons.z*rase*vec3(.13,.015,-.11));
}

// Les maquettes qui fournissent un nuancier gardent les mêmes formes et ombres.
float jpNuit(float t){
    float jour=.5-.5*cos(6.2831853*t/max(1.,JPAir.z));
    return JPAir.z>0. ? mix(JPAir.y,1.,smoothstep(.15,.83,jour)) : JPAir.y;
}
vec3 jpVoile(float nuit){
    return mix(JPHorizon,mix(JPZenith,vec3(.31,.28,.46),.4),nuit);
}
vec3 jpAzur(vec3 d,float t){
    float nuit=jpNuit(t);
    float pente=smoothstep(-.09,.73,d.z);
    vec3 haut=mix(JPZenith,vec3(.043,.061,.16),nuit);
    vec3 ciel=mix(jpVoile(nuit),haut,sqrt(pente));
    float face=jpPositif(dot(d,normalize(JSoleil)));
    ciel+=JPLumiere*pow(face,13.)*.14*(1.-nuit);
    float matin=4.*nuit*(1.-nuit);
    ciel=mix(ciel,vec3(.97,.512,.387),matin*(1.-smoothstep(.02,.46,abs(d.z)))*.57);
    return ciel;
}
vec3 jpIllustrer(vec3 p,vec3 n,vec3 v,vec3 pigment,int m,float pix,float ombre,float mouille,float ciel,float t) {
    float nuit=jpNuit(t);
    float grain=JPDessin.z;
    float bain=grain>.001 ? jpBain(p*1.13) : 0.;
    float incidence=dot(n,normalize(JSoleil));
    float a=incidence+.063*bain*grain;
    float aplats=.46*smoothstep(-.18,-.045,a)+.54*smoothstep(.31,.45,a);
    float modele=jpPositif(.30+.70*a);
    float brut=mix(aplats,modele,JPDessin.y)*(1.-ombre*.91), eclaire=jpTons(brut,m);
    float voute=.5+.5*n.z;
    // Matière 14, la peau. Le sang garde l'ombre rosée là où le bleu du ciel la rendrait grise.
    bool peau=m==14;
    vec3 sombre=pigment*(peau?mix(JPOmbre,vec3(.92,.71,.66),.86):JPOmbre)*(.85+.22*voute);
    vec3 clair=pigment*JPLumiere*1.109;
    vec3 c=jpLisiere(mix(sombre,clair,eclaire),brut,m);
    vec3 reflet=reflect(-v,n);
    float bord=jpCarre(1.-abs(dot(n,v)));
    // Le liseré vient surtout de la voûte, le dessous reçoit la couleur du sol.
    c+=pigment*vec3(.116,.073,.046)*max(0.,-n.z);
    c+=.25*JPMatiere.y*bord*JPLumiere*(.24+.76*voute)*(.44+.56*eclaire);
    if(grain>.001) c+=grain*jpLavis(bain,pix)*(.4+.6*pigment);
    if(JPMatiere.z>.001 && m!=5 && m!=4)
        c=mix(c,JPEncre,.36*JPMatiere.z*jpHachures(p,pix)*(1.-eclaire)*smoothstep(-.6,.25,bain));
    if(m==5) c+=pigment*vec3(.16,.18,.05)*jpPositif(-incidence)*(1.-ombre);
    if(m==6 || m==12 || m==2 || mouille*ciel>.01) {
        float refletDur=pow(jpPositif(dot(reflet,normalize(JSoleil))),m==6?46.:19.);
        float lustre=1.-smoothstep(.08,.27,abs(reflet.z-.56));
        float speculaire=(m==6 ? .67 : (m==12 ? .85 : .105))*JPMatiere.x;
        vec3 vernis=mix(JPLumiere,pigment,m==6?.6:.07);
        c+=speculaire*(refletDur*.74+.39*lustre+.26*bord)*vernis*(1.-.86*ombre);
        if(m==6){
            float fenetre=.5+.5*sin(5.*reflet.x-3.1*reflet.y+1.5*reflet.z);
            c*=1.+speculaire*(.25*fenetre-.18);
            c+=vernis*speculaire*.18*smoothstep(.82,.99,fenetre);
            // Métal poli. Les ouvertures claires se reflètent entre deux pans plus sombres.
            float miroir=smoothstep(.72,1.35,JPMatiere.x);
            if(miroir>.0){
                float champ=dot(reflet,normalize(vec3(.86,.153,.44)));
                float baie=smoothstep(-.86,-.47,champ)*(1.-smoothstep(-.12,.10,champ));
                float jour=smoothstep(.59,.87,champ);
                float coupe=1.-smoothstep(.018,.062+min(.06,pix),abs(reflet.z+.26));
                float force=.41+.82*baie+.61*jour+.19*voute+.28*refletDur;
                vec3 poli=pigment*force*(.69+.38*modele);
                poli+=JPLumiere*(.23*coupe+.083*baie+.33*refletDur+.12*bord);
                c=mix(c,poli*(1.-.49*ombre),.89*miroir);
            }
        }
    }
    vec3 nocturne=pigment*(peau?vec3(.385,.345,.485):vec3(.293,.362,.589))*(.53+.33*voute+.28*eclaire);
    nocturne+=vec3(.027,.043,.088)*voute;
    c=mix(c,nocturne,nuit);
    if(mouille*ciel>.01 && n.z>.1){
        float masque=smoothstep(-.48,.5,bain+sin(11.*p.y+2.*p.x)*.04);
        float nappe=mouille*ciel*jpPositif(n.z)*(.25+.75*masque);
        c=mix(c,jpAzur(reflet,t),nappe*(.23+.46*bord));
    }
    if(m==10){
        vec3 allume=mix(pigment,vec3(1.,.743,.372),.36);
        c=mix(c,allume,.71+.29*nuit)+.14*allume*jpPositif(dot(n,v));
    }
    return c;
}

vec3 jpPeinture(vec3 p,vec3 n,vec3 v,vec3 teinte,int m,float pix,float ombre,float mouille,float ciel,float t) {
    if(JPStyle) return jpIllustrer(p,n,v,teinte,m,pix,ombre,mouille,ciel,t);
    float a=dot(n,normalize(JSoleil));
    float bain=jpBain(p),detail=bain;
    if(pix<.037){
        detail=jpBain(p*3.86+vec3(.17,-.41,.63));
        bain+=.21*detail*(1.-smoothstep(.007,.037,pix));
    }
    float clair=.45*smoothstep(-.19,-.05,a+.08*bain)+.55*smoothstep(.33,.51,a+.08*bain);
    float encre=jpPositif(.86*ombre+.65*(1.-clair)-.07);
    float brut=clair*(1.-ombre*.77), ton=jpTons(brut,m);
    vec3 pale=teinte*vec3(.985,.965,.923)+vec3(.079,.080,.078);
    vec3 fonce=teinte*vec3(.597,.565,.721)+JLilas*.354;
    vec3 c=mix(fonce,pale,ton);
    c=jpLisiere(mix(c,teinte*vec3(.57,.48,.68)+JLilas*.39,encre*.32),brut,m);
    c+=jpLavis(bain,pix);
    if(JPClimat==1){
        // Des ocres chaudes sur le versant au soleil, des blancs francs à la chaux.
        float blanc=smoothstep(.71,.91,min(teinte.r,min(teinte.g,teinte.b)));
        float or_=smoothstep(.42,.91,a+.08*bain)*(1.-blanc);
        vec3 pur=teinte+.104*(teinte-dot(teinte,vec3(.27,.58,.15)));
        vec3 jour=pur*vec3(1.,.992,.966)+vec3(.092,.083,.086);
        jour+=or_*vec3(.049,.016,-.026)+blanc*vec3(.011,.026,.045);
        vec3 violet=pur*vec3(.595,.567,.731)+vec3(.611,.515,.755)*.372;
        float soleil=jpPositif(.52*smoothstep(-.23,-.04,a+.075*bain)+.48*smoothstep(.26,.46,a+.075*bain));
        float recu=soleil*(1.-.91*ombre);
        c=jpLisiere(mix(violet,jour,jpTons(recu,m)),recu,m)+jpLavis(bain,pix);
        if(m==10) return mix(teinte,vec3(1.,.86,.45),.59)+vec3(.14,.11,.08)*max(0.,dot(n,v));
    }
    if(JPClimat==2){
        float rose=smoothstep(3.,16.,p.z+1.5*bain)*(.23+.77*ton);
        float couchant=jpPositif(.22+.57*ton+.12*rose);
        vec3 nuit=teinte*vec3(.53,.56,.67)+JLilas*.31;
        vec3 cuivre=teinte*vec3(.94,.77,.71)+vec3(.128,.098,.155);
        c=mix(nuit,cuivre,couchant)+jpLavis(bain,pix)*.76;
        float doux=jpPositif(.48+.43*a+.065*bain);
        float soleil=doux*(1.-.85*ombre);
        vec3 neige=mix(vec3(.635,.696,.873),vec3(.985,.946,.933),.12+.87*soleil);
        rose=smoothstep(3.,16.,p.z+1.5*bain)*(.23+.77*soleil);
        neige=mix(neige,vec3(.994,.787,.752),.51*rose);
        if(m==11) return neige*.83+.17*teinte+jpLavis(bain,pix)*.36;
        if(m==10) return mix(teinte,vec3(1.,.694,.31),.72)+vec3(.13,.12,.09)*max(0.,dot(n,v));
        float pose=mouille*ciel*smoothstep(.72,.93,n.z+.11*bain);
        if(m==0 || m==1 || m==2 || m==5 || m==6 || m==7 || m==9)
            c=mix(c,neige,.37*pose);
    }
    if(m==12){
        float regard=1.-abs(dot(v,n));
        float eclair=dot(reflect(-v,n),vec3(.31,.28,.84))+.22*bain;
        float givre=smoothstep(.52,.61,eclair)+.46*smoothstep(.17,.24,detail);
        vec3 frais=mix(vec3(.292,.51,.698),teinte,.62+.24*ton);
        frais=mix(frais,vec3(.408,.527,.76),.35*ombre);
        float fente=1.-smoothstep(.01,.033+5.*pix,abs(bain-.31+detail*.27));
        c=mix(frais,vec3(.89,.96,.99),jpPositif(.16*givre+.39*fente+.24*regard));
        return c;
    }
    if (JPClimat==0 && m==0) c=mix(c,c*vec3(.75,.79,.92)+vec3(.015,.023,.079),ciel*mouille*.94);
    if (m==10) return mix(teinte,vec3(1.,.72,.33),.62)+vec3(.08,.14,.12)*max(0.,dot(n,v));
    if (m!=5 && m!=4 && encre+.19*bain>.27) {
        float ombrer=smoothstep(.27,.75,encre+.19*bain);
        ombrer*=.17+.83*smoothstep(-.05,.47,detail+.2*bain);
        float h=jpHachures(p,pix);
        c=mix(c,JEncre,h*ombrer*(m==3?.33:.45));
    }
    if (JPClimat==0 && mouille*ciel>.01 && n.z>.04 && (m==0 || m==2 || m==6 || m==1)) {
        // Une éclaircie sur le vernis, resserrée au bord de la flaque.
        vec3 axe=m==2?vec3(.56,.59,1.72):vec3(1.43,2.52,1.14);
        float nappe=jpBain(p*axe+vec3(0.,.006*t,1.7));
        float tache=nappe*.53+.32*bain+.15*detail;
        if(m==2) tache=.62*nappe+.18*bain-.056;
        float reflet=smoothstep(.09,.24,tache)*.22 + smoothstep(.40,.47,tache)*.54;
        float angle=1.-abs(dot(v,n));
        float eclat=mouille*ciel*smoothstep(.15,.80,n.z+.11)*
                     (m==2?.40:(m==1?.34:.65))*(.60+.56*angle);
        c=mix(c,vec3(.88,.94,.98),eclat*(.05+reflet));
    }
    return c;
}

// Trois crêtes fermées sur l'azimut. La brume laisse le papier affleurer.
vec3 jpLointain(vec3 fond,vec3 d,float part){
    if(part<=0.) return fond;
    vec2 axe=d.xy/max(.001,length(d.xy));
    if(JPClimat==1){
        float ouest=smoothstep(.05,.96,dot(axe,normalize(JSoleil.xy)));
        float haut=smoothstep(-.08,.54,d.z);
        vec3 ciel=mix(vec3(.992,.958,.937),vec3(.705,.848,.98),sqrt(haut));
        ciel=mix(ciel,vec3(1.,.798,.72),ouest*.64*(1.-smoothstep(.01,.45,d.z)));
        if(d.z<.21){
            // Au-dessous du voile pêche, deux pointes lointaines à fleur d'horizon.
            for(int i=0;i<2;++i){
                float k=float(i);
                vec3 lieu=vec3(axe*(1.9+.68*k),k*3.);
                float h=.062-.044*k+.04*jpBain(lieu)+.014*jpBain(lieu*3.2)+.003*jpBain(lieu*17.);
                float trait=1.-smoothstep(h-.003,h+.002,d.z);
                ciel=mix(ciel,vec3(.526,.629,.775),(.22+.13*k)*trait*smoothstep(h-.17,h,d.z));
            }
        }
        return mix(fond,ciel,part);
    }
    if(JPClimat==2){
        vec3 soir=mix(vec3(.99,.84,.807),vec3(.63,.679,.852),smoothstep(.0,.49,d.z));
        if(d.z<.51){
            for(int i=0;i<3;i++){
                float k=float(i);
                vec3 lieu=vec3(axe*(1.55+.45*k),k*3.);
                float hauteur=.228-.067*k+.112*jpBain(lieu)+.031*jpBain(lieu*4.)+.008*jpBain(lieu*15.);
                float crete=1.-smoothstep(hauteur-.003,hauteur+.003,d.z);
                vec3 montagne=mix(vec3(.81,.8,.913),vec3(.55,.614,.802),.38*k);
                montagne=mix(montagne,vec3(.99,.88,.886),.7*smoothstep(hauteur-.055,hauteur,d.z));
                soir=mix(soir,montagne,.79*crete*smoothstep(hauteur-.26,hauteur-.01,d.z));
            }
        }
        return mix(fond,soir,part);
    }
    vec3 ciel=mix(fond,vec3(.77,.83,.94),.66*smoothstep(-.06,.54,d.z));
    if(d.z>.3 || d.z<-.36) return mix(fond,ciel,part);
    for(int i=0;i<3;i++){
        float k=float(i);
        vec3 q=vec3(axe*(1.9+k*.64),k*3.1);
        float h=.139-.061*k+.081*jpBain(q)+.019*jpBain(q*5.)+.004*jpBain(q*21.);
        float bord=1.-smoothstep(h-.005,h+.004,d.z);
        vec3 ton=mix(vec3(.71,.71,.85),vec3(.58,.68,.77),k*.49);
        ciel=mix(ciel,ton,bord*(.14+.085*k)*smoothstep(h-.24,h,d.z));
    }
    return mix(fond,ciel,part);
}
// Les quatre voisins mesurent la place qui reste au pigment entre deux bords.
vec3 jpMine(vec3 c,float ligne,vec4 libre,float pix,int m){
    if(m==11) ligne*=.51;
    if(m==12) ligne*=.64;
    float epaisseur=min(libre.x+libre.z,libre.y+libre.w);
    float fin=1.-smoothstep(.06,1.05,epaisseur);
    float loin=smoothstep(.003,.052,pix);
    float mince=max(smoothstep(.0,.9,fin),loin*(m==5?.97:(m==1?.69:.29)));
    if(JPStyle) ligne*=max(JPDessin.x,.55*JPEffetTrait.x);   // un nuancier sans encre en reçoit peu, si le lieu la demande
    vec3 ton=mix(JPStyle?JPEncre:JEncre,c*vec3(.71,.69,.78),mince);
    if(JPEffetTrait.z>0.) ton=mix(ton,c*c*vec3(.60,.55,.68)+.18*(JPStyle?JPEncre:JEncre),.8*JPEffetTrait.z);   // la couleur de la matière, en plus sombre
    return mix(c,ton,ligne*(1.-.54*mince));
}
