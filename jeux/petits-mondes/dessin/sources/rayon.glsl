// Coupe analytique du rayon de vue dans le cône de lumière. L'intégrale
// s'arrête sur le premier objet visible. Le faisceau se perd dans l'air.
// Une ouverture négative annonce un rayon posé : il garde sa force jusqu'au
// point qu'il éclaire, au lieu de s'éteindre en chemin.
vec4 jpFaisceau(vec3 p,vec3 v,vec4 depart,vec4 axe,float t,float distanceOeil){
    vec3 q=p-depart.xyz;
    vec3 u=axe.xyz;
    float pente=abs(axe.w);
    float rayon=.16;
    float m=dot(q,u), k=dot(v,u);
    vec3 lateral=q-m*u, sens=v-k*u;
    float l=0.,h=distanceOeil;
    if(abs(k)<.00001){
        if(m<0. || m>depart.w) return vec4(0.);
    }else{
        float a=-m/k, b=(depart.w-m)/k;
        l=max(l,min(a,b));
        h=min(h,max(a,b));
    }
    if(l>=h) return vec4(0.);
    // Se rapprocher de la source avant de résoudre le second degré.
    float recul=clamp(-dot(q,v),l,h);
    lateral+=recul*sens;
    m+=recul*k;
    l-=recul; h-=recul;
    float r=rayon+m*pente, dr=k*pente;
    float a=dot(sens,sens)-dr*dr;
    float b=dot(sens,lateral)-dr*r;
    float c=dot(lateral,lateral)-r*r;
    float d=b*b-a*c;
    if(d<=0. && a>=0.) return vec4(0.);
    if(abs(a)<.00001){
        if(abs(b)<.00001 && c>0.) return vec4(0.);
        if(b>0.) h=min(h,-.5*c/b);
        if(b<0.) l=max(l,-.5*c/b);
    }else if(d>0.){
        float racine=sqrt(d);
        float pres=(-b-racine)/a, loin=(-b+racine)/a;
        if(a>0.){l=max(l,pres);h=min(h,loin);}
        else if(k>0.) l=max(l,pres);
        else h=min(h,loin);
    }
    if(l>=h) return vec4(0.);
    float centre=.5*(l+h),x=m+k*centre;
    float largeur=max(.12,rayon+pente*x);
    float e=length(lateral+centre*sens)/largeur;
    float loin=x/depart.w;
    float force=axe.w<0.?(1.-.42*loin)*(1.-smoothstep(.93,1.,loin)):(1.-smoothstep(.1,1.,loin))/(1.+.033*x);
    float iris=(1.-smoothstep(.06,1.,e))*(.92+.08*sin(4.5*x-.3*t));
    float aire=(h-l)/max(.26,largeur);
    float lumiere=force*iris*(1.-exp(-.67*aire));
    return vec4(mix(vec3(1.,.70,.226),vec3(1.,.98,.8),.24+.52*iris),min(.89,1.36*lumiere));
}
