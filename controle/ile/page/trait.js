// Second dessin de l'île : papier, trait d'encre, deux tons par matière, jour et nuit. Couleurs directes, comme sur du papier.
import { COMMUN, SCENE, NAIT, goutteV as GV } from './nuanceurs.js';
const BASE = COMMUN + /* glsl */`
uniform float uNuit;
vec3 heure(vec3 c,float eclat){ vec3 n=mix(c*vec3(.43,.46,.72)+vec3(.02,.03,.08),c*vec3(.62,.88,.98),eclat); return mix(c,n,uNuit); }
vec3 encre(){ return mix(vec3(.24,.155,.215),vec3(.065,.06,.155),uNuit); }
float soleil(vec3 p,vec3 N,vec3 n){ float o=dot(N,uSoleil)>0.?ombre(p,N):0.; return smoothstep(.40,.60,o)*smoothstep(.02,.10,dot(n,uSoleil)); }
`;
const SORTIES = /* glsl */`layout(location=0) out vec4 sortie; layout(location=1) out vec4 trait;\n`;

// ---------- pierre, tuiles, jardins : hachures et joints dessinés dans le plan de chaque face ----------
const PLAN = /* glsl */`
float hh(vec2 p){ p=fract(p*vec2(.1031,.1030)); p+=dot(p,p.yx+33.33); return fract((p.x+p.y)*p.x); }
void plan(vec3 p,vec3 N,out vec2 q,out float h,out float sol){ vec3 W=abs(p.z)>abs(p.x)?vec3(0.,0.,sign(p.z)):vec3(sign(p.x),0.,0.); if(abs(p.y)>max(abs(p.x),abs(p.z))) W=vec3(0.,sign(p.y),0.);
  h=dot(p,W)-4.5; sol=dot(N,W); vec3 A=abs(W.y)>.5?vec3(1,0,0):vec3(0,1,0), B=cross(W,A); q=abs(sol)>.6?vec2(dot(p,A),dot(p,B)):vec2(dot(p,abs(dot(N,A))>abs(dot(N,B))?B:A),h); }
float ligne(float v,float l,float e){ float d=abs(fract(v)-.5); return smoothstep(.5-l-e,.5-l,d); }
float hachures(vec2 q,float pas,float px){ float w=(texture(uB2,q*.6).r-.5)*.12; float l=ligne((q.x+q.y*.75+w)/pas,.05,px/pas*1.3); return l*smoothstep(.54,.60,texture(uB2,q*.33+.2).g)*smoothstep(.35,.45,texture(uB2,vec2(floor((q.x+q.y*.75+w)/pas+.5)*.37,(q.y-q.x*.75)*.5)).r)*(1.-smoothstep(.10,.32,px/pas)); }
`;
export const palaisF = BASE + PLAN + SORTIES + /* glsl */`
in vec3 vP; in vec3 vN; in float vAO; in float vBrut; uniform sampler3D uRecoins;
void main(){ vec3 N=normalize(vN), p=vP; int m=int(vAO*8.+.5); float px=length(uOeil-p)*.0007; vec2 q; float h,sol; plan(p,N,q,h,sol);
  float s=soleil(p,N,N), b=texture(uB3,p*.10).r, b2=texture(uB3,p*.33).g, g=texture(uB2,q*.55).r; float creux=texture(uRecoins,(p+N*.2)/17.2+.5).r; vec3 clair,sombre,E=encre(),c; float id=float(m)+1.;
  if(vBrut>.5){ id=6.+vBrut*3.; creux=0.; }   // un bloc encore brut
  float lav=smoothstep(.43,.50,g*.6+b2*.4);
  if(m==0){ clair=mix(vec3(.985,.905,.795),vec3(.955,.845,.775),lav); sombre=mix(vec3(.775,.675,.815),vec3(.690,.590,.770),lav); c=mix(sombre,clair,s);
    if(abs(N.x)+abs(N.y)+abs(N.z)<1.05) c=mix(c,c*vec3(.96,.93,1.),.5*step(sol,.5));
    float mo=smoothstep(.565,.575,b*.55+b2*.45+.055*smoothstep(.4,.0,h)*step(.5,sol)-.03*step(.5,sol)-.085*(1.-step(.5,sol)))*step(-.3,sol); float lim=smoothstep(.553,.565,b*.55+b2*.45+.055*smoothstep(.4,.0,h)*step(.5,sol)-.03*step(.5,sol)-.085*(1.-step(.5,sol)))*step(-.3,sol)-mo;
    if(vBrut>.5) mo=lim=0.;
    vec3 v=mix(vec3(.36,.50,.42),vec3(.62,.72,.32),s); v*=mix(1.,.86,smoothstep(.50,.53,g)); c=mix(c,v,mo); c=mix(c,mix(E,v,.35),lim*.55);
    vec2 t=sol>.6?vec2(.62,.62):vec2(.72,.34); vec2 u=q/t; u.x+=.5*mod(floor(u.y),2.)+.2*hh(vec2(floor(u.y),2.)); u+=(vec2(texture(uB2,q*.8).r,texture(uB2,q*.8+.5).g)-.5)*.10; float e=px*1.2; float j=max(ligne(u.x+.5-.5,.006,e/t.x),ligne(u.y,.008,e/t.y));
    float casse=smoothstep(.50,.56,texture(uB2,q*.9+.3).g); c=mix(c,E,j*casse*(1.-mo)*(sol>.6?.42:.62)*exp(-px*14.)); }
  else if(m==1){ float rg=h/.11, an=q.x/.13+.5*mod(floor(rg),2.); clair=vec3(.93,.45,.29); sombre=vec3(.62,.27,.38); c=mix(sombre,clair,s); c=mix(c,c*1.10+.03,step(.78,hh(floor(vec2(an,rg)))));  c=mix(c,E,ligne(rg+(texture(uB2,q).r-.5)*.3,.02,px*1.2/.11)*.75*(1.-smoothstep(.02,.07,px))); }
  else if(m==2){ vec2 f=abs(fract(q/vec2(.13,.19))-.5); float barre=smoothstep(.40,.44,max(f.x,f.y)); c=mix(vec3(.25,.33,.47),vec3(.20,.22,.38),step(.5,b2)); c=mix(c,vec3(1.75,1.18,.48),uNuit); c=mix(c,E,barre*(1.-smoothstep(.03,.09,px))*.9+.25*(1.-uNuit)*0.); }
  else if(m==3){ clair=vec3(.68,.90,.80); sombre=vec3(.44,.70,.76); c=mix(sombre,clair,s); float a=texture(uB2,q*.55+uTemps*.006).r, a2=texture(uB2,q*.55-uTemps*.007+.4).g; float v=a+a2-1.; float l=1.-smoothstep(.8,1.8,abs(v)/max(fwidth(v),1e-4)); c=mix(c,vec3(.93,1.,.95),l*.40); }
  else if(m==4){ clair=mix(vec3(.66,.77,.33),vec3(.58,.70,.30),lav); sombre=mix(vec3(.37,.52,.40),vec3(.32,.46,.40),lav); c=mix(sombre,clair,s); }
  else { clair=vec3(.98,.79,.33); sombre=vec3(.74,.50,.30); c=mix(sombre,clair,s); }
  if((m==0||m==4)&&vBrut<.5) c=mix(c,E,hachures(q,.085,px)*(m==4?.45:mix(.36,.12,s)));
  if(m!=2) c=mix(c,mix(c,vec3(.52,.42,.68),.30),smoothstep(.30,.42,creux)*(1.-s*.6));
  c=m==2?mix(c,c,1.):heure(c,m==3?.35:0.); sortie=vec4(c,1.); trait=vec4(N,id); }`;
