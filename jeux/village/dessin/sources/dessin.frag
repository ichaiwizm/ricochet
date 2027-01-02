#version 430
#include "lavis.glsl"
#include "bassin.glsl"
#include "ville.glsl"
#include "abri.glsl"
#include "baies.glsl"
uniform sampler2D peinture, volumes, profondeur, hauteurs;
uniform sampler2D pieds;     // à demi-taille, seulement si le lieu le demande
uniform sampler2DShadow soleil;
uniform mat4 inverseCadre;
uniform vec3 oeil, avant;
uniform vec4 carte, ombres;
uniform vec2 zCarte;
uniform float pas, pluie, t, part;
uniform bool perspective;
uniform int aa;
uniform vec4 baie[24];      // trois par fenêtre allumée, les huit plus proches
uniform float nombreBaies;
out vec4 sortie;
const ivec2 voisins[4]=ivec2[](ivec2(1,0),ivec2(0,1),ivec2(-1,0),ivec2(0,-1));
vec3 monde(vec2 uv, float d){
    vec4 p=inverseCadre*vec4(uv*2.-1.,d*2.-1.,1.);
    return p.xyz/p.w;
}

float portee(vec3 p,vec3 n,float pix){
    float texel=1./(float(textureSize(soleil,0).x)*ombres.z);
    // Une lumière rasante dessinait sa propre maille en rayures sur la pierre.
    float rasant=JPEffetFoyers.y>0.?1.1*sqrt(jpPositif(1.-jpCarre(dot(n,normalize(JSoleil))))):0.;
    vec3 x=p+n*((.94+rasant)*texel+.0015+.3*rasant*min(.06,pix));
    vec2 uv=(x.xy-JSoleil.xy*x.z-ombres.xy)*ombres.zw;
    vec2 e=ombres.zw*(texel*.78+min(.06,pix)*.35);
    // Une source large adoucit les ombres et laisse du jour sous les petits reliefs.
    if(JPStyle) e*=1.+.64*smoothstep(.70,1.,JPDessin.y);
    float z=(zCarte.x-x.z-texel*.65)*zCarte.y;
    float s=texture(soleil,vec3(uv,z))*.32;
    s+=.17*texture(soleil,vec3(uv+e*vec2(.34,1.),z));
    s+=.17*texture(soleil,vec3(uv-e*vec2(.34,1.),z));
    s+=.17*texture(soleil,vec3(uv+e*vec2(1.,-.34),z));
    s+=.17*texture(soleil,vec3(uv-e*vec2(1.,-.34),z));
    return 1.-s;
}

