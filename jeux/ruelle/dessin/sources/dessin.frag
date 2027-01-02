#version 450
// La lumière sur ce qui est opaque, puis le trait, puis l'air.
#include "commun.glsl"
#include "lumiere.glsl"
layout(binding=0) uniform sampler2D peinture;
layout(binding=1) uniform sampler2D volumes;
layout(binding=2) uniform sampler2D etats;
layout(binding=6) uniform sampler2D profondeur;
layout(binding=8) uniform sampler2D creux;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 sortie;

// La carte d'ombre décolle de trois centimètres : tout contre un pied ou une patte, on suit le soleil dans l'image.
float talon(vec3 p,vec3 n,float pix){
    vec3 a=p+n*(.003+pix*.5);
    for(int i=0;i<9;i++){
        vec3 b=a+soleil.xyz*(.008+.0125*float(i)); vec4 h=cadre*vec4(b,1.);
        vec2 o=h.xy/h.w*.5+.5;
        if(any(lessThan(o,vec2(0.)))||any(greaterThanEqual(o,vec2(1.)))) break;
        ivec2 q=ivec2(o*rendu.xy);
        if(abs(texelFetch(peinture,q,0).a*255.-16.)>.5) continue;
        float devant=dot(b-monde(o,texelFetch(profondeur,q,0).x),avant.xyz);
        if(devant>-.004&&devant<.16) return 0.;
    }
    return 1.;
}
// La nuit, un habitant coupe la lumière de la lampe la plus forte : on remonte vers elle dans l'image, sur la hauteur d'un corps, jusqu'à le rencontrer.
float abri(vec3 p,vec3 n,float pix){
    int qui=-1; float fort=0.;
    for(int i=0;i<int(combien.x);i++){
        vec3 l=lampe[i].xyz-p; float d=length(l), r=lampe[i].w*max(1.,combien.y);
        float w=d>r*4.?0.:lum(lueur[i].rgb)*sat(dot(n,l/d)+.25)/(1.+pow(d/(.35*r),2.));
        if(w>fort){ fort=w; qui=i; }
    }
    if(qui<0) return 1.;
    float grain=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    vec3 l=lampe[qui].xyz-p, a=p+n*(.004+pix*.5); float d=length(l), haut=min(1.9,d*.8); l/=d;
    const int N=28;
    for(int i=0;i<N;i++){
        float g=(float(i)+grain)/float(N), t=.006+haut*g*g;
        vec3 b=a+l*t; vec4 h=cadre*vec4(b,1.);
        vec2 o=h.xy/h.w*.5+.5;
        if(h.w<=0.||any(lessThan(o,vec2(0.)))||any(greaterThanEqual(o,vec2(1.)))) break;
        ivec2 q=ivec2(o*rendu.xy);
        if(abs(texelFetch(peinture,q,0).a*255.-16.)>.5) continue;
        float devant=dot(b-monde(o,texelFetch(profondeur,q,0).x),avant.xyz);
        if(devant>-.006&&devant<.22+.10*t) return mix(.30,.72,sat(t/1.5));            // plus douce loin des pieds
    }
    return 1.;
}
// L'ombre qui tombe sur un habitant, adoucie sur une main de large : sept lectures, une treille ne fait pas de taches sur une robe.
// Jamais une lecture dans le corps : sous un soleil rasant, il se ferait de l'ombre par plaques.
vec3 alentour(vec3 h1,vec3 h2,vec3 n,int i){ float t=1.0472*float(i); vec3 o=(h1*cos(t)+h2*sin(t))*.09; return o-n*min(0.,dot(o,n)); }
float ombreHabitant(vec3 p,vec3 n){
    vec3 h1=normalize(cross(soleil.xyz,abs(soleil.z)<.9999?vec3(0.,0.,1.):vec3(0.,1.,0.))), h2=cross(h1,soleil.xyz);
    if(combien.w<.5){
        float s=portee(p,n); for(int i=0;i<6;i++) s+=portee(p+alentour(h1,h2,n,i)+n*.01,n);
        return s/7.;
    }
    // Réglage léger : les sept mêmes endroits, quatre comparaisons chacun au lieu de vingt-cinq, et la hauteur de ce qui porte l'ombre lue une seule fois.
    float ndl=sat(dot(n,soleil.xyz)); vec3 q=(ombre[0]*vec4(p+n*(texel.x*(1.6+2.2*(1.-ndl))+.01),1.)).xyz*.5+.5;
    vec2 bord=abs(q.xy-.5); float loin=smoothstep(.46,.495,max(bord.x,bord.y)), s=0.;
    if(loin<1.){
        float z=q.z-.35*texel.x/texel.z, haut=1.-texture(ombreProche,vec3(q.xy,z-2.6/texel.z));
        float e=mix(max(1.3,.018/texel.x),.07/texel.x,haut)/float(textureSize(ombreProche,0).x);
        for(int i=0;i<7;i++){
            vec3 o=i<6?(ombre[0]*vec4(alentour(h1,h2,n,i),0.)).xyz*.5:vec3(0.);
            for(int j=0;j<4;j++) s+=texture(ombreProche,vec3(q.xy+o.xy+cercle[(i+3*j)%12]*e,z+o.z));
        }
        s/=28.;
    }
    return loin>0.?mix(s,portee(p,n),loin):s;
}
vec3 eclairer(vec3 p,vec3 n,vec3 col,int m,vec4 et,vec3 ao,float pix){
    vec3 v=normalize(oeil.xyz-p);
    float s=m==16?0.:portee(p,m==5||m==4?soleil.xyz*.02+n*.4:n);
    if(m!=16&&ao.z<.995&&s>.02) s*=talon(p,n,pix);
    float brut=dot(n,soleil.xyz), ndl=sat(brut);
    float ouvert=et.x*et.x;                                     // peint dans la forme
    float occ=mix(1.,ao.x*mix(1.,ao.y,.85),zenith.w)*mix(.30,1.,ouvert)*mix(.20,1.,ao.z);
    vec3 a=jour(p,n)*occ;
    // Dans un creux, la lumière a déjà touché la matière : elle s'y colore au lieu de noircir.
    a*=mix(vec3(1.),pow(max(col,vec3(.03)),vec3(.38))*1.35,(1.-occ)*.55);
    vec3 c;
    if(m==16){
        // Personnage : deux tons, et l'ombre d'un toit tombe avec la même bascule.
        float f=smoothstep(.035,.065,brut); if(f>0.) f*=smoothstep(.20,.80,ombreHabitant(p,n));      // l'ombre d'un toit s'adoucit sur une main de large, l'ombre propre reste franche ; dos au soleil, rien à lire
        vec3 plat=mix(jour(p,vec3(0.,0.,.35)),jour(p,normalize(n+vec3(0,0,.4))),.35)*mix(.88,1.,ao.y);
        plat=mix(plat,vec3(lum(plat))*vec3(1.07,.99,.94),.90*astre.w)*mix(1.,mix(2.3,1.,f),astre.w);   // à l'ombre, un personnage reste clair et sa peau garde son sang
        // En plein soleil, un demi-ton : ce qui se détourne un peu de la lumière garde son volume.
        float demi=smoothstep(.50,.58,brut);
        c=col*(plat*mix(1.25,2.3,astre.w)+astre.rgb*.60*f*mix(vec3(.50,.43,.52),vec3(1.),demi));
        c+=col*(mix(lampes(p,n,.6),lampesFranches(p,n),nuit())+fenetres(p,n,.3));
    }else{
        // Une bascule à peine plus franche que la réalité : le plan éclairé se lit d'un seul ton.
        float f=mix(ndl,smoothstep(0.,.34,brut)*mix(.55,ndl,.55),.55);
        float ombreNue=s*mix(1.,ao.x,.25)*mix(.45,1.,ao.z);
        vec3 direct=astre.rgb*f*ombreNue;
        // Le bord de l'ombre est chaud : la lumière y rase la matière.
        float lisiere=4.*s*(1.-s)*ndl;
        direct*=mix(vec3(1.),vec3(1.10,.93,.74),lisiere*.8);
        c=col*(a+direct);
        if(m==5||m==4){
            float dos=sat(-brut);
            vec3 passe=m==5?pow(col,vec3(.72))*vec3(1.05,1.18,.46):col*vec3(1.05,.92,.70);
            float face=pow(sat(dot(-v,soleil.xyz)*.5+.5),2.);
            c+=passe*astre.rgb*s*(m==5?(.20+.62*dos+.35*face):(.42*dos))*mix(.5,1.,ao.x);
            if(m==5) c+=astre.rgb*s*.05*pow(sat(dot(n,normalize(v+soleil.xyz))),18.);
        }
        float porte=nuit()>0.&&m!=10?mix(1.,abri(p,n,pix)*mix(.35,1.,ao.z),nuit()):1.;
        c+=col*(lampes(p,n,.25)*mix(.4,1.,occ)*porte+fenetres(p,n,.0)*mix(.5,1.,ao.z));
        if(et.y<.92 && m!=5 && m!=4){
            float lisse=1.-et.y, puissance=mix(8.,160.,lisse*lisse);
            float fr=.04+.96*pow(1.-sat(dot(n,v)),5.);
            float sp=pow(sat(dot(n,normalize(v+soleil.xyz))),puissance)*(puissance+8.)*.04;
            c+=astre.rgb*sp*ndl*s*lisse*.55;
            vec3 r=reflect(-v,n); r.z=abs(r.z);
            c+=leCiel(r)*fr*lisse*occ*.55;
        }
        if(m==10&&lum(col)<.12) c+=allumee(p)*.75;              // une fenêtre au loin
        if(m==10) c+=pow(col,vec3(.8))*vec3(1.,.60,.24)*(.55+3.2*rebond.w)*(1.-.35*sat(brut*s));
    }
    return c;
}
// Le trait d'un personnage. On regarde en rond autour du point : la part du cercle qui tombe dehors donne sa distance au bord,
// donc un trait continu, lissé, dont l'épaisseur varie : plus gras dessous et à l'ombre, plus fin où la lumière frappe.
// large : la largeur propre à chacun, le « mat » de sa matière. En second, la part du bord où il passe devant lui-même.
vec2 contour(vec3 p,vec3 n,vec3 lisse,vec4 vo,float large,float d,float z,float pix,ivec2 taille,ivec2 q){
    float aa=rendu.w, jourLa=dot(lisse,soleil.xyz)*.35+lisse.z*.65;
    float main_=.5+.5*sin(dot(p,vec3(23.,17.,31.))+2.*sin(dot(p,vec3(-9.,13.,7.))));         // la pression de la main
    float gras=mix(2.4,1.55,smoothstep(-.55,.65,jourLa))*mix(.82,1.18,main_)*max(.75,rendu.y/aa/1080.)*large;   // en points montrés
    gras=clamp(gras,.85,max(.95,.0055/pix));                                                 // jamais plus de cinq millimètres sur lui
    float R=gras*aa, dehors=0., dedans=0., soi=0.; const int N=16;
    for(int i=0;i<N;i++){
        float t=6.28319*(float(i)+.5)/float(N); vec2 o=vec2(cos(t),sin(t));
        ivec2 r=clamp(q+ivec2(round(o*R)),ivec2(0),taille-1);
        float y=texelFetch(profondeur,r,0).x; vec4 f=texelFetch(volumes,r,0); int mr=int(texelFetch(peinture,r,0).a*255.+.5);
        float recul=y==1.?9.:dot(monde((vec2(r)+.5)/vec2(taille),y)-oeil.xyz,avant.xyz)-z;
        if(mr!=16||y==1.){ if(recul>-.004) dehors+=1.; continue; }
        if(f.z<.05||recul<-.003) continue;                                                      // un crin, ou ce qui passe devant : c'est à l'autre de porter le trait
        float pente=pix*gras*2.2/max(.16,abs(dot(lisse,normalize(oeil.xyz-p))));
        float franc=max(.011,pente), la=smoothstep(.8*franc,1.5*franc,recul);                   // un pli à la limite s'efface, il ne clignote pas
        if(la>0.){ dehors+=la; soi+=la; }                                                       // un bras devant la robe, une oreille devant le crâne
        else if(abs(vo.w-f.w)>.0015&&(recul>.0008||vo.w>f.w)) dedans+=1.;                        // deux pièces qui se touchent : trait plus léger, d'un seul côté
    }
    return vec2(max(smoothstep(.02,.24,dehors/float(N)),.72*smoothstep(.10,.34,dedans/float(N))),(soi+dedans)/max(1.,dehors+dedans));
}
// Sa couleur vient de la matière : plus sombre, plus dense, tirée vers le prune de l'heure. Jamais noire.
// Sur un poil presque noir, un trait plus foncé ne se voit pas : là où il passe devant lui-même, le trait est un peu plus clair, et bleuté.
vec3 teinte(vec3 c,vec3 col,float soi){
    float l=lum(c), but=.036*l/(l+.05), noir=soi*(1.-smoothstep(.014,.030,lum(col))); vec3 dense=pow(max(col,vec3(.004)),vec3(1.35)); dense*=but/max(lum(dense),.004);  // au soleil aussi le trait reste foncé
    vec3 fonce=mix(dense,encre.rgb/max(lum(encre.rgb),.01)*but,.45)+encre.rgb*.05;
    return mix(fonce,vec3(.80,1.,1.35)*1.8*l,noir);
}
void main(){
    ivec2 q=ivec2(gl_FragCoord.xy), taille=textureSize(profondeur,0);
    float d=texelFetch(profondeur,q,0).x;
    float aa=rendu.w;
    if(d==1.){
        vec3 r=normalize(monde(uv,.9)-oeil.xyz);
        sortie=vec4(leCiel(vec3(r.xy,max(r.z,0.))),1.); return;
    }
    vec3 p=monde(uv,d);
    vec4 pe=texelFetch(peinture,q,0), vo=texelFetch(volumes,q,0), et=texelFetch(etats,q,0);
    vec3 n=normaleDe(vo.xy), lisse=normaleDe(et.zw);
    int m=int(pe.a*255.+.5);
    float z=dot(p-oeil.xyz,avant.xyz), pix=avant.w*z*aa;     // un point montré, en mètres
    vec3 col=lineaire(pe.rgb);
    vec3 c=eclairer(p,n,col,m,et,texture(creux,uv).xyz,pix);

    // Le trait. Une arête vive, une silhouette, un changement de pièce. Rien sur un arrondi.
    float ligne=0., usee=0.; vec3 v=normalize(oeil.xyz-p);
    int e=int(max(1.,round(aa*(m==16?.62:.5))));
    const ivec2 autour[4]=ivec2[4](ivec2(1,0),ivec2(0,1),ivec2(-1,0),ivec2(0,-1));
    float biais=max(.18,abs(dot(lisse,v)));
    for(int i=0;i<4;i++){
        ivec2 r=clamp(q+autour[i]*e,ivec2(0),taille-1);
        float y=texelFetch(profondeur,r,0).x;
        if(y==1.){ligne=max(ligne,.5);continue;}
        vec3 h=monde((vec2(r)+.5)/vec2(taille),y)-p;
        vec4 f=texelFetch(volumes,r,0);
        float saut=abs(dot(lisse,h))/(pix*float(e)/aa);          // sort-on du plan ?
        float silhouette=smoothstep(3.5/biais*.5,9./biais*.5,saut)*step(d,y);
        vec3 l2=normaleDe(texelFetch(etats,r,0).zw);
        float arete=(1.-smoothstep(.45,.80,dot(lisse,l2)))*(1.-smoothstep(4.,9.,saut));
        // Arête qui sort : la main et la pluie l'ont éclaircie. Arête qui rentre : elle garde l'ombre.
        float sort=dot(l2-lisse,h)/(pix*float(e)/aa);
        if(m!=5&&m!=16) usee=max(usee,smoothstep(.10,.45,sort)*(1.-smoothstep(.80,.985,dot(lisse,l2)))*(1.-smoothstep(3.,8.,saut)));
        float piece=abs(vo.w-f.w)>.0015?1.:0.;
        float devant=step(d,y+1e-7);
        ligne=max(ligne,max(silhouette*.88,max(arete*.30,piece*devant*.64)));
    }
    vec2 encreH=vec2(0.);
    if(m==16) encreH=contour(p,n,lisse,vo,et.y,d,z,pix,taille,q);
    float loin=1.-smoothstep(.009,.055,pix);
    c+=c*usee*sat(vo.z*2.)*mix(.0,.38,loin)*(1.-ligne*.6)*horizon.w;
    ligne*=sat(vo.z*2.)*mix(.18,1.,loin)*horizon.w;
    if(m==16) ligne=encreH.x*sat(vo.z*2.)*mix(.35,1.,1.-smoothstep(.006,.030,pix))*horizon.w;
    if(m==5) ligne*=.45*(1.-smoothstep(.004,.02,pix));
    vec3 sombre=m==16?teinte(c,col,encreH.y):mix(c*c/(c+.10)*.55,encre.rgb*lum(c+.01)*1.4,.35);
    c=mix(c,sombre,sat(ligne)*(m==16?.92:.84));
    sortie=vec4(air(c,p),1.);
}