export const rocheF = BASE + PLAN + SORTIES + /* glsl */`
in vec3 vP; in vec3 vN; in float vAO; in float vBrut;
void main(){ vec3 N=normalize(vN), p=vP; float px=length(uOeil-p)*.0007, sens=sign(p.y), s=soleil(p,N,N); vec2 q=p.xz; float b=texture(uB3,p*.10).r, b2=texture(uB3,p*.33).g, g=texture(uB2,q*.5).r; vec3 E=encre();
  float bord=max(abs(p.x),abs(p.z)), sous=smoothstep(4.68,4.64,abs(p.y)); float herbe=step(.47,N.y*sens+(b2-.5)*.5)*(1.-sous); float lav=smoothstep(.47,.50,g);
  vec3 r=mix(vec3(.72,.62,.78),vec3(.96,.86,.78),s), v=mix(mix(vec3(.37,.52,.40),vec3(.31,.45,.40),lav),mix(vec3(.68,.79,.35),vec3(.59,.71,.30),lav),s); vec3 c=mix(r,v,herbe);
  vec3 f=mix(vec3(.42,.70,.74),vec3(.76,.92,.80),s); float a=texture(uB2,q*.42+uTemps*.006).r+texture(uB2,q*.42-uTemps*.007+.4).g-1.; f=mix(f,vec3(.95,1.,.96),(1.-smoothstep(.8,1.8,abs(a)/max(fwidth(a),1e-4)))*.7); f=mix(f,r*.9,1.-smoothstep(.55,.7,N.y*sens)); c=mix(c,f,sous); { float br=step(.45,vBrut+(b2-.5)*.5); c=mix(c,mix(vec3(.775,.675,.815),vec3(.985,.905,.795),s),br); sous*=1.-br; }
  c=mix(c,E,hachures(q,.10,px)*.45*(1.-sous)); sortie=vec4(heure(c,sous*.35),1.); trait=vec4(mix(N,vec3(0.,sens,0.),.75),20.+2.*herbe+sous*0.); }`;