void main(){
    ivec2 q=ivec2(gl_FragCoord.xy), taille=textureSize(peinture,0);
    vec2 uv=gl_FragCoord.xy/vec2(taille);
    vec3 papier=jpPapier(uv,pluie);
    float d=texelFetch(profondeur,q,0).x;
    if(d==1.) {
        if(JPStyle) {
            vec3 fond=mix(JPPapier,vec3(.097,.12,.213),jpNuit(t));
            vec3 direction=normalize(monde(uv,.5)-oeil);
            papier=JPBassin.x>0. ? jpFondRive(direction,t,part)
                                 : mix(fond*(1.008-.135*dot(uv-.5,uv-.5)),jpAzur(direction,t),part);
            papier=jpLarge(papier,direction,oeil,t,part);
        }else if(JPClimat==3){
            papier=heure.papier.rgb*(1.008-.136*dot(uv-.5,uv-.5));
            if(part>.001) papier=mix(papier,cmCiel(normalize(monde(uv,.5)-oeil),t,atlasCiel),part);
        }else papier=jpLointain(papier,normalize(monde(uv,.5)-oeil),part);
        float plume=0.;
        for(int i=0;i<4;i++){
            ivec2 r=clamp(q+voisins[i]*aa,ivec2(0),taille-1);
            float z=texelFetch(profondeur,r,0).x;
            if(JPClimat==3 && int(texelFetch(peinture,r,0).a*255.+.5)/16==15) continue;  // la comète est une lumière, sans contour : invisible de jour, elle ne laisse rien
            if(z<1.){
                vec3 p=monde((vec2(r)+.5)/vec2(taille),z);
                float force=texelFetch(volumes,r,0).z*2.;
                ivec2 r2=clamp(r+voisins[i]*aa,ivec2(0),taille-1);
                float plein=texelFetch(profondeur,r2,0).x<1. ? 1.:0.;
                plume=max(plume,jpPositif(.49*plein*jpPression(p)*(.52+.48*force)));
            }
        }
        if(JPClimat==3) plume*=.31;
        sortie=vec4(mix(papier,JPStyle?JPEncre:JEncre,plume*(JPStyle?JPDessin.x:1.)),1.);
        return;
    }
    vec3 p=monde(uv,d);
    vec4 e=texelFetch(volumes,q,0), c=texelFetch(peinture,q,0);
    vec3 n=jpNormale(e.xy);
    vec3 v=perspective?normalize(oeil-p):-avant;
    int code=int(c.a*255.+.5), m=code/16;
    float pix=pas*(perspective?dot(avant,p-oeil):1.);
    float ombre=portee(p,n,pix)*(1.-.18*pluie);
    if(JPStyle && JPBassin.z==0.) ombre*=1.-.56*smoothstep(.78,1.,JPDessin.y);
    // Effet « pieds » : le carré de quatre points entier, sans ce qui appartient à un autre plan.
    vec2 pose=vec2(0.);
    if(JPEffetPieds.x+JPEffetPieds.y+JPEffetPieds.z>0. && m!=10){
        float loin=dot(avant,p-oeil), jeu=.006+9.*pix/max(.10,abs(dot(n,v))), poids=.0001;
        ivec2 coin=ivec2(floor((vec2(q)+.5)*.5-1.5)), fin=(taille+1)/2-1;
        for(int i=0;i<16;i++){
            ivec2 r=clamp(coin+ivec2(i%4,i/4),ivec2(0),fin);
            vec4 lu=texelFetch(pieds,r,0);
            float w=lu.z<0.?0.:jpPositif(1.-abs(lu.z-loin)/jeu);
            pose+=w*lu.xy; poids+=w;
        }
        pose/=poids;
        ombre=max(ombre,JPEffetPieds.x*pose.x);
    }
    float ciel=1.;
    if((JPClimat==0 || JPClimat==2) && pluie>.0 && code%16!=0 && (m==0 || m==1 || m==2 || m==6 || (JPClimat==2 && (m==5 || m==7 || m==9))))
        ciel=jpAbri(hauteurs,(p.xy-carte.xy)*carte.zw,p.z,zCarte);
    vec3 col=jpPeinture(p,n,v,c.rgb,m,pix,ombre,pluie*float(code%16)/15.,ciel,t);
    if(pose.y>0.) col*=mix(vec3(1.),JPStyle?.62*JPOmbre:JLilas*vec3(.66,.66,.80),pose.y*(m==5?.5:1.));
    float force=clamp(e.z*2.,0.,1.72);
    float pression=jpPression(p);
    float ligne=0.;
    vec4 libre=vec4(0.);
    float usee=0.;
    for(int i=0;i<4;i++){
        ivec2 r=clamp(q+voisins[i]*aa,ivec2(0),taille-1);
        vec4 f=texelFetch(volumes,r,0);
        float z=texelFetch(profondeur,r,0).x;
        vec3 u=monde((vec2(r)+.5)/vec2(taille),z)-p;
        float relief=abs(dot(n,u))/pix;
        float bord=smoothstep(1.7,5.7,relief);
        float pli=1.-smoothstep(.41,.84,dot(n,jpNormale(f.xy)));
        float trait=max(.47*pli,e.w!=f.w?.39:0.);
        if(JPEffetTrait.x+JPEffetTrait.y>0. && z<1.){
            // Effet « trait ». Plus l'arête est vive, plus le trait pèse. Une arête qui sort est usée, elle s'éclaircit au lieu de se cerner.
            vec3 autre=jpNormale(f.xy);
            float vive=1.-dot(n,autre), sort=dot(autre-n,u)/pix;
            float polie=smoothstep(.10,.60,sort)*smoothstep(.02,.22,vive)*(1.-smoothstep(3.,9.,relief));
            trait=mix(trait,max(.62*smoothstep(.10,1.05,vive)*(1.-.75*polie),e.w!=f.w?.39:0.),JPEffetTrait.x);
            if(m!=5 && m!=4 && m!=10) usee=max(usee,polie);
        }
        float large=(m==5?.50:(m==2?.72:1.));
        libre[i]=(z==1. || e.w!=f.w)?0.:(1.-bord)*(1.-.62*pli);
        float charge=max(bord*(z>d?.93:.045),trait*large*force*(z<d?1.-bord:1.));
        if(z==1.) charge=.99;
        ligne=max(ligne,jpPositif(charge*(.44+.66*pression)));
    }
    if (aa>1) {
        for(int i=0;i<4;i++){
            ivec2 r=clamp(q+voisins[i],ivec2(0),taille-1);
            vec4 f=texelFetch(volumes,r,0);
            float z=texelFetch(profondeur,r,0).x;
            if(z==1.) ligne=1.;
            else if(e.w!=f.w && z>=d) ligne=max(ligne,min(.86,.64*force*pression)*(m==5?.52:1.));
        }
    }
    float poli=1.+.30*JPEffetTrait.y*usee*(1.-.5*ombre)*(1.-smoothstep(.012,.05,pix))*min(1.,force);
    // Effet « fenetres » : à pied, la lampe des pièces sort par les vitres, d'autant plus que la lumière du lieu baisse.
    float lueur=0.;
    if(JPEffetFenetres.x>0. && m!=10){
        for(int i=0;i<8;i++){
            if(float(i)>=nombreBaies) break;
            lueur+=jpBaie(p,n,baie[3*i],baie[3*i+1],baie[3*i+2],pix);
        }
        lueur*=part*(JPStyle?smoothstep(.35,.9,jpNuit(t)):(JPClimat==0 || JPClimat==3?1.:.8*ombre));
    }
    if(JPStyle){
        if(JPBassin.z>0.) col=jpMatiereRive(col,p,n,v,c.rgb,m,ombre,t);
        if((JPEffetFoyers.x>0. || JPEffetFoyers.z>0.) && m!=10){
            // Le bord d'un auvent ou d'un parasol se fond au sol sur un demi-mètre.
            vec2 dessous=(p.xy-carte.xy)*carte.zw, large=carte.zw;
            float toit=1.-.28*jpAbri(hauteurs,dessous,p.z+.49,zCarte);
            for(int i=0;i<4;i++){
                float angle=1.570796*float(i)+.39;
                toit-=.18*jpAbri(hauteurs,dessous+large*.42*vec2(cos(angle),sin(angle)),p.z+.49,zCarte);
            }
            col=jpSousToit(col,c.rgb,n,v,m,toit,ombre,jpNuit(t));
        }
        // Le tissu très fin garde sa couleur jusqu’au bout des fibres.
        if(m==4) ligne*=smoothstep(.005,.09,e.z);
        // Huit voisins proches sur deux cercles. Un relief lointain ne noircit pas le bord.
        float creux=0.;
        if(m!=10 && pix<.05){
            float anneau=clamp(.092/max(pix,.0001),2.,24.);
            // Huit points fixes recopient en escalier la silhouette des objets
            // sur le mur voisin. Vingt points à poids réduit la fondent.
            int points=JPEffetFoyers.x>0.?20:8;
            for(int i=0;i<points;i++){
                float angle=2.39996*float(i);
                float r0=anneau*(.26+.784*float(i)/float(points));
                ivec2 r=clamp(q+ivec2(round(r0*vec2(cos(angle),sin(angle)))),ivec2(0),taille-1);
                float z=texelFetch(profondeur,r,0).x;
                vec3 h=monde((vec2(r)+.5)/vec2(taille),z)-p;
                float longueur=length(h);
                creux+=max(0.,dot(n,h)/max(.001,longueur)-.104)*(1.-smoothstep(.028,.28,longueur));
            }
        }
        if(JPEffetFoyers.x>0.) creux*=.4;
        col*=1.-min(.47,(.147+.062*JPBassin.z)*creux)*(1.-smoothstep(.03,.05,pix));
        col=jpMine(jpLampe(col*poli,c.rgb,lueur),ligne,libre,pix,m);
        if(JPBassin.y>0.) col=jpBrumeBasse(col,p,v,jpNuit(t),t);
        float air=part*JPAir.x*(1.-exp(-.051*max(0.,length(p-oeil)-2.)));
        vec3 voile=jpVoile(jpNuit(t));
        if(JPLointain.y>0.){
            // L'air du quartier est plus chaud au terme de la rue.
            float portee=length(p-oeil);
            float fuite=smoothstep(5.+5.*(1.-part),43.+7.*(1.-part),portee);
            float densite=JPLointain.y*(.18+.82*fuite)*smoothstep(3.,21.,portee);
            float soleil=JPLointain.z*(.33+.67*smoothstep(12.,37.,portee));
            voile=mix(voile,JPHorizon,soleil);
            air=max(air,densite);
        }
        sortie=vec4(mix(col,voile,air),1.);
        return;
    }
    if(JPClimat==3){
        if(m>=14){
            float nuit=heure.astre.w;
            float phase=fract(t/180.)*180.;
            vec3 eclat=c.rgb;
            if(m==14){
                vec3 jour=c.rgb*mix(vec3(1.),heure.brume.rgb,.19);
                float ourlet=smoothstep(.65,.94,dot(n,normalize(vec3(.39,-.64,.58))));
                vec3 soir=c.rgb*vec3(.249,.337,.58)+.078*heure.bord.rgb;
                soir+=.086*ourlet*heure.bord.rgb;
                eclat=mix(jour,soir,nuit);
            }else{
                float presence=smoothstep(57.,91.,phase)-smoothstep(141.,154.,phase);
                eclat=mix(heure.papier.rgb,c.rgb*1.117,presence);
            }
            sortie=vec4(mix(eclat,heure.papier.rgb,smoothstep(.03,1.,part)),1.);
            return;
        }
        col=jpVille(p,n,v,c.rgb,m,pix,ombre,e.w,ligne,heure);
        lueur*=heure.astre.w;
        ligne*=.51-.37*jpPositif(dot(n,heure.astre.xyz))*(1.-ombre)*(1.-heure.astre.w);
        col=jpMine(jpLampe(col*poli,c.rgb,lueur),ligne,libre,pix,m);
        float fuite=perspective?part*.46*smoothstep(5.,68.,length(p-oeil)):0.;
        sortie=vec4(mix(col,heure.brume.rgb,fuite),1.);
        return;
    }
    col=jpMine(jpLampe(col*poli,c.rgb,lueur),ligne,libre,pix,m);
    float brume=perspective?part*.30*smoothstep(7.,47.,length(p-oeil)):0.;
    sortie=vec4(mix(col,vec3(.85,.84,.91),brume),1.);
}
