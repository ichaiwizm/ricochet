// Cinq quadruplets lus dans la table du ciel. Les fenêtres gardent le décalage
// de leur pièce même si un train bouge, même de l'autre côté d'un zoom.
float jpAllume(float piece, float lampes) {
    float ordre=fract(round(255.*piece)*.61803398875+.112);
    return smoothstep(.018+.903*ordre,.087+.903*ordre,lampes);
}

vec3 jpVille(vec3 p,vec3 n,vec3 v,vec3 teinte,int m,float pix,float ombre,
             float piece,float bord,JPHeure h) {
    vec3 soleil=h.astre.xyz;
    vec3 or_=h.bord.rgb;
    float nuit=h.astre.w;
    float jour=1.-nuit;
    float face=dot(n,soleil);
    float bain=jpBain(vec3(p.xy*.41,p.z*.63)+.25*sin(p.zxy*.76));
    float flanc=smoothstep(-.22,.04,face+.047*bain);
    float clair=.54*flanc+.46*smoothstep(.15,.43,face+.06*bain);
    float soleilBas=clair*(1.-.91*ombre);
    float rose=jpPositif(.5-h.astre.z*2.35)*jour;
    if(m==14) return teinte;
    vec3 ton=teinte+(teinte-dot(teinte,vec3(.212,.693,.095)))*.129;
    vec3 ombreJour=ton*vec3(.618,.558,.751)+h.ombre.rgb*.347;
    vec3 dore=ton*(.692+.32*or_)+.158*or_+vec3(.043,.024,.044);
    vec3 couchant=mix(ombreJour,dore,soleilBas);
    vec3 bleue=ton*vec3(.364,.436,.599)+h.ombre.rgb*.31;
    bleue+=vec3(.038,.067,.107)*jpPositif(.42+.48*n.z+.17*face);
    vec3 c=mix(couchant,bleue,nuit);
    c+=jpLavis(bain,pix)*(.53-.19*nuit)*(m==0 || m==7?.54:1.);
    float angle=1.-abs(dot(v,n));
    float arete=jpPositif(max(.81*bord,smoothstep(.58,.93,angle)));
    // Filet d'or sur une joue exposée, rose sur les arêtes au couchant.
    float contre=smoothstep(-.59,.05,dot(-v,soleil));
    float liseron=arete*jpPositif(.16+.96*face)*(.58+.42*contre)*(1.-.79*ombre);
    vec3 eclat=mix(or_,vec3(1.,.977,.852),.34*jour);
    c=mix(c,eclat,liseron*(.85-.40*nuit));
    if(m==6 || m==2 || m==0){
        vec3 r=reflect(-v,n);
        float feu=smoothstep(.87,.982,dot(r,soleil)+.033*bain);
        c=mix(c,eclat,feu*(m==6?.86:.33)*(1.-ombre)*jour);
        if(m==6) c+=.072*or_*smoothstep(.31,.43,r.z+.12*bain);
    }
    if(m==10){
        float allume=jpAllume(piece,h.bord.w);
        vec3 vitre=mix(vec3(.216,.318,.506),h.brume.rgb,.31+.24*angle+.1*bain);
        vec3 ambre=mix(teinte,vec3(1.,.745,.387),.29);
        c=mix(vitre+.12*soleilBas*or_,ambre+.16*teinte,allume);
    }
    return c+rose*vec3(.038,.0,.023);
}

vec4 jpLac(vec3 p,vec3 n,vec3 v,vec3 reflet,float pix,float t,float ombre,bool flaque,JPHeure h){
    float nuit=h.astre.w;
    vec3 azur=mix(vec3(.201,.464,.669),vec3(.095,.209,.421),nuit);
    float ras=1.-abs(v.z);
    float ribambelle=sin(6.7*p.y+.57*sin(.89*p.x-.72*t)+.22*sin(1.37*p.x+.54*t)-.48*t);
    float nappe=jpBain(vec3(p.xy*vec2(.71,1.58),.12*t));
    float onde=(1.-smoothstep(.016,.11+1.87*pix,abs(ribambelle-.49*nappe)))*smoothstep(.13,.74,nappe);
    float feu=smoothstep(.57,.98,max(reflet.r,reflet.g));
    vec3 c=mix(azur,reflet,jpPositif(.61+.28*ras-.09*ombre+.027*nappe+.34*feu));
    c*=1.-.31*nuit*(1.-feu);
    c=mix(c,mix(h.bord.rgb,vec3(.96,.982,1.),.55),.19*onde*(1.-.84*nuit));
    if(abs(n.z)<.55){
        float haut=1.-smoothstep(.015,.062+pix,abs(p.z+.033+.04*nappe));
        return vec4(mix(azur,h.bord.rgb,.72*haut),.49+.15*jpPositif(-.2*p.z)+.37*haut);
    }
    return vec4(c,jpPositif((flaque?.59:.89)+.096*ras+.12*onde));
}

