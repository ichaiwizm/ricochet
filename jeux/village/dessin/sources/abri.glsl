// Couverture par B-spline cubique. Comparer les hauteurs AVANT de filtrer
// empêche un haut toit et une dalle de donner un faux toit à mi-hauteur.
// Les quatre composantes du gather sont (0,1), (1,1), (1,0), (0,0).
vec4 jpPoids(float x){
    float u=1.-x;
    return vec4(u*u*u,4.+x*x*(3.*x-6.),4.+u*u*(3.*u-6.),x*x*x)*(1./6.);
}
float jpCouvert(vec4 z,vec2 x,vec2 y,vec2 seuil){
    vec4 ombre=1.-smoothstep(seuil.x,seuil.y,z);
    return dot(ombre,x.xyyx*y.yyxx);
}
float jpAbri(sampler2D hauteurs,vec2 uv,float z,vec2 zCarte){
    vec2 cote=vec2(textureSize(hauteurs,0));
    vec2 f=fract(uv*cote-.5);
    vec4 x=jpPoids(f.x),y=jpPoids(f.y);
    vec2 seuil=(zCarte.x-z-vec2(.15,.045))*zCarte.y;
    vec2 a=1./cote;
    float s=jpCouvert(textureGather(hauteurs,uv-a),x.xy,y.xy,seuil);
    s+=jpCouvert(textureGather(hauteurs,uv+vec2(a.x,-a.y)),x.zw,y.xy,seuil);
    s+=jpCouvert(textureGather(hauteurs,uv+vec2(-a.x,a.y)),x.xy,y.zw,seuil);
    s+=jpCouvert(textureGather(hauteurs,uv+a),x.zw,y.zw,seuil);
    return s<.00001?1.:(s>.99999?0.:1.-s);
}
