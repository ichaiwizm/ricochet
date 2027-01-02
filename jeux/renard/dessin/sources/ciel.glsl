// Couleurs de papier, sRGB. Les hauteurs sont angulaires, en radians.
vec4 cmLire(sampler2D carte,vec2 uv){return textureLod(carte,uv,0.);}
float cmVoile(float x){return 1./(1.+x*x);}
float cmPoint(vec2 p,float r){return (r*r)/(r*r+dot(p,p));}
float cmHasard(float x){return fract(fract(x*.1031)*(fract(x*.0973)+19.19)*17.17);}

vec3 cmFeu(vec2 p,float t){
    vec3 glace=vec3(.39,.87,1.);
    vec3 rose=vec3(1.,.34,.64);
    float age=t-120.;
    float u=.34+.0075*age;
    float q=p.x+u;
    float v=p.y+.021*u*u;
    float a=max(0.,q);
    float b=v-.021*a*a;
    float taille=.23+.77*smoothstep(82.,122.,t);
    float train=smoothstep(-.012,.03,q)*(1.-smoothstep(.0,.95*taille,a));
    float l=.0013+.030*a;
    float fil=cmVoile(b/(.0009+.005*a));
    float voile=cmVoile(b/l);
    float r=b+.078*a+.049*a*a;
    float poussiere=cmVoile(r/(l*1.52));
    vec3 c=train*(glace*(.50*fil+.49*voile)+rose*(.44*poussiere+.37*cmVoile(r/(.0007+.009*a))));
    float fibre=sin(2150.*b/(1.+12.*a)+3.*sin(24.*q+t*.37));
    c+=train*(glace*voile+rose*poussiere)*(.068*fibre+.03);
    vec2 h=vec2(q,v);
    float noyau=cmPoint(h,.0044*taille);
    c+=taille*glace*(.22*cmPoint(h,.031)+1.32*noyau);
    c+=vec3(1.)*cmPoint(h,.0028)*1.3;
    vec2 f=vec2(.82*q-.57*v,.57*q+.82*v);
    c+=vec3(.85,.96,1.)*.67*(cmPoint(f*vec2(.09,1.),.001)+cmPoint(f*vec2(1.,.08),.001));
    if(age>=0.){
        float e=min(age,38.);
        float flash=cmVoile(e*2.7);
        c+=flash*(.25*cmPoint(h,.085)+.58*cmPoint(f*vec2(.02,1.),.0017))*vec3(1.,.89,.94);
        // Fragments balistiques, éventail de vitesses après la séparation.
        float chute=e*e*.00064;
        vec2 limite=vec2(.035+.026*e,.044+.022*e);
        if(abs(f.x)<limite.x && abs(f.y+chute)<limite.y){
            for(int i=0;i<14;i++){
                float k=float(i);
                float m=cmHasard(k+3.);
                float s=cmHasard(k+66.);
                vec2 dir=vec2((k-6.5)*.0034,(s-.71)*.022);
                vec2 d=f-dir*e+vec2(0.,chute);
                float d2=dot(d,d);
                if(d2>.023) continue;
                // Chaque halo s'éteint en cercle avant de toucher le bord
                // le plus proche ou la limite du calcul individuel.
                vec2 marge=limite-abs(dir)*e;
                float rayon=min(.15,min(marge.x,marge.y));
                float halo=1.-smoothstep(.20*rayon*rayon,rayon*rayon,d2);
                vec2 axe=normalize(dir+vec2(.0062,-.0043-.00128*e));
                float x=-dot(d,axe);
                float y=dot(d,vec2(-axe.y,axe.x));
                float raie=smoothstep(-.001,.002,x)*(1.-smoothstep(0.,min(.001+e*.008,.037+.106*m),x));
                // La raie mesure au plus .143. Sa largeur s'annule aussi
                // avant le cercle de calcul, sans rogner sa pointe.
                raie*=1.-smoothstep(.010,.024,abs(y));
                float fin=smoothstep(.22,2.1,e)*(1.-smoothstep(6.+12.*m,20.+16.*m,e));
                float g=.48+.72*m;
                c+=mix(rose,glace,step(.46,m))*fin*g*(halo*(cmPoint(d,.00165)*1.72+.21*cmPoint(d,.009))+
                    raie*(cmVoile(y/(.00052+.005*abs(x)))*.74+.13*cmVoile(y/.004)));
            }
        }
    }
    return c*taille*(smoothstep(57.,98.,t)-smoothstep(137.,154.,t));
}