export const boisF = BASE + SORTIES + /* glsl */`in vec3 vP; in vec3 vN; in float vAO; in float vCoupe;
void main(){ if(vCoupe>0.) discard; vec3 N=normalize(vN); float s=soleil(vP,N,N); float l=smoothstep(.55,.60,texture(uB3,vP*vec3(1.6,.4,1.6)).r); vec3 c=mix(vec3(.33,.20,.28),vec3(.56,.37,.36),s); c=mix(c,encre(),l*.5); sortie=vec4(heure(c,0.),1.); trait=vec4(N,30.); }`;

// ---------- houppes : le feuillage en nuages ----------
export const houppeV = '#define SOMMETS\n' + BASE + NAIT + /* glsl */`
in float aT; in vec3 position; in vec3 aO, aN; in vec3 aD; uniform mat4 viewMatrix, projectionMatrix, uProjOmbre; uniform float uEnOmbre; out vec3 vP, vN, vL; flat out vec2 vD;
vec3 forme(vec3 d){ vec3 k=d*1.0+aD.z*17.3; float a=textureLod(uB3,k*.105,0.).r, b=textureLod(uB3,k*.26,0.).g; float r=1.+.42*(a-.5)*2.+.30*(.5-abs(b-.5)*2.)*.65; vec3 q=d*r; q.y*=q.y<0.?.36:.62; return q; }
void main(){ vec3 u=normalize(aN), t=normalize(cross(u,vec3(.31,.42,.85))), w=cross(t,u); mat3 M=mat3(t,u,w); vec3 d=normalize(position), e1=normalize(cross(d,vec3(.3,.9,.2))), e2=cross(d,e1);
  vec3 a=forme(d), b=forme(normalize(d+e1*.07)), c=forme(normalize(d+e2*.07)); vec3 n=normalize(cross(b-a,c-a)); if(dot(n,d)<0.) n=-n; float vt=sin(uTemps*.8+aD.z*30.)*.02;
  vP=aO+M*(a*aD.x*pousse(aT,.6)+vec3(vt,0.,vt*.6)); vN=M*n; vL=a; vD=aD.yz; gl_Position=uEnOmbre>.5?uProjOmbre*vec4(vP,1.):projectionMatrix*viewMatrix*vec4(vP,1.); }`;
