// La projection de la lumière sur un miroir horizontal est coupée en touches
// transversales par les rides du film d'eau. Sa position suit vraiment l'œil.
vec4 jpReflet(vec3 p,vec3 v,vec4 source,float pix,float t,float mouille) {
    vec3 d=source.xyz-p;
    float longueur=length(d.xy);
    float pente=length(v.xy);
    vec2 axe=v.xy/max(.01,pente);
    float biais=dot(d.xy,vec2(-axe.y,axe.x));
    float face=-dot(d.xy,axe);
    float erreur=abs(face*v.z-d.z*pente);
    float portee=max(.38,.86*d.z+.48*source.w);
    float coup=(1.-smoothstep(.2,1.,erreur/portee))*smoothstep(.0,.13,d.z);
    coup*=smoothstep(.025,.20,v.z)*smoothstep(-.4,.08,face);
    float large=.058+.063*source.w+.013*longueur;
    if(coup*mouille<.003 || abs(biais)>1.88*large+pix+.027) return vec4(0.);
    float flaque=jpBain(p*2.7+vec3(0.,0.,.11*t));
    float trace=abs(biais+.026*flaque);
    float ombre=1.-smoothstep(.0,1.88*large+pix,trace);
    float eclat=1.-smoothstep(.02*large,large+pix,trace);
    float eau=.57+.19*flaque;
    vec3 couleur=mix(vec3(1.,.51,.19),vec3(1.,.88,.52),eclat);
    return vec4(couleur,coup*mouille*ombre*(.08+eau*(.47+.53*eclat)));
}

// Rectifier le rayon sur un ellipsoïde de brume et intégrer la densité
// seulement jusqu'à la première surface. La brume devient fine en montant.
float jpVapeur(vec3 p,vec3 v,vec4 foyer,float t) {
    vec3 demi=foyer.w*vec3(1.,.49,.62);
    vec3 q=(p-foyer.xyz)/demi;
    vec3 u=normalize(v/demi);
    float leLong=-dot(q,u);
    vec3 proche=q+u*leLong;
    float bord=dot(proche,proche);
    float portee=sqrt(max(.0,1.-bord));
    float devant=jpPositif((leLong+portee)/max(.01,2.*portee));
    vec3 lieu=foyer.xyz+proche*demi;
    float roule=jpBain(lieu*3.1-vec3(t*.44,.0,.81*t));
    float voile=jpPositif(.52+.3*roule-.25*proche.z);
    return .44*devant*voile*(1.-smoothstep(.1,1.,bord+.18*roule));
}

// Une colonne qui se décale au vent et se défait en montant. Intégration
// jusqu'à la profondeur du monde, pour qu'une tuile masque le départ du panache.
float jpFumee(vec3 p,vec3 v,vec4 bouche,float t){
    float r=max(.02,-bouche.w);
    vec3 haut=bouche.xyz+vec3(.39,.17,2.)*r;
    float centre=dot(haut-p,v);
    if(centre< -3.*r) return 0.;
    float somme=0.;
    for(int k=0;k<12;k++){
        float l=centre+(.44*float(k)-2.42)*r;
        vec3 q=(p+v*l-bouche.xyz)/r;
        float z=q.z;
        if(l<0. || z<0. || z>4.) continue;
        float phase=z-t*.84;
        vec2 axe=vec2(.16,.075)*z+.054*z*vec2(sin(phase*2.1),sin(phase*3.1));
        float a=jpBain(vec3(q.xy*1.72,phase*.85));
        float b=jpBain(vec3(q.xy*3.6,phase*1.47));
        float d=length(q.xy-axe)/(.15+.18*z)+.27*a+.17*b;
        somme+=(1.-smoothstep(.24,1.,d))*(1.-smoothstep(.31,4.,z))*smoothstep(.0,.13,z)*(.64+.36*a);
    }
    return min(.56,.54*somme);
}
