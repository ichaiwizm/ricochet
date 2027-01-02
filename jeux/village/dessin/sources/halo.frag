#version 430
#include "lavis.glsl"
#include "ville.glsl"
#include "reflets.glsl"
#include "abri.glsl"
uniform sampler2D profondeur,peinture,volumes,hauteurs,sommet;
uniform vec3 oeil,avant;
uniform mat4 inverseCadre;
uniform vec4 carte;
uniform vec2 zCarte;
uniform float t,pas;
uniform bool perspective;
uniform int effet;
flat in vec4 centre,source;
flat in vec3 cache;
in vec2 delta;
out vec4 sortie;
vec3 position(vec2 uv) {
    vec4 a=inverseCadre*vec4(2.*uv-1.,2.*texture(profondeur,uv).r-1.,1.);
    return a.xyz/a.w;
}
void main(){
    vec2 uv=gl_FragCoord.xy/vec2(textureSize(profondeur,0));
    bool nappe=JPEffetFoyers.y>0. && perspective && source.w>0.;
    if(effet==0 && !nappe && dot(delta,delta)>1.) discard;
    vec3 p=position(uv);
    // Loin de la lampe et de sa lueur, rien ne change : inutile de chercher si elle est cachée.
    if(nappe && effet==0 && dot(delta,delta)>.25 && dot(p-source.xyz,p-source.xyz)>=source.w*source.w) discard;
    vec3 v=perspective?normalize(oeil-p):-avant;
    if(effet==2){
        sortie=source.w<0.?vec4(.74,.72,.81,jpFumee(p,v,source,t)):
                            vec4(.90,.99,.96,jpVapeur(p,v,source,t));
        return;
    }
    float r=max(.02,source.w);
    if(effet==1) {
        vec3 d=source.xyz-p;
        if(d.z<0. || d.z>5. || v.z<.025) discard;
        float largeur=.21+.13*r+.027*length(d.xy);
        if(abs(dot(d.xy,vec2(-v.y,v.x)))>largeur*length(v.xy)) discard;
    }
    float masque=dot(cache-source.xyz,v);
    float couvert=1.-smoothstep(.14,.37,masque/r);
    if(nappe && effet==0){
        // Hors de l'image, rien ne dit si la lampe est cachée.
        vec2 lieu=centre.xy*.5+.5;
        couvert=mix(couvert,.32,smoothstep(.43,.5,max(abs(lieu.x-.5),abs(lieu.y-.5))));
        if(dot(delta,delta)>1. && length(p-source.xyz)>=r) discard;
    }
    if(effet==1) {
        if(couvert<.005) discard;
        vec2 dessus=(p.xy-carte.xy)*carte.zw;
        float haut=zCarte.x-texture(hauteurs,dessus).x/zCarte.y;
        if(haut<p.z-.17) discard;
        couvert*=jpAbri(hauteurs,dessus,p.z+.072,zCarte);
        if(couvert<.005) discard;
        bool eau=round(255.*texture(sommet,dessus).x)==8.;
        ivec2 q=ivec2(gl_FragCoord.xy);
        float m=mod(round(texelFetch(peinture,q,0).w*255.),16.)/15.;
        float hum=eau?1.:m*smoothstep(.72,.96,jpNormale(texelFetch(volumes,q,0).xy).z);
        sortie=jpReflet(p,v,source,pas*(perspective?dot(avant,p-oeil):1.),t,hum*couvert);
        return;
    }
    float devant=1.-smoothstep(.14,.39,dot(p-source.xyz,v)/r);
    float aura=exp(-29.*dot(delta,delta))*couvert*devant;
    float diffusion=max(0.,1.-length(p-source.xyz)/r);
    float lueur=.51*aura+.35*diffusion*diffusion;
    if(JPStyle){
        float nuit=jpNuit(t);
        vec3 versLampe=source.xyz-p;
        float face=jpPositif(dot(jpNormale(texture(volumes,uv).xy),versLampe)/max(.001,length(versLampe)));
        float surface=diffusion*diffusion*(.33+.67*face)*(.54+.46*couvert);
        vec3 teinte=mix(vec3(1.,.797,.395),vec3(1.,.564,.227),nuit);
        if(JPBassin.z>0.){
            ivec2 q=ivec2(gl_FragCoord.xy);
            vec4 brut=texelFetch(peinture,q,0);
            bool emetteur=int(brut.a*255.+.5)/16==10;
            vec3 rebond=brut.rgb*vec3(1.65,.892,.464)+vec3(.316,.057,.021);
            vec3 rayons=mix(rebond,vec3(1.,.477,.121),.24);
            float portee=jpPositif(1.-jpCarre(length(versLampe)/r));
            float eclat=portee*portee*(.43+.57*face)*(.57+.43*couvert);
            float halo=aura*(.075+.16*nuit);
            float flux=JPBassin.z*(halo+(.126+1.12*nuit)*eclat);
            if(JPEffetFoyers.y>0.){
                // La lampe reste allumée de jour. Sa teinte vient de la
                // matière touchée et s'atténue avant le bord du halo.
                float diffusionJour=JPEffetFoyers.y*(1.-.86*nuit);
                float bas=jpPositif(versLampe.z/r);
                flux+=diffusionJour*(.09*aura+(.45+.34*bas)*eclat);
                rayons+=vec3(.093,.131,.078)*diffusionJour*brut.rgb;
            }
            if(emetteur){
                rayons=vec3(1.,.936,.832);
                flux=JPBassin.z*halo;
            }
            sortie=vec4(rayons,min(.89,flux));
        }else sortie=vec4(teinte,min(.79,(.22+.43*nuit)*aura+(.32+.73*nuit)*surface));
    }else if(JPClimat==3){
        vec2 lieu=centre.xy*.5+.5;
        float piece=texture(volumes,lieu).w;
        float facteur=jpAllume(piece,heure.bord.w);
        vec3 chaud=vec3(1.,.687,.351);
        vec3 ecart=p-source.xyz;
        float bas=jpPositif(-ecart.z/r);
        float etendue=max(1.56,1.58*r);
        float distanceMur=length(ecart*vec3(1.,1.,1.-.22*bas))/etendue;
        float pilier=1.-smoothstep(.2,1.,r/4.5);
        float devantMur=smoothstep(.0,.63,dot(jpNormale(texture(volumes,uv).xy),-ecart));
        float mur=jpCarre(jpPositif(1.-jpCarre(distanceMur)));
        float nappe=mur*(.44+.56*devantMur)*(.71+.29*couvert);
        nappe*=.9+.11*jpBain(p*vec3(.48,.37,.59));
        if(abs(p.z)<.06 || p.z>source.z+1.91) nappe=0.;
        float centreChaud=exp(-89.*dot(delta,delta))*couvert*devant;
        float foyer=(.19+.23*pilier)*centreChaud+(.21+.50*bas)*nappe;
        chaud=mix(chaud,vec3(1.,.567,.208),.5*bas);
        sortie=vec4(chaud,min(.83,foyer+.26*diffusion*diffusion)*facteur);
    }else if(JPClimat==2){
        float nappe=diffusion*diffusion;
        lueur=.65*aura+.69*nappe;
        sortie=vec4(1.,.642,.28,min(.81,lueur));
    }else if(JPClimat==1){
        sortie=vec4(1.,.805,.33,min(.82,.69*aura+.32*diffusion*diffusion));
    }else sortie=vec4(1.,.696,.305,min(.72,lueur));
}