export const houppeF = BASE + SORTIES + /* glsl */`in vec3 vP, vN, vL; flat in vec2 vD;
void main(){ vec3 N=normalize(vN); float b=texture(uB3,vP*.55).r, f=texture(uB3,vP*1.9).g; float o=dot(N,uSoleil)>0.?ombre(vP,N):0.; float l=dot(N,uSoleil)*.75+.25*N.y+(b-.5)*.9+(f-.5)*.35; l=min(l,mix(-.05,1.,smoothstep(.35,.6,o)));
  bool rose=vD.x>.5; vec3 c1=rose?vec3(.99,.70,.69):vec3(.70,.80,.36), c2=rose?vec3(.93,.50,.57):vec3(.50,.66,.33), c3=rose?vec3(.62,.33,.55):vec3(.27,.43,.40);
  vec3 c=mix(c3,c2,smoothstep(.00,.04,l)); c=mix(c,c1,smoothstep(.46,.50,l)); if(rose) c=mix(c,vec3(1.,.90,.86),smoothstep(.70,.72,f)*step(.05,l)); else c=mix(c,c3,smoothstep(.70,.72,f)*.6);
  sortie=vec4(heure(c,rose?.10:0.),1.); trait=vec4(N*.55,40.+floor(vD.y*7.)*.0+vD.y*6.); }`;
export const houppeOmbreF = /* glsl */`precision highp float; out vec4 sortie; void main(){ sortie=vec4(1.); }`;
export const feuilleF = BASE + SORTIES + /* glsl */`in vec3 vP, vN; in vec2 vU; flat in vec4 vD; uniform sampler2D uFeuilles;
void main(){ vec4 t=texture(uFeuilles,vU); if(t.a<.42) discard; vec3 N=normalize(vN); float s=soleil(vP,N,N); float r=fract(vD.y*7.31); vec3 c=vD.x>2.5?(r<.6?vec3(1.,.97,.90):r<.85?vec3(.97,.62,.66):vec3(.98,.80,.36)):mix(vec3(.30,.47,.40),vec3(.52,.68,.33),s*step(.35,r)); sortie=vec4(heure(c,0.),1.); vec3 a=abs(vP); trait=vD.x>2.5?vec4(0.,sign(vP.y),0.,22.):vec4(a.x>a.z?vec3(sign(vP.x),0.,0.):vec3(0.,0.,sign(vP.z)),1.); }`;

// ---------- papier du jour, ciel de nuit ----------
export const fondV = /* glsl */`in vec3 position; void main(){ gl_Position=vec4(position.xy,1.,1.); }`;
export const fondF = BASE + SORTIES + /* glsl */`uniform vec2 uTaille;
float nuage(vec2 p,float g){ float d=9.; for(int i=0;i<7;i++){ float f=float(i), x=(f-3.)*.085, r=.030+.050*fract(sin(f*7.1+g)*43.7)*(1.-abs(f-3.)/4.5); d=min(d,length(p-vec2(x,r*.35))-r-.012); } return max(d,-p.y+.004*sin(p.x*40.)); }
void main(){ float mi=min(uTaille.x,uTaille.y); vec2 s=(gl_FragCoord.xy-.5*uTaille)/mi, ex=.5*uTaille/mi; float px=1./mi, v=length(s/ex);
  vec3 j=mix(vec3(.985,.957,.905),vec3(.925,.880,.805),smoothstep(.55,1.45,v));
  for(int i=0;i<6;i++){ float f=float(i), t=uTemps*.010+f*.13; vec2 c=ex*vec2(.42+.13*sin(f*2.1)+.10*sin(t*3.),.70+.10*sin(f*4.3)+.03*sin(t*7.)); vec2 p=(s-c)/(.011+.004*sin(f*3.)); float aile=.62+.26*sin(uTemps*4.+f*2.); float x=abs(p.x); float d=abs(p.y-aile*sqrt(x+.02)*(1.35-x)); j=mix(j,encre(),(1.-smoothstep(.10,.10+px*90.,d))*step(x,1.15)*.9); }
  float y=s.y/ex.y*.5+.5; vec3 n=mix(vec3(.36,.52,.60),vec3(.055,.115,.27),smoothstep(-.05,.85,y));
  vec2 ce=floor(s*26.), fr=fract(s*26.)-.5; float a=fract(sin(dot(ce,vec2(12.98,78.23)))*43758.5), b=fract(a*71.3); float et=step(.90,a)*(1.-smoothstep(.03+.05*b,.05+.06*b,length(fr-(vec2(b,fract(b*13.))-.5)*.6))); n+=et*(.5+.5*sin(uTemps*(1.+b)+b*40.))*smoothstep(.25,.6,y)*.75;
  vec2 lu=s-ex*vec2(.68,.60); float R=.068; float dl=length(lu); n+=vec3(.20,.22,.20)*exp(-max(0.,dl-R)*14.)*.55; float cr=length(lu-vec2(.028,.020))-R*.86; vec3 cl=mix(vec3(.42,.50,.66),vec3(1.0,.97,.80),smoothstep(-px,px,cr)); vec2 an=mat2(.94,.34,-.34,.94)*lu; float ann=abs(length(an*vec2(1.,3.4))-R*1.75); float ligneA=1.-smoothstep(.0012,.0012+px*3.,ann/2.2);
  n=mix(n,vec3(.75,.82,.84),ligneA*.55*(dl<R&&an.y>0.?0.:1.)); n=mix(n,cl,1.-smoothstep(R-px,R+px,dl));
  for(int i=0;i<4;i++){ float f=float(i), cote=mod(f,2.)*2.-1.; vec2 c=ex*vec2(cote*(.72+.12*sin(f*5.)),.10+.17*sin(f*2.3+.6)-.12*f*.5)+vec2(sin(uTemps*.02+f)*.03,0.); float k=nuage((s-c)/(1.-.12*f),f*3.7)*(1.-.12*f); vec3 cn=mix(vec3(.25,.40,.49),vec3(.36,.52,.57),smoothstep(-.02,.09,s.y-c.y)); n=mix(n,cn,1.-smoothstep(-px,px,k)); n=mix(n,vec3(.63,.78,.78),(1.-smoothstep(px*.7,px*1.8,abs(k)))*.8); }
  sortie=vec4(mix(j,n,uNuit),1.); trait=vec4(0.); }`;

