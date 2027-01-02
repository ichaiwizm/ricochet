// Le papier garde sa découpe à distance. À pied, le rayon qui n'a
// rencontré aucune forme prolonge la surface de la mer au niveau zéro.
vec3 jpLarge(vec3 couleur,vec3 d,vec3 oeil,float t,float part){
    if(JPLointain.x<=0. || part<=0. || d.z>=0. || oeil.z<=.0) return couleur;
    float nuit=jpNuit(t);
    float h=max(.00001,-d.z);
    vec2 eau=oeil.xy+d.xy*(oeil.z/h);
    float proche=smoothstep(.0,.32,h);
    vec3 clair=mix(vec3(.29,.592,.677),vec3(.269,.726,.735),proche);
    vec3 sombre=mix(vec3(.10,.211,.321),vec3(.061,.173,.242),proche);
    vec3 mer=mix(clair,sombre,nuit);
    float lisse=1.-smoothstep(.0,.084,h);
    mer=mix(mer,jpVoile(nuit),.49*lisse);
    if(h>.027){
        // Les deux familles de reflets restent ancrées dans la mer. Ne garder
        // que les crêtes transversales au regard, jamais une ligne fuyante.
        vec2 q=vec2(dot(eau,vec2(.89,.46)),dot(eau,vec2(-.46,.89)));
        float fond=jpBain(vec3(q*vec2(.13,.21),.091*t));
        float creux=jpBain(vec3(q*vec2(.82,1.14),t*.17));
        float phase=q.y*6.4+.79*sin(q.x*1.35+.4*t)+.99*creux+1.23*t;
        float croise=q.x*5.7+.61*sin(q.y*1.64-.53*t)+1.4*fond-.96*t;
        float bris=sin(phase)+.63*fond+.35*creux;
        float brume=smoothstep(.046,.21,h);
        float seuil=.08+.21*(1.-brume);
        float reflet=(1.-smoothstep(.008,seuil,abs(bris)))*smoothstep(.15,.55,creux+.29*fond);
        float fil=(1.-smoothstep(.008,seuil,abs(sin(croise)+.62*creux)))*smoothstep(.08,.51,.29*fond-creux);
        float eclat=mix(reflet,fil,smoothstep(.32,.89,abs(dot(d.xy,vec2(.89,.46)))));
        mer+=vec3(.021,.055,.046)*fond*brume*(1.-nuit*.63);
        mer+=mix(vec3(.42,.35,.27),vec3(.095,.151,.22),nuit)*eclat*brume;
        mer=mix(mer,vec3(.35,.68,.78),.13*smoothstep(.3,.75,creux+.75*fond)*brume*(1.-nuit));
    }
    return mix(couleur,mer,smoothstep(.0,.009,h)*part*JPLointain.x);
}

