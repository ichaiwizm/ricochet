#version 430
#include "lavis.glsl"
#include "bassin.glsl"
#include "ville.glsl"
#include "ondes.glsl"
#include "rivage.glsl"
uniform sampler2DShadow soleil;
uniform sampler2D hauteurs,sommet,miroirVille;
uniform sampler2D dessous,fond,volumes;     // l'image et sa profondeur avant l'eau, seulement si le lieu le demande
uniform mat4 inverseCadre;
uniform vec2 pixels;
uniform vec4 carte;
uniform vec3 oeil,avant;
uniform float pas,t,part;
uniform bool perspective,flaque;
uniform vec4 ombres, chutes[3];
uniform vec2 zCarte;
in vec3 p,n,teinte;
in float lisiere;
out vec4 sortie;
vec3 monde(vec2 uv, float d){
    vec4 p=inverseCadre*vec4(uv*2.-1.,d*2.-1.,1.);
    return p.xyz/p.w;
}
void main(){
    vec3 v=perspective?normalize(oeil-p):-avant;
    float pix=pas*(perspective?dot(avant,p-oeil):1.);
    bool cascade=false;
    for(int i=0;i<3;i++){
        vec4 f=chutes[i];
        if(p.x>f.x-.15 && p.x<f.y+.15 && abs(p.y-f.z)<.91 && p.z>f.w-.14 && abs(n.z)<.7)
            cascade=true;
    }
    vec2 uv=(p.xy-JSoleil.xy*p.z-ombres.xy)*ombres.zw;
    float ombre=1.-texture(soleil,vec3(uv,(zCarte.x-p.z-.045)*zCarte.y));
    // Ce que l'eau recouvre, avant de la peindre. Une flaque, une cascade et la tranche d'un socle gardent leur dessin.
    bool profonde=JPEffetEau.x+JPEffetEau.y+JPEffetEau.z+JPEffetEcume.x+JPEffetEcume.y+JPEffetEcume.z>0. && !flaque && !cascade && n.z>.6;
    vec3 sous=vec3(0.),houle=vec3(0.,0.,0.);
    float verticale=0.,trajet=0.,contact=9.,plat=0.,loin=perspective?length(oeil-p):30.;
    if(profonde){
        houle=jpHoule(p.xy,t,pix/max(.12,abs(v.z)));
        vec2 ecran=gl_FragCoord.xy/pixels;
        vec2 o=ecran+houle.yz*(.012*JPEffetEau.y/(1.+.04*loin));
        float d=texture(fond,ecran).x;
        vec3 f=monde(ecran,d);
        ivec2 ici=ivec2(gl_FragCoord.xy);
        plat=jpNormale(texelFetch(volumes,ici,0).xy).z;
        if(d<1.) contact=p.z-f.z;                                                // sans la houle : l'écume reste contre la pierre
        d=texture(fond,o).x; f=monde(o,d);
        if(d<1. && f.z>p.z+.01){ o=ecran; d=texture(fond,o).x; f=monde(o,d); }   // jamais ce qui sort de l'eau
        sous=texture(dessous,o).rgb;
        verticale=d==1.?9.:max(0.,p.z-f.z);
        trajet=d==1.?40.:length(f-p);
    }
    // Les formes retournées ne valent qu'au niveau de l'eau : ni une flaque, ni une vasque plus haute.
    bool miroite=JPEffetReflet.x+JPEffetReflet.z>0. && !flaque && !cascade && n.z>.6 && abs(p.z-JPNiveau)<.12;
    vec4 formes=vec4(0.);
    if(miroite){
        if(!profonde) houle=jpHoule(p.xy,t,pix/max(.12,abs(v.z)));
        vec2 ecran=gl_FragCoord.xy/pixels;
        vec2 o=ecran+jpBrise(houle,loin);
        formes=texture(miroirVille,o);
    }
    if(JPClimat==1 && JPBassin.x>0. && !flaque && n.z>.71 && abs(p.z)<.074){
        vec2 ecran=gl_FragCoord.xy/pixels;
        float vague=jpBain(vec3(p.xy*vec2(.72,2.1),-.29*t));
        float crete=jpBain(vec3(p.xy*vec2(2.4,9.3)+vec2(.011*t,.34*t),.21*t));
        float ride=sin(p.x*3.1+p.y*23.4-1.6*t+1.6*vague+2.7*crete);
        // De près, la nuit, des rides irrégulières étalent la lueur des lanternes en nappe.
        float nappe=JPEffetLittoral.y*part*jpNuit(t);
        ride=mix(ride,.7*crete+.5*vague,nappe);
        vec2 decalage=vec2(.00091*crete+.00072*vague,.0011*ride+.0019*vague);
        decalage.y*=2.6+1.73*crete;
        decalage.x+=.0034*ride+.002*crete;
        vec2 pasEau=vec2(1.37,2.1)/pixels;
        pasEau+=vec2(.0021,.0027);
        vec4 retour=texture(miroirVille,ecran+decalage)*.4;
        retour+=texture(miroirVille,ecran+decalage+pasEau)*.15;
        retour+=texture(miroirVille,ecran+decalage-pasEau)*.15;
        pasEau.x=-pasEau.x;
        retour+=texture(miroirVille,ecran+decalage+pasEau)*.15;
        retour+=texture(miroirVille,ecran+decalage-pasEau)*.15;
        // La pénombre des branches s'élargit sur les rides. Les distances sont
        // celles du bassin en mètres, indépendantes du zoom et de la carte.
        float zEau=(zCarte.x-p.z-.045)*zCarte.y;
        vec2 rayon=ombres.zw*(.36+.07*vague);
        vec2 u=uv+ombres.zw*vec2(.042*crete,.03*ride);
        float diffuse=.12*(1.-ombre);
        diffuse+=.11*texture(soleil,vec3(u+rayon*vec2(.18,.32),zEau));
        diffuse+=.11*texture(soleil,vec3(u-rayon*vec2(.18,.32),zEau));
        diffuse+=.11*texture(soleil,vec3(u+rayon*vec2(.52,-.27),zEau));
        diffuse+=.11*texture(soleil,vec3(u-rayon*vec2(.52,-.27),zEau));
        diffuse+=.11*texture(soleil,vec3(u+rayon*vec2(.52,.82),zEau));
        diffuse+=.11*texture(soleil,vec3(u-rayon*vec2(.52,.82),zEau));
        diffuse+=.11*texture(soleil,vec3(u+rayon*vec2(.86,-.72),zEau));
        diffuse+=.11*texture(soleil,vec3(u-rayon*vec2(.86,-.72),zEau));
        ombre=jpPositif(1.-diffuse);
        // Une vague élargit l'image des sources le long de la verticale.
        // On filtre les foyers lumineux du miroir avant la brume. La partie
        // du rayon hors champ ne répète pas la dernière ligne de l'image.
        vec2 centre=ecran+decalage*vec2(.73,.88);
        float nuit=jpNuit(t);
        float souffle=.0;
        float largeur=.0034+.0011*vague;
        float hauteur=mix(.081,.046+.036*JPEffetLittoral.y*jpNuit(t),part);
        hauteur*=1.+JPEffetLittoral.z*(.21+.29*nuit);
        // Vue d'en haut, une lanterne ne couvre qu'un point : les rides l'étalent en nappe chaude.
        float large=JPEffetLittoral.y*nuit*(1.-part);
        hauteur*=1.+.35*large;
        float seuil=.52-.404*nuit;
        for(int k=-7;k<=7;++k){
            float a=float(k)/7.;
            float y=centre.y+a*hauteur;
            vec2 q=vec2(centre.x,y);
            vec2 pasFil=vec2(largeur*(1.+abs(a)),0.);
            q.x+=(nappe*.0062+large*.0055)*(float(k&1)*2.-1.)*(1.-.5*abs(a));
            vec4 fil=texture(miroirVille,q+pasFil*(.42*ride*(1.-.7*nappe)+.58*vague));
            float feu=smoothstep(seuil,seuil+.47,fil.r);
            float bord=smoothstep(.0,.018,min(y,1.-y));
            souffle+=feu*bord*(1.-a*a);
        }
        retour.rgb/=max(.012,retour.a);
        souffle*=.108*(.92+.19*ride+.21*crete)*(1.+2.2*large);
        sortie=vec4(jpEauDormante(p,v,teinte,retour,souffle,t,ombre,part,vague,ride,pix,.5/carte.z),1.);
        // De jour et à pied, l'eau abritée par un quai, un pont ou des rochers tourne à l'émeraude.
        float pres=JPEffetFoyers.x*part*(1.-nuit)*(1.-smoothstep(22.,38.,loin));
        if(pres>.01){
            float terre=0.;
            for(int i=0;i<16;i++){
                float angle=2.39996*float(i)+.5*vague;
                vec2 u=(p.xy+(.35+.17*float(i))*vec2(cos(angle),sin(angle))-carte.xy)*carte.zw;
                float haut=zCarte.x-textureLod(hauteurs,u,0.).x/zCarte.y;
                terre+=smoothstep(.10,.30,haut)*(1.-.035*float(i));
            }
            sortie.rgb*=mix(vec3(1.),vec3(.66,.80,.70),pres*smoothstep(.3,6.5,terre)*(1.-smoothstep(.45,.72,sortie.r)));   // l'écume reste blanche
        }
        return;
    }
    if(JPClimat==1 && !flaque){
        sortie=jpMer(p,normalize(n),v,teinte,pix,t,ombre);
        if(JPStyle){
            float nuit=jpNuit(t);
            vec3 jour=mix(sortie.rgb,teinte,.17);
            vec3 lune=jour*vec3(.212,.343,.538)+vec3(.013,.029,.074);
            float onde=jpBain(p*vec3(3.2,8.9,.26)+vec3(.02*t,.52*t,.07*t));
            lune+=vec3(.14,.28,.36)*smoothstep(.65,.94,onde)*max(0.,n.z);
            sortie.rgb=mix(jour,lune,nuit);
            // Seules les limites extérieures signalées par le maillage se fondent
            // dans la pleine mer quand on descend. Les hauts-fonds restent transparents.
            if(JPLointain.x>0. && lisiere>0. && part>0. && n.z>.55){
                vec3 large=jpLarge(sortie.rgb,-v,oeil,t,1.);
                float poids=smoothstep(.35,1.,part)*smoothstep(0.,1.,lisiere);
                sortie=mix(sortie,vec4(large,1.),poids);
            }
        }
        if(profonde){
            sortie=jpEauEpaisse(sortie,sous,verticale,trajet,houle,v,ombre,t,loin);
        }
        if(miroite) sortie=vec4(jpRenvoi(sortie.rgb,formes,v,houle,t),max(sortie.a,.9));
        if(profonde) sortie.rgb=jpEcume(sortie.rgb,p,contact,plat,t,pix,ombre,loin);
        return;
    }
    if(JPClimat==3){
        vec3 retour=reflect(-v,normalize(n));
        float vague=jpBain(vec3(p.xy*vec2(.78,2.1),-.28*t));
        float ride=sin(7.5*p.y+1.1*p.x-.73*t+1.3*vague);
        if(!perspective){
            // Le miroir du diorama ouvre le ciel au-dessus de la rive.
            // Le même rayon pour chaque dalle empêcherait tout reflet de se lire.
            vec2 q=(p.xy-carte.xy)*carte.zw;
            retour=normalize(vec3(.604,-.798,.419)
                   +vec3(.798,.604,0.)*((q.x-.695)*1.13)
                   +vec3(0.,0.,.75*(q.y-.195)));
        }
        retour=normalize(retour+vec3(.0018*ride,.0026*vague,.0031*ride+.005*vague));
        vec3 reflet=cmCiel(retour,t,atlasCiel);
        sortie=jpLac(p,n,v,reflet,pix,t,ombre,flaque,heure);
        if(n.z>.71 && abs(p.z)<.074){
            vec2 ecran=gl_FragCoord.xy/pixels;
            vec2 decalage=vec2(.00059*ride+.00068*vague,.0011*ride+.0019*vague);
            vec2 pasEau=vec2(1.37,2.1)/pixels;
            vec4 facade=texture(miroirVille,ecran+decalage)*.42;
            facade+=texture(miroirVille,ecran+decalage+pasEau)*.145;
            facade+=texture(miroirVille,ecran+decalage-pasEau)*.145;
            pasEau.x=-pasEau.x;
            facade+=texture(miroirVille,ecran+decalage+pasEau)*.145;
            facade+=texture(miroirVille,ecran+decalage-pasEau)*.145;
            facade.rgb/=max(.012,facade.a);
            float etincelle=smoothstep(.63,.91,reflet.r);
            float lueur=smoothstep(.55,.88,facade.r);
            float poids=facade.a*(.81+.19*lueur)*(1.-etincelle*(1.-lueur)*.81);
            if(!perspective){
                // À l'échelle de la maquette, les montants sombres entre les
                // fenêtres se perdent dans l'eau. Garder les reflets lumineux.
                float nuit=heure.astre.w;
                float fin=nuit*(1.-smoothstep(.19,.51,facade.r))*(1.-lueur);
                poids*=1.-.69*fin;
            }
            sortie.rgb=mix(sortie.rgb,facade.rgb,poids);
        }
        return;
    }
    sortie=jpEau(p,normalize(n),v,teinte,pix,t,ombre,flaque,cascade);
    if(!flaque){
        for(int i=0;i<3;i++){
            vec4 f=chutes[i];
            float bord=max(f.x-p.x,p.x-f.y);
            float pied=length((p.yz-f.zw+vec2(.34,0.))*vec2(.93,1.32));
            if(cascade && bord>-.18 && bord<.15 && abs(p.y-f.z)<.91){
                float arrachement=jpBain(vec3(p.xy*7.,p.z*2.7+t*5.));
                float arete=jpBain(vec3(p.xy*13.,p.z*8.4+t*16.));
                float fil=-bord-.061+.065*arrachement+.036*arete;
                sortie.a*=.06+.94*smoothstep(-.022,.021+pix,fil);
                sortie.rgb=mix(sortie.rgb,vec3(.94,.99,1.),1.-smoothstep(.006,.037+pix,abs(fil-.03)));
            }
            if(bord>.45 || pied>1.3) continue;
            float mousse=jpBain(p*4.7+vec3(0.,.62*t,1.3*t));
            float duvet=jpBain(p*11.+vec3(.24*t,.9*t,t));
            float distancePied=pied+.19*mousse+.098*duvet+max(.0,bord)*2.;
            float blanc=1.-smoothstep(.18,.69,distancePied);
            float liseron=1.-smoothstep(.02,.047+pix,abs(distancePied-.73));
            sortie.rgb=mix(sortie.rgb,vec3(.91,.97,.99),.86*blanc+.46*liseron);
            sortie.a=max(sortie.a,blanc);
        }
    }
    if(!miroite && !cascade && n.z>.65 && (flaque || v.z<.84)){
        vec3 rayon=jpMiroir(p,v,t);
        int mat=-1;
        float l=.12;
        for(int i=0;i<8;i++){
            vec3 q=p+rayon*l;
            vec2 u=(q.xy-carte.xy)*carte.zw;
            if(any(lessThan(u,vec2(0.))) || any(greaterThan(u,vec2(1.)))) break;
            float haut=zCarte.x-textureLod(hauteurs,u,0.).x/zCarte.y;
            if(haut>max(p.z+.10,q.z)){
                mat=int(textureLod(sommet,u,0.).x*255.+.5);
                break;
            }
            l=l*1.58+.14;
        }
        sortie=jpGlacis(sortie,p,v,rayon,mat,t,flaque);
    }
    if(JPStyle){
        float nuit=jpNuit(t);
        vec3 frais=mix(sortie.rgb,teinte,flaque?.21:.27);
        sortie.rgb=mix(frais,frais*vec3(.24,.35,.58)+.066*JPZenith,nuit);
    }
    if(profonde){
        sortie=jpEauEpaisse(sortie,sous,verticale,trajet,houle,v,ombre,t,loin);
    }
    if(miroite) sortie=vec4(jpRenvoi(sortie.rgb,formes,v,houle,t),max(sortie.a,.9));
    if(profonde) sortie.rgb=jpEcume(sortie.rgb,p,contact,plat,t,pix,ombre,loin);
}
