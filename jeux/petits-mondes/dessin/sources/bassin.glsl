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
    if(m==5) jour+=vec3(.136,.102,.127)*soleil;
    if(m==1) jour+=vec3(.033,.014,.006)*soleil;
    float bord=jpCarre(1.-face)*air;
    vec3 bleu=pigment*vec3(.28,.355,.474)*(.52+.28*air+.23*soleil);
    bleu+=air*vec3(.003,.018,.034)+bord*vec3(.04,.087,.119);
    if(m==5 || m==1) bleu+=pigment*vec3(.16,.095,.013)*(.35+.65*soleil);
    return mix(jour,bleu,nuit);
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

vec3 jpEauDormante(vec3 p,vec3 v,vec3 teinte,vec4 retour,float souffle,float t,float ombre,float part,float vague,float ride,float pix){
    float nuit=jpNuit(t);
    float fresnel=jpCarre(1.-jpPositif(v.z));
    float fond=jpBain(vec3(p.xy*vec2(.136,.161),t*.008));
    float profondeur=jpPositif(.35-.32*fond+.035*vague+.21*ombre);
    vec3 bassin=mix(JPPapier,teinte,profondeur);
    vec3 jour=bassin*(1.-vec3(.143,.132,.071)*ombre)+vec3(.063,.045,.028)*(1.-profondeur);
    vec3 nuitEau=bassin*vec3(.115,.345,.406)*(1.-.084*ombre);
    vec3 col=mix(jour,nuitEau,nuit);
    float soir=4.*nuit*(1.-nuit);
    col=mix(col,vec3(.93,.52,.33),soir*.14);
    float fin=1.-smoothstep(.013,.079,pix);
    float point=smoothstep(.82,.99,vague*.53+ride*.47);
    col+=mix(JPLumiere,JPZenith,nuit)*point*fin*(.171-.105*nuit)*(1.-.84*ombre);
    float lueur=smoothstep(.58-.35*nuit,.97-.35*nuit,retour.r)*retour.a;
    vec3 cuivre=mix(vec3(1.,.784,.63),vec3(1.,.683,.522),nuit);
    float reflet=JPBassin.x*retour.a*mix(.061,.32,fresnel);
    reflet*=1.-nuit*.22;
    col=mix(col,retour.rgb,jpPositif(reflet));
    // Par temps clair, des variations de profondeur traversent les reflets.
    float clair=jpBain(vec3(p.xy*vec2(.143,.24)+vec2(.012*t,.021*t),.013*t));
    col+=vec3(.064,.046,.039)*(.7*clair+.65*fond)*(1.-nuit);
    float energie=1.-exp(-.59*lueur-3.52*souffle);
    col=mix(col,cuivre,JPBassin.x*energie*(.64+.36*nuit));
    col=jpBrumeBasse(col,p,v,nuit,t);
    // Le plan fini rejoint le ciel au ras du sol et le fond de la maquette en reculant.
    float fuite=max(smoothstep(15.,23.94,length(p.xy)),part*.37*fresnel);
    return fuite>.0 ? mix(col,jpFondRive(-v,t,part),fuite) : col;
}