// Les volumes du large sont attachés à la direction du regard. Deux octaves
// successives ne partagent ni leurs axes ni la taille de leurs cellules.
float jpNappeLarge(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    float a=mix(jpSuite(i),jpSuite(i+vec2(1.,0.)),f.x);
    float b=mix(jpSuite(i+vec2(0.,1.)),jpSuite(i+vec2(1.,1.)),f.x);
    return mix(a,b,f.y);
}
vec2 jpTourLarge(vec2 q){
    return vec2(1.63*q.x+1.31*q.y,1.63*q.y-1.31*q.x)+vec2(6.7,1.3);
}
// Nuages d'été. La base est plate au loin et les bouquets prennent une
// tranche de soleil du côté haut. Le vent les déplace dans le même ciel.
vec3 jpCumulus(vec3 ciel,vec3 d,float t,float nuit){
    float matin=4.*nuit*(1.-nuit);
    float jour=1.-nuit;
    float glisse=6.2831853*t/max(1.,JPAir.z);
    vec2 vent=vec2(.14*sin(glisse),.09*cos(glisse));
    vec2 q=d.xy*(2.84/(.52+d.z))+vent;
    float masse=jpNappeLarge(q);
    vec2 etage=jpTourLarge(q)+.34*vent;
    float bosse=jpNappeLarge(etage);
    vec2 couche=jpTourLarge(etage);
    float pli=jpNappeLarge(couche+vent*.31);
    vec2 haut=jpTourLarge(couche);
    float bout=jpNappeLarge(haut)+.41*jpNappeLarge(jpTourLarge(haut));
    float nuage=.59*masse+.265*bosse+.136*pli+.072*bout;
    nuage-=.39*smoothstep(.256,.697,d.z)+.17*(1.-smoothstep(.0,.11,d.z));
    float place=smoothstep(.553,.569,nuage);
    vec2 soleilHaut=-.15*d.xy+.059*JSoleil.xy;
    float contre=jpNappeLarge(q+soleilHaut);
    float contreBosse=jpNappeLarge(jpTourLarge(q+soleilHaut*.66)+.34*vent);
    float relief=3.6*(masse-contre)+2.4*(bosse-contreBosse)+.78*(pli-.51)+.67*(bout-.7);
    float bord=(1.-smoothstep(.565,.605,nuage))*(.40+.6*smoothstep(-.4,.15,relief));
    float soleil=jpPositif(.23+.41*smoothstep(-.37,.32,relief)+.22*smoothstep(.068,.125,relief)+.61*bord);
    vec3 teinte=mix(vec3(.602,.741,.871),vec3(1.05,1.027,.963),soleil);
    teinte=mix(teinte,vec3(.125,.162,.287)+soleil*vec3(.092,.127,.148),nuit);
    teinte+=matin*vec3(.296,.082,-.042)*(.51+.49*soleil);
    float bleute=smoothstep(.012,.65,d.z)*jour;
    vec3 bleu=mix(vec3(.49,.806,.926),vec3(.16,.405,.738),sqrt(bleute));
    ciel=mix(ciel,bleu,.85*jour*smoothstep(-.023,.197,d.z));
    if(nuit>.5 && d.z>.05){
        // Une étoile par case au plus, dans le ciel entre les nuages.
        vec2 e=d.xy*(46./(1.+d.z));
        vec2 k=floor(e);
        float rare=jpSuite(k+vec2(17.,5.));
        vec2 place0=vec2(.25)+.5*vec2(jpSuite(k+vec2(3.,71.)),jpSuite(k+vec2(53.,29.)));
        float point=1.-smoothstep(.02,.055+.05*jpPositif(rare*6.-5.),length(e-k-place0));
        ciel+=vec3(.72,.77,.86)*point*smoothstep(.72,.98,rare)*smoothstep(.5,1.,nuit)*smoothstep(.05,.32,d.z);
    }
    return mix(ciel,teinte,place*(.89+.10*jour)*smoothstep(.01,.14,d.z));
}

// Deux rangs de caps séparés par des passes. Le même profil se lit de part
// et d'autre du nord sans couture de panorama ni plan tourné vers l'œil.
vec3 jpCaps(vec3 ciel,vec3 d,float nuit){
    if(d.z>.255) return ciel;
    vec2 arc=d.xy/max(.01,length(d.xy));
    vec2 q=arc*5.3+vec2(1.1,3.8);
    float grand=jpNappeLarge(q);
    float pres=jpNappeLarge(jpTourLarge(q));
    float bois=jpNappeLarge(arc*44.);
    float cime=jpNappeLarge(arc*124.);
    float loin=.19*grand+.088*pres+.028*bois+.009*cime-.082;
    float rive=.114*jpNappeLarge(arc*8.4)+.03*pres+.017*bois+.006*cime-.064;
    float matin=4.*nuit*(1.-nuit);
    float air=1.-smoothstep(.0,.11,d.z);
    vec3 brume=mix(vec3(.667,.799,.84),vec3(.245,.336,.465),nuit);
    brume+=matin*vec3(.21,.068,.024);
    vec3 mont=mix(vec3(.326,.552,.749),vec3(.092,.142,.263),nuit);
    mont=mix(mont,brume,.25+.43*air);
    vec3 cote=mix(vec3(.128,.41,.497),vec3(.044,.088,.155),nuit);
    cote=mix(cote,brume,.12+.17*air+.06*bois);
    float ports=smoothstep(.72,.82,jpNappeLarge(arc*271.))*smoothstep(.011,.026,rive);
    cote+=vec3(.96,.587,.261)*nuit*ports*(1.-smoothstep(.0008,.0032,abs(d.z-.005)));
    ciel=mix(ciel,mont,smoothstep(-.0025,.0025,loin-d.z));
    ciel=mix(ciel,cote,smoothstep(-.0016,.0016,rive-d.z));
    return ciel;
}

