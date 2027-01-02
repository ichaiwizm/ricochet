// Une cellule contient une trajectoire et son impact. Les mêmes entiers donnent
// les mêmes gouttes quelle que soit la précision des sinus de la puce.
uint jpMelange(uint x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
float jpTirage(uint x) {
    return float(jpMelange(x) & 0x00ffffffu) * (1./16777216.);
}
vec4 jpNaissance(uint i, float t, float duree) {
    float tour=t/duree + jpTirage(i*1237u);
    uint k=jpMelange(i+uint(int(floor(tour))+1048576)*3727u);
    return vec4(jpTirage(k),jpTirage(k+7u),fract(tour)*duree,jpTirage(k+69u));
}

// Mesures d'un trait projeté. Le pas est en mètres par pixel de l'image finie.
vec4 jpRideau(float h,float pix,float age,float graine,float rang) {
    float loin=smoothstep(.003,.051,pix);
    float choisi=1.-smoothstep(.32,.68,rang+.349*loin);
    float longueur=mix(.296,2.39,loin)*(.66+graine*.96);
    longueur=min(79.*pix,min(h,longueur));
    float opacite=choisi*(.69+.31*graine)*(.92-.08*loin);
    opacite*=smoothstep(.0,.11,age)*(1.-smoothstep(5.3,9.3,h));
    return vec4(longueur,mix(2.12,1.42,loin),opacite,0.);
}

vec4 jpFilet(float z,float hauteur,float pix,float temps,float graine) {
    float duree=.34+sqrt(max(.001,hauteur)*.204);
    float age=fract(temps/duree+graine)*duree;
    float chute=max(0.,age-.225);
    float bas=min(hauteur,4.905*chute*chute);
    float longueur=age<.225?.011+.029*age/.225:.04+.082*chute;
    float eclat=1.-smoothstep(duree-.117,duree,age);
    return vec4(z-bas,min(bas+.02,longueur),min(5.,1.92+.003/pix),.89*eclat);
}

// Interrompre les deux anneaux à des endroits différents. Les deux écritures
// partent ensemble du pied de la goutte, le second cercle s'éteint le premier.
float jpCercle(vec2 delta,float age,float h,float tache) {
    float r=length(delta);
    float a=age*.82+.04;
    float pointe=.65+.35*sin(dot(delta,vec2(4.3,5.1))+tache*23.);
    float d=abs(r-a);
    float grand=1.-smoothstep(.013,.029+h,d);
    float petit=1.-smoothstep(.009,.02+h,abs(r-.53*a));
    float e=clamp(.047/h,.71,1.);
    return (1.-smoothstep(.49,1.,age))*e*max(grand*pointe,.87*petit*(1.-age));
}