// ---------- le trait ----------
export const traitF = BASE + SCENE + /* glsl */`
uniform sampler2D uImage, uTrait; uniform mat4 uInv; uniform float uFin; in vec2 vU; out vec4 sortie;
void main(){ vec2 px=1./uTaille; vec3 c=textureLod(uImage,vU,0.).rgb; float z0=profA(vU);
  vec4 w=uInv*vec4(vU*2.-1.,1.,1.); vec3 rd=normalize(w.xyz/w.w-uOeil); float zz=min(z0,60.); vec3 P=uOeil+rd*zz/max(dot(rd,uAvant),.1); if(z0>70.) P=vec3(vU*uTaille*.02,0.);
  vec2 tr=(vec2(texture(uB3,P*.21).r,texture(uB3,P*.21+.37).g)-.5)*uFin*5.0*clamp(26./max(zz,1.),.45,1.); vec2 u=vU+tr*px; float ep=.72+.75*texture(uB3,P*.22+.6).r;     // la main tremble, la plume appuie plus ou moins
  float monde=.0175*uTaille.y*1.866/max(z0,1.); float r=clamp(monde,1.0*uFin,2.6*uFin)*ep; float zc=profA(u); vec4 t0=textureLod(uTrait,u,0.); float fort=0., fin=0.;
  for(int i=0;i<4;i++){ float a=float(i)*.7854+.3; vec2 d=vec2(cos(a),sin(a))*r*px; float z1=profA(u+d), z2=profA(u-d); vec4 a1=textureLod(uTrait,u+d,0.), a2=textureLod(uTrait,u-d,0.);
    float k=abs(z1+z2-2.*zc); fort=max(fort,smoothstep(.16,.34,k*(18./max(min(zc,60.),9.)+.35))); float n=length(a1.xyz-a2.xyz); fin=max(fin,smoothstep(.62,.95,n)*.92); fin=max(fin,step(.6,abs(a1.w-a2.w))*(a1.w>55.||a2.w>55.?.35:.85));
    vec2 D=d*1.9; float y1=profA(u+D), y2=profA(u-D); if(max(y1,y2)>70.&&min(y1,y2)<70.) fort=1.; }
  sortie=vec4(mix(c,encre(),max(fort,fin*.88)*.95),1.); }`;