// Plan d'eau calme à l'altitude zéro. Les couleurs viennent du même nuancier que la rive.
vec3 jpFondRive(vec3 d,float t,float part){
    float nuit=jpNuit(t);
    vec3 haut=mix(JPPapier,vec3(.066,.296,.341),nuit);
    if(part<=.0) return haut;
    vec3 ciel=jpAzur(d,t);
    if(d.z<.0){
        // À hauteur d’œil la mer continue au-delà du plan jusqu'à l'horizon.
        float distanceHorizon=smoothstep(.0,.149,-d.z);
        ciel=mix(ciel,mix(JPPapier,vec3(.044,.211,.287),nuit),distanceHorizon*.81);
        if(JPEffetLittoral.x>0.){
            // La ligne d'horizon est celle de l'eau, jamais la couleur du papier.
            vec3 mer=mix(vec3(.32,.653,.796),vec3(.403,.717,.746),distanceHorizon);
            vec3 sombre=mix(vec3(.146,.241,.374),vec3(.058,.226,.286),distanceHorizon);
            mer=mix(mer,sombre,nuit);
            mer+=vec3(.204,.057,.032)*(4.*nuit*(1.-nuit))*(1.-distanceHorizon);
            vec2 arc=d.xy/max(.01,length(d.xy));
            float pres=jpNappeLarge(arc*8.4);
            float onde=jpBain(vec3(arc*23.,d.z*738.+t*.42));
            float port=smoothstep(.69,.85,jpNappeLarge(arc*271.+vec2(.66*onde,.0)));
            float cote=smoothstep(.38,.72,pres)*(1.-smoothstep(.0,.043,-d.z));
            mer*=1.-.19*cote;
            mer+=vec3(.45,.216,.107)*nuit*port*cote*(.49+.51*onde);
            ciel=mix(ciel,mer,JPEffetLittoral.x);
        }
    }else if(JPEffetLittoral.x>0.){
        vec3 large=jpCumulus(ciel,d,t,nuit);
        ciel=mix(ciel,jpCaps(large,d,nuit),JPEffetLittoral.x);
    }else{
        vec3 q=d*vec3(3.2,3.2,9.3)+vec3(.012*t,.004*t,0.);
        float couche=jpBain(q)+.39*jpBain(q*2.35)+.12*jpBain(q*6.2);
        float voile=smoothstep(.31,1.04,couche)*smoothstep(.013,.083,d.z);
        vec3 eclat=mix(vec3(1.,.945,.84),vec3(.35,.391,.538),nuit);
        ciel=mix(ciel,eclat,voile*(.47-.29*nuit));
    }
    return mix(haut,ciel,part);
}