// Le reflet des maisons et de la rame est dessiné depuis l'autre côté du
// niveau du lac. L'alpha garde l'écart de contraste entre façade et vitre.
vec4 jpFacade(vec3 c,int m,float piece,JPHeure h){
    float nuit=h.astre.w;
    vec3 jour=c*vec3(.69,.66,.82)+.12*h.brume.rgb;
    vec3 soir=c*vec3(.17,.22,.36)+vec3(.064,.093,.173);
    vec3 fond=mix(jour,soir,nuit);
    if(m==10){
        float ouvert=jpAllume(piece,h.bord.w);
        vec3 chaud=mix(vec3(1.,.693,.287),c,.39);
        return vec4(mix(fond,chaud,ouvert),.62+.36*ouvert);
    }
    return vec4(fond,m==5?.61:.73);
}

// Le ciel de la maquette, la nuit : un fond qui descend vers le lac et des
// étoiles tenues par la direction du regard. Une maille en garde une au plus,
// et `pas` lui donne la même taille à l'écran quel que soit le recul.
vec3 jpNocturne(vec3 fond,vec3 direction,vec2 uv,float pas,float t,float nuit){
    fond=mix(fond,fond*vec3(1.34,1.19,1.1)+vec3(.052,.016,.043),.72*nuit*smoothstep(.1,.96,uv.y));
    vec2 q=vec2(atan(direction.y,direction.x)*cos(.6),asin(clamp(direction.z,-1.,1.)))/.0235;
    vec2 maille=floor(q);
    vec3 tirage=fract(sin(vec3(dot(maille,vec2(127.1,311.7)),dot(maille,vec2(269.5,183.3)),dot(maille,vec2(419.2,371.9))))*43758.5453);
    vec2 ecart=abs(q-maille-.2-.6*tirage.xy)*.0235/max(pas,.00001);
    float grande=step(.9,tirage.z);
    float rayon=mix(1.5+1.5*fract(tirage.z*13.7),9.,grande);
    // Un point rond pour les petites, quatre branches creuses pour les grandes.
    float forme=mix(1.-smoothstep(rayon-.8,rayon+.8,length(ecart)),
                    1.-smoothstep(.72,1.04,pow(ecart.x/rayon,.55)+pow(ecart.y/rayon,.55)),grande);
    float souffle=.74+.26*sin(1.7*t+41.*tirage.x);
    vec3 couleur=mix(vec3(1.,.93,.77),vec3(.70,.93,1.),step(.62,fract(tirage.x*7.3)));
    return mix(fond,couleur,nuit*step(.42,tirage.z)*forme*souffle*(.5+.42*grande));
}

// Un nuage de nuit garde deux aplats francs : la lune pose un bleu de lait
// dessus, la ville chauffe un peu le ventre.
vec3 jpNuageNuit(vec3 teinte,vec3 p,vec3 n,vec3 bord){
    float bain=jpBain(vec3(p.xy*.34,p.z*.5));
    float lune=dot(n,normalize(vec3(.39,-.34,.72)))+.12*bain;
    vec3 c=mix(vec3(.262,.276,.535),vec3(.436,.487,.782),smoothstep(.02,.1,lune));
    c=mix(c,vec3(.735,.79,.965),smoothstep(.56,.63,lune));
    c=mix(c,vec3(.51,.348,.56),.78*smoothstep(.22,.5,-n.z+.1*bain));
    return c*mix(vec3(1.),teinte,.25)+.03*bord;
}