vec3 cmCiel(vec3 d,float t,sampler2D carte){
    t=fract(t/180.)*180.;
    float jour=t*.034906585;
    float n=smoothstep(78.,105.,t)-smoothstep(150.,170.,t);
    float a=smoothstep(40.,84.,t)-smoothstep(143.,167.,t);
    float lampes=smoothstep(55.,100.,t)-smoothstep(152.,175.,t);
    float h=.279-.39*(smoothstep(0.,89.,t)-smoothstep(150.,180.,t));
    float az=-1.87+.22*sin(jour);
    vec3 sol=vec3(sin(az)*cos(h),-cos(az)*cos(h),sin(h));
    float phi=atan(d.x,-d.y+1.e-7);
    float y=asin(clamp(d.z,-1.,1.));
    float u=.5+.159154943*phi;
    float z=max(y,0.);
    float ouest=.5+.5*dot(d,sol);
    float chaud=ouest*ouest*ouest;
    vec3 zenith=mix(mix(vec3(.18,.48,.83),vec3(.28,.29,.69),a),vec3(.075,.12,.35),n);
    vec3 air=mix(mix(vec3(.44,.81,.94),vec3(.35,.76,.86),a),vec3(.19,.34,.70),n);
    vec3 bas=mix(mix(vec3(1.,.77,.57),vec3(1.,.52,.62),a),vec3(.67,.54,.83),n);
    if(y<0.){
        // La rive a une épaisseur. Ses lumières passent par de courtes
        // touches horizontales dont la taille croît avec la proximité.
        float rive=cmVoile(y/.026);
        float loin=-y/(.23-y);
        float s=loin*39.;
        float rang=floor(s);
        float k=cmHasard(rang+91.);
        float arc=fract(64.*u+k+sin(jour*7.+rang)*.12);
        float mi=cmHasard(floor(64.*u+k+sin(jour*7.+rang)*.12)+47.*rang);
        float onde=fract(s)-.23-.51*mi+.043*sin(phi*64.+jour*9.+rang);
        float lame=(1.-smoothstep(.022,.115,abs(onde)))*(1.-smoothstep(.02,.13+.27*mi,abs(arc-.5)));
        float reflet=cmVoile((phi-az)/(.055+.18*abs(y)));
        float anime=cmLire(carte,vec2(u+.006*k,(61.5+11.*fract(rang/11.))/1536.)).a;
        vec3 c=mix(mix(vec3(.25,.50,.70),vec3(.11,.18,.43),n),bas,.34*rive);
        c+=vec3(.095,.12,.17)*lame;
        c+=vec3(1.,.72,.39)*((.09+.65*lame)*reflet*(1.-n)+anime*rive*lampes*(.06+.89*lame));
        c=mix(mix(vec3(.33,.32,.56),vec3(.13,.16,.38),n),c,smoothstep(.001,.003,-y));
        return clamp(c,0.,1.);
    }
    vec3 c=mix(air,zenith,smoothstep(.22,1.42,z));
    c=mix(bas,c,smoothstep(.035,.48+.19*a,z));
    c+=vec3(.22,.08,.005)*chaud*(1.-n)*(1.-smoothstep(.05,.81,z));
    float dist=length(d-sol);
    c+=vec3(1.,.86,.45)*(.16*cmVoile(dist/.23)+.27*cmVoile(dist/.079)+
                           .20*(1.-smoothstep(.030,.032,dist)))*(1.-n);
    if(n>.001){
        vec2 st=cmLire(carte,vec2(u+.006*sin(jour),min(.999,(361.+750.*z)/1536.))).ba;
        float scintille=.87+.13*sin(t*2.7+phi*158.+y*713.);
        c+=n*smoothstep(.09,.26,z)*(1.-smoothstep(1.38,1.56,z))*
           (vec3(.28,.38,.65)*st.y*.32+vec3(.93,.97,1.)*st.x*scintille);
    }
    // Deux passages d'avions à des altitudes différentes.
    float avion=dot(d,normalize(vec3(.49,.53,.74)));
    float train=smoothstep(-.86,-.33,phi)*(1.-smoothstep(.44,.46,phi+.24*sin(jour)));
    c+=train*vec3(1.,.79,.58)*(.30-.26*n)*(cmVoile(avion/.0014)+.34*cmVoile(avion/.005));
    float autre=dot(d,normalize(vec3(.24,-.15,.84)));
    c+=smoothstep(-2.56,-2.53,phi)*(1.-smoothstep(-1.3,-1.23,phi))*vec3(1.,.74,.57)*(.4-.28*n)*cmVoile(autre/.0018);
    if(t>57. && t<154. && phi>-.62 && phi<1.65 && y<1.29){
        vec2 p=vec2(phi-.655,y-.40);
        // La lueur et les deux traînées s'éteignent sur une ellipse
        // intérieure au champ, sans en dessiner les quatre côtés.
        vec2 arc=vec2((phi-.515)/1.125,(y-.32)/.96);
        float fondu=1.-smoothstep(.60,1.,dot(arc,arc));
        c+=fondu*cmFeu(vec2(-.82*p.x+.57*p.y,.57*p.x+.82*p.y)-vec2(.34,0.),t);
    }
    if(y>.015 && y<1.1){
        vec2 nu=cmLire(carte,vec2(u+.014*sin(jour),y*.63661977)).rg;
        vec3 creux=mix(mix(vec3(.48,.54,.81),vec3(.48,.36,.72),a),vec3(.19,.24,.55),n);
        vec3 flanc=mix(mix(vec3(1.,.77,.69),vec3(1.,.51,.64),a),vec3(.43,.48,.80),n);
        vec3 orFin=mix(vec3(1.,.98,.73),vec3(.64,.77,1.),n);
        vec3 ton=mix(creux,flanc,smoothstep(.22,.67,nu.y));
        ton=mix(ton,orFin,smoothstep(.65,.94,nu.y));
        ton+=chaud*(1.-n)*vec3(.31,.18,.04);
        c=mix(c,ton,nu.x*.94);
    }
    // Disque du couchant à travers la dernière épaisseur de vapeur.
    if(dist<.095){
        float disque=(1.-smoothstep(.030,.032,dist))*(1.-n);
        c=mix(c,vec3(1.,1.,.945),disque*.9);
    }
    if(y<.306){
        vec2 ville=cmLire(carte,vec2(u,clamp((60.+y*977.85)/1536.,.0004,.2339))).ba;
        vec3 loin=mix(bas,vec3(.51,.42,.73),.31);
        vec3 pres=mix(vec3(.32,.33,.61),vec3(.105,.16,.41),n);
        vec3 villeTon=mix(loin,pres,ville.x);
        villeTon+=vec3(1.,.74,.37)*ville.y*smoothstep(.96,1.15,lampes+ville.y*.63);
        c=mix(c,villeTon,smoothstep(.0,.16,ville.x));
    }
    return clamp(c,0.,1.);
}
