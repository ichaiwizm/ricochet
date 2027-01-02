// L'onde et la mousse sont celles du bassin, ancrées dans le monde.
// L'écume se déchire au sommet du clapot. Les touches de papier s'espacent
// avec la distance et disparaissent sur les fonds où plus rien ne bouge.
vec4 jpSillage(vec4 c, vec4 eau, vec3 p, vec3 n, float t, float pix, float ombre) {
    float ride=eau.w*.25;
    float dent=jpBain(vec3(p.xy*15.3,t*.89));
    float bulee=jpBain(vec3(p.xy*39.4,t*1.7));
    float contact=1.-smoothstep(.013,.052+pix,abs(eau.z-.016+.018*dent));
    float mousse=smoothstep(.15,.64,eau.y+.31*dent+.21*bulee);
    mousse*=smoothstep(.025,.16,eau.y);
    float crete=smoothstep(.005,.028,ride+.004*dent);
    float lave=clamp(dot(n.xy,vec2(-.76,.69))*1.6,-.52,.52);
    c.rgb=mix(c.rgb,vec3(.045,.31,.405),.54*smoothstep(.003,.051,-ride)+.28*max(-lave,0.));
    c.rgb=mix(c.rgb,vec3(.65,.94,.85),.32*crete+.53*max(lave,0.));
    float trait=1.-smoothstep(.003,.017+1.6*pix,abs(eau.z-.066+.016*dent));
    float blanc=max(mousse,contact*(.38+.35*dent)+.42*trait);
    blanc=max(blanc,crete*smoothstep(.05,.46,lave)*.87);
    vec3 clair=mix(vec3(1.,.992,.87),vec3(.61,.85,.86),ombre);
    c.rgb=mix(c.rgb,clair,clamp(blanc,0.,1.));
    c.a=mix(c.a,1.,min(1.,blanc+.24*crete));
    return c;
}