vec3 jpBrumeBasse(vec3 col,vec3 p,vec3 v,float nuit,float t){
    float densite=JPBassin.y*nuit*(1.-smoothstep(.06,1.93,p.z));
    if(densite<.001) return col;
    // Intégrer deux couches à des hauteurs distinctes dans la direction du regard.
    vec2 pente=v.xy/max(v.z,.31);
    vec2 a=p.xy+pente*max(.0,.68-p.z);
    vec2 b=p.xy+pente*max(.0,1.54-p.z);
    float fond=jpBain(vec3(a*vec2(.157,.173)+vec2(.008*t,.014*t),.021*t));
    float fil=jpBain(vec3(b*vec2(.211,.32)+vec2(.016*t,.022*t),.029*t));
    float meche=jpBain(vec3(a*vec2(.42,.39)+vec2(.022*t,.031*t),.046*t));
    float brume=smoothstep(-.79,.9,.76*fond+.4*fil+.18*meche+.195);
    vec3 air=JPPapier*vec3(.69,1.04,.89);
    if(JPEffetLittoral.y>0.){
        // Un banc de brume couvre plusieurs arches du quai. Les mèches
        // courtes se détachent devant, sans bandes périodiques en vue haute.
        float houle=jpNappeLarge(b*.065+vec2(.003*t,.009*t));
        float volute=jpNappeLarge(jpTourLarge(a*.124)+.26*vec2(fond,fil));
        float voile=smoothstep(.18,.92,.58*houle+.35*volute+.10*meche+.054);
        brume=mix(brume,.53*voile+.055,JPEffetLittoral.y);
        air=mix(air,vec3(.235,.528,.559),JPEffetLittoral.y);
    }
    return mix(col,air,densite*(.04+.63*brume));
}

// Les papiers diffusent la lumière sur leur épaisseur. Les autres matières
// conservent leur teinte sous un ciel bleu et le soleil rasant sur leur bord.
vec3 jpMatiereRive(vec3 col,vec3 p,vec3 n,vec3 v,vec3 pigment,int m,float ombre,float t){
    float nuit=jpNuit(t);
    float face=jpPositif(dot(n,v));
    if(m==10){
        float rouge=1.-smoothstep(.34,.52,pigment.g);
        float vitre=smoothstep(.64,.76,pigment.g);
        vec3 feu=mix(vec3(1.,.836,.64),vec3(1.,.462,.352),rouge);
        feu=mix(feu,vec3(1.,.91,.73),nuit*.77);
        feu+=vec3(.11,.18,.23)*jpCarre(face)-.085*(1.-face);
        vec3 papier=mix(vec3(.949,.825,.664),vec3(1.,.834,.665),nuit);
        papier+=vec3(.09,.04,.021)*sin(p.z*3.1+1.6)*.18;
        return mix(feu,papier,vitre);
    }
    float soleil=jpPositif(dot(n,normalize(JSoleil)))*(1.-ombre);
    float air=jpPositif(.42+.58*n.z);
    vec3 haut=mix(vec3(.067,.093,.132),vec3(.197,.154,.108),soleil);
    vec3 jour=col*(.91+.13*soleil-.21*ombre)+haut*air*(.34+.31*soleil);
    // Le quai clair renvoie le jour dans les faces à l'ombre : la pierre y reste chaude, la tuile bleue et le bois rouge.
    if(m!=14) jour+=pigment*vec3(.30,.245,.215)*JPEffetFoyers.x*(1.-soleil)*(1.-.62*air);
    if(m==5) jour+=vec3(.136,.102,.127)*soleil;
    if(m==1) jour+=vec3(.033,.014,.006)*soleil;
    float bord=jpCarre(1.-face)*air;
    vec3 bleu=pigment*vec3(.28,.355,.474)*(.52+.28*air+.23*soleil);
    bleu+=air*vec3(.003,.018,.034)+bord*vec3(.04,.087,.119);
    if(m==5 || m==1) bleu+=pigment*vec3(.16,.095,.013)*(.35+.65*soleil);
    return mix(jour,bleu,nuit);
}