// ---------- eau : aplats turquoise, lignes blanches ----------
const EAU = BASE + SCENE + /* glsl */`
float fil(float v,float l){ return 1.-smoothstep(l,l+1.,abs(v)/max(fwidth(v),1e-5)); }
vec3 surface(vec2 e,vec3 p,vec3 n,vec2 q,vec2 f,float ag,float an,float zi,float zf,float ech){ float t=uTemps, ph=fract(t*.4), ph2=fract(t*.4+.5), k=1.-abs(2.*ph-1.); vec2 a=(q-f*(ph-.5)*2.5)*ech, b=(q-f*(ph2-.5)*2.5)*ech+.37;
  float m=mix(texture(uB2,b).r,texture(uB2,a).r,k), m2=mix(texture(uB2,b*2.3+.2).g,texture(uB2,a*2.3+.2).g,k), dep=max(0.,zf-zi);
  vec2 er=e+(vec2(m,m2)-.5)*.010; if(profA(er)<zi) er=e; vec3 fo=textureLod(uOpaque,er,0.).rgb; float s=smoothstep(.4,.6,ombre(p,n))*smoothstep(0.,.1,dot(n,uSoleil));
  vec3 cl=mix(vec3(.27,.62,.70),vec3(.37,.79,.78),s), so=mix(vec3(.17,.46,.60),vec3(.20,.64,.70),s); vec3 c=mix(cl,so,smoothstep(.54,.57,m)*.75); c=mix(c,mix(vec3(.40,.74,.80),vec3(.52,.88,.85),s),smoothstep(.665,.68,m2)*.55); c=heure(c,.62);
  c=mix(fo,c,clamp(.50+dep*.42,0.,.88)); vec3 bl=heure(vec3(.965,1.,.985),.95);
  float l=fil(m-.56,.25)*smoothstep(.52,.58,m2)*.9+fil(m-.36,.2)*smoothstep(.56,.62,m2)*.7; l+=fil(dep-.055-.10*(m2-.4),.5)*step(dep,.2)*.9+(1.-smoothstep(.02,.035,dep))*.8;
  l+=fil(sin(an*15.-t*5.+(m-.5)*6.),.5)*smoothstep(.12,.35,ag)*smoothstep(.46,.52,m2+ag*.10); float ec=smoothstep(.66,.69,ag*.80+m2*.45+(m-.5)*.7-.05); c=mix(c,bl,clamp(l,0.,1.)*.9); return mix(c,bl,ec*.95); }
`;
export const lacF = EAU + /* glsl */`in vec3 vP; out vec4 sortie;
void main(){ vec2 e=gl_FragCoord.xy/uTaille; float zi=dot(vP-uOeil,uAvant), zf=profA(e); if(zf<zi) discard; float s=sign(vP.y), bc=max(abs(vP.x),abs(vP.z)); vec2 q=s<0.?vP.zx:vP.xz; float lit=1.-smoothstep(.53,.57,abs(q.x+2.4*sign(q.y)));
  if(bc>(abs(q.y)>abs(q.x)?mix(4.25,s>0.?4.3:4.62,step(.5,lit)):4.25)) discard; vec2 ar=vec2(abs(q.x)-3.45,q.y-(q.x>0.?-2.4:2.4)); float d=length(ar); vec2 f=vec2(-sign(q.x)*.10,sign(q.y)*.14); sortie=vec4(surface(e,vP,vec3(0.,s,0.),q,f,exp(-max(0.,d-.40)*1.4),d,zi,zf,.15),1.); }`;
export const nappeF = EAU + /* glsl */`in vec3 vP; flat in vec3 vN, vL; in vec4 vU; out vec4 sortie;
void main(){ vec2 e=gl_FragCoord.xy/uTaille; float zi=dot(vP-uOeil,uAvant), zf=profA(e); if(zf<zi||dot(uOeil-vP,vN)<=0.) discard; vec3 G=cross(vN,vL), A=abs(vN.y)>.5?vec3(1,0,0):vec3(0,1,0), B=cross(vN,A); float ag=0., an=9.;
  for(int i=0;i<8;i++){ vec3 d=vP-uImp[i].xyz; if(dot(vN,uImpN[i])<.9||abs(dot(d,vN))>.3) continue; float l=length(d); ag=max(ag,exp(-max(0.,l-uImp[i].w*.42)*2.)); an=min(an,l); }
  sortie=vec4(surface(e,vP,vN,vec2(dot(vP,A),dot(vP,B)),vec2(dot(G,A),dot(G,B))*vU.z,ag,an,zi,zf,.20),1.); }`;
export const chuteF = EAU + /* glsl */`in float vCoupe; in vec3 vP, vN, vL; in vec4 vU; in vec2 vG; out vec4 sortie;
void main(){ if(vCoupe+.12*texture(uB2,vec2(vU.x*.9,vG.x)).r>.06) discard; vec2 e=gl_FragCoord.xy/uTaille; float zi=dot(vP-uOeil,uAvant), zf=profA(e); if(zf<zi) discard; float u=vU.x, k=vG.y, av=vU.y, q=uTemps-vU.z, s=vG.x, dl=vU.w;
  float o=(texture(uB2,vec2(u*.2+s,q*.22)).r-.5)*.16, uu=u+o; float a=texture(uB2,vec2(uu*1.15+s,q*.16)).r, b=texture(uB2,vec2(uu*2.9+s*2.,q*.26)).g, c0=texture(uB2,vec2(uu*.5+s*3.,q*.5)).g;
  float bo=dl-abs(u)+(texture(uB2,vec2(sign(u)*.3+s,q*.42)).r-.5)*.8*k*k; if(bo<0.) discard; float trou=smoothstep(.36,.35,a+(1.-smoothstep(.55,1.,k))*.4); if(trou>.5&&k>.6) discard;
  vec3 N=normalize(vN); if(dot(N,uOeil-vP)<0.) N=-N; float so=smoothstep(.4,.6,ombre(vP,vec3(0.))); vec3 c=mix(mix(vec3(.30,.66,.74),vec3(.44,.85,.83),so),mix(vec3(.19,.50,.63),vec3(.25,.69,.74),so),smoothstep(.50,.53,a)); c=heure(c,.70); vec3 bl=heure(vec3(.97,1.,.99),1.);
  c=mix(textureLod(uOpaque,e,0.).rgb,c,.84); float l=fil(b-.55,.45)*smoothstep(.40,.46,c0)+fil(a-.45,.4)*.8+smoothstep(.62,.64,b+.10*k)*.85*smoothstep(.2,.6,k); l+=(1.-smoothstep(.012,.022,bo))*k; l+=smoothstep(.70,.72,c0*.5+a*.3+smoothstep(.72,1.,av)*.42)*k; c=mix(c,bl,clamp(l,0.,1.)*.92);
  if(k>.5&&bo<.009+.0006*zi) c=mix(c,heure(vec3(.13,.40,.50),.5),.75);
  sortie=vec4(c,1.); }`;
export const goutteV = GV.replace('.004+.010*', '.009+.017*').replace('L*.55,.12', 'L*.20,.03');
export const goutteF = BASE + SCENE + /* glsl */`in vec2 vU; in float vA; in vec3 vP; in float vZ; out vec4 sortie; void main(){ if(dot(vU,vU)>1.||vA<.25||profA(gl_FragCoord.xy/uTaille)<vZ) discard; sortie=vec4(heure(vec3(.95,1.,.99),1.),1.); }`;
export const finalF = BASE + /* glsl */`uniform sampler2D uImage,uHalo; uniform float uVoile; in vec2 vU; out vec4 sortie;
void main(){ vec3 c=textureLod(uImage,vU,0.).rgb; c=min(c,vec3(1.))+textureLod(uHalo,vU,0.).rgb*vec3(.30,.24,.20)*uNuit; float g=texture(uB2,gl_FragCoord.xy*.00091).r*.35+texture(uB2,gl_FragCoord.yx*.0173).g*.35+GRAIN*.3; c*=1.+(g-.5)*.04; sortie=vec4(mix(vec3(.985,.957,.905),c,uVoile),1.); }`;