// Sous les avant-toits, le sol renvoie la lumière du jour dans le bois et
// les visages. Le vernis attrape un reflet plus étroit que le tissu et le mur.
vec3 jpSousToit(vec3 col,vec3 pigment,vec3 n,vec3 v,int m,float couvert,float ombre,float nuit){
    float jour=1.-nuit;
    float face=jpPositif(dot(n,v));
    float incidence=dot(n,normalize(vec3(JSoleil.xy,.37)));
    float ciel=jpPositif(.54+.46*n.z);
    float baie=jpPositif(.40+.42*incidence+.18*n.z);
    float ouvre=jpPositif(ombre+.42*(1.-baie));
    float poids=JPEffetFoyers.x*ouvre*(.075+.925*couvert);
    vec3 bas=vec3(.348,.217,.151);
    vec3 haut=vec3(.43,.385,.31);
    vec3 retour=mix(bas,haut,ciel)*(.46+.75*baie+.22*face);
    vec3 rebond=retour*pigment+vec3(.027,.016,.009)*ciel;
    col+=rebond*poids*(.58+.42*jour)*(1.-.24*jour*ciel);
    // La nuit, les lanternes d'une pièce se renvoient d'un mur à l'autre. Un
    // enduit loin d'elles garde leur chaleur au lieu de tourner au gris.
    col+=pigment*vec3(.325,.213,.113)*JPEffetFoyers.x*couvert*nuit*(.66+.20*ciel+.14*face);
    if(JPEffetFoyers.z>0. && (m==1 || m==6 || m==12 || m==2)){
        vec3 r=reflect(-v,n);
        float eclat=jpPositif(dot(r,normalize(vec3(JSoleil.xy,.68))));
        float poli=(m==1?.21:(m==2?.11:.64));
        float vernis=pow(eclat,m==1?13.:36.)+.25*jpCarre(1.-face)*ciel;
        col+=vec3(1.,.844,.63)*JPEffetFoyers.z*poli*vernis*mix(.28,1.,couvert)*(.36+.64*jour);
    }
    return col;
}

// Dans le miroir, seuls les grands plans et les ouvertures continuent à se lire.
vec4 jpRefletRive(vec3 pigment,vec3 n,int m,float t){
    float nuit=jpNuit(t);
    float soleil=jpPositif(.35+.65*dot(n,normalize(JSoleil)));
    vec3 c=pigment*mix(.65*JPOmbre,JPLumiere,soleil);
    c=mix(c,pigment*vec3(.18,.27,.39),nuit);
    if(m==10) c=mix(pigment,vec3(1.,.75,.41),.66+.23*nuit);
    return vec4(c,1.);
}

vec3 jpEauDormante(vec3 p,vec3 v,vec3 teinte,vec4 retour,float souffle,float t,float ombre,float part,float vague,float ride,float pix,float demiMer){
    float nuit=jpNuit(t);
    float fresnel=jpCarre(1.-jpPositif(v.z));
    float fond=jpBain(vec3(p.xy*vec2(.136,.161),t*.008));
    if(JPEffetLittoral.y>0.){
        vec2 creux=p.xy*.12+vec2(.3*vague,.07*ride);
        float nappes=jpNappeLarge(creux)+.43*jpNappeLarge(jpTourLarge(creux))-.70;
        fond=mix(fond,nappes,JPEffetLittoral.y);
    }
    float profondeur=jpPositif(.35-.32*fond+.035*vague+.21*ombre);
    vec3 bassin=mix(JPPapier,teinte,profondeur);
    vec3 jour=bassin*(1.-vec3(.143,.132,.071)*ombre)+vec3(.063,.045,.028)*(1.-profondeur);
    vec3 nuitEau=bassin*vec3(.115,.345,.406)*(1.-.084*ombre);
    vec3 col=mix(jour,nuitEau,nuit);
    float soir=4.*nuit*(1.-nuit);
    // Le soir, le large reste vert et profond. Le cuivre du ciel n'y prend que sur les rides.
    col=mix(col,vec3(.93,.52,.33),soir*(.14-.10*JPEffetLittoral.y));
    col*=1.-soir*JPEffetLittoral.y*vec3(.30,.13,.06);
    float fin=1.-smoothstep(.013,.079,pix);
    float point=smoothstep(.82,.99,vague*.53+ride*.47);
    col+=mix(JPLumiere,JPZenith,nuit)*point*fin*(.171-.105*nuit)*(1.-.84*ombre);
    float lueur=smoothstep(.58-.35*nuit,.97-.35*nuit,retour.r)*retour.a;
    vec3 cuivre=mix(vec3(1.,.784,.63),vec3(1.,.683-.03*JPEffetLittoral.y,.522-.16*JPEffetLittoral.y),nuit);
    float reflet=JPBassin.x*retour.a*mix(.061,.32,fresnel);
    reflet*=1.-nuit*.22;
    // Depuis le quai, une façade éclairée se pose sur l'eau sombre.
    float rive=JPEffetLittoral.y*part*nuit;
    reflet+=rive*retour.a*.34*fresnel;
    col=mix(col,retour.rgb,jpPositif(reflet));
    // Par temps clair, des variations de profondeur traversent les reflets.
    float clair=jpBain(vec3(p.xy*vec2(.143,.24)+vec2(.012*t,.021*t),.013*t));
    col+=vec3(.064,.046,.039)*(.7*clair+.65*fond)*(1.-nuit)*(1.-.72*JPEffetLittoral.y);
    if(JPEffetLittoral.y>0.){
        // Une vague vue de profil ne dessine pas de rayure fuyante.
        float vagueRegard=smoothstep(.22,.71,abs(v.y));
        float croise=sin(p.x*19.7-2.8*p.y+1.36*t+2.6*vague+1.42*clair);
        float ecailles=smoothstep(.69,.97,.59*mix(croise,ride,vagueRegard)+.43*vague+.17*clair);
        ecailles*=fin*(1.-ombre*.77)*(.51+.49*smoothstep(.016,.14,abs(v.z)));
        col+=JPEffetLittoral.y*(vec3(-.052,.014,.021)+vec3(.25,.23,.197)*ecailles)*(1.-.84*nuit);
        col+=JPEffetLittoral.y*soir*vec3(.52,.25,.14)*.75*ecailles;
    }
    souffle*=1.+JPEffetLittoral.z*(.66+.48*ride+.31*vague);
    float large=JPEffetLittoral.y*nuit*(1.-part);
    float energie=1.-exp(-(.59+3.2*large)*lueur-3.52*souffle);
    energie*=1.-.45*large*(1.-smoothstep(-.9,.9,ride+.5*vague));
    // De près, les rides creusent doucement la traînée d'une lanterne.
    energie*=1.-JPEffetLittoral.y*part*nuit*.40*(1.-smoothstep(-.95,.85,ride+.5*vague));
    cuivre=mix(cuivre,vec3(1.,.70,.47),large);
    col=mix(col,cuivre,JPBassin.x*energie*(.64+.36*nuit));
    vec3 voilee=jpBrumeBasse(col,p,v,nuit,t);
    // La brume boit les traînées des lanternes sans les éteindre.
    float perce=JPEffetLittoral.y*nuit*energie;
    col=mix(voilee,col,.62*perce);
    // Le plan fini rejoint le ciel au ras du sol et le fond de la maquette en reculant.
    // Le premier bassin a un rayon de 24 m. Sur une grande île, la même
    // transition doit rester au large et laisser visibles les reflets des rives.
    float bord=length(p.xy)/max(1.,demiMer/24.);
    float fuite=max(smoothstep(15.,23.94,bord),part*.37*fresnel*(1.-.8*perce)*(1.-.5*rive*retour.a));
    return fuite>.0 ? mix(col,jpFondRive(-v,t,part),fuite) : col;
}
