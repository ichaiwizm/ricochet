// Tout le dessin : roche, feuillage, eau, brume. Couleurs linéaires, Y vers le haut.
export const COMMUN = /* glsl */`
precision highp float; precision highp sampler3D; precision highp sampler2DShadow;
uniform vec3 uSoleil, uCSoleil, uOeil; uniform float uTemps;
uniform sampler2DShadow uOmbre; uniform mat4 uMatOmbre;
uniform sampler3D uB3; uniform sampler2D uB2, uCiel;
uniform vec4 uImp[8]; uniform vec3 uImpN[8];   // là où l'eau tombe : lieu et rayon, puis le haut de cette face
const float PI = 3.14159265;
#ifdef SOMMETS
#define GRAIN .5
#else
#define GRAIN fract(52.98*fract(dot(gl_FragCoord.xy,vec2(.0671,.00584))))
#endif
vec3 ciel(vec3 d){ vec2 u = vec2(atan(d.z, d.x)/(2.*PI)+.5, asin(clamp(d.y,-1.,1.))/PI+.5); vec3 c = textureLod(uCiel,u,0.).rgb; return c*c*3.9; }
vec3 ambiance(vec3 n){ return n.y>0. ? mix(vec3(.66,.60,.76),vec3(.40,.47,.86),n.y) : mix(vec3(.66,.60,.76),vec3(.84,.64,.62),-n.y); }
float ombre(vec3 p, vec3 n){
  vec4 q = uMatOmbre*vec4(p+n*.045,1.); vec3 s = q.xyz*.5+.5; if(any(greaterThan(abs(s-.5),vec3(.5)))) return 1.;
  float o=0.; float r=.0011; s.z-=.0012;
  for(int i=0;i<8;i++){ float a=float(i)*2.4+GRAIN*6.28; o+=texture(uOmbre,vec3(s.xy+vec2(cos(a),sin(a))*r*sqrt(float(i)+.5)*.62,s.z)); }
  return o/8.; }
float hautLocal(vec3 p){ return sign(p.y); }
`;
// ---------- la construction : uNe est l'horloge, TC l'instant où les piles sont complètes ----------
export const TC = 3.3;
export const NAIT = /* glsl */`
#define TC 3.3
uniform float uNe;
float pousse(float t0,float d){ float k=clamp((uNe-t0)/d,0.,1.); return 1.-(1.-k)*(1.-k)*(1.-k); }
`;
const PIECE = NAIT + /* glsl */`
in vec4 aC, aW;   // centre et départ ; d'où elle arrive et fin (positive : elle s'efface, négative : elle paraît d'un coup)
vec3 naitre(vec3 p){ float a=(uNe-aC.w)/.6; if(a<=0.||(aW.w>0.&&uNe>=aW.w)) return aC.xyz; if(aW.w<0.||a>=1.) return p; float e=1.-a; return aC.xyz+(p-aC.xyz)*mix(1.,.30,e*e*e)+aW.xyz*e*e*e; }
`;
const TERRE = NAIT + /* glsl */`
float leve(vec3 p){ return smoothstep(0.,1.,(uNe-TC-.05-.13*length(p.xz)-.12*sin(p.x*2.1+p.z*1.3))/.75); }
vec3 naitre(vec3 p){ return uNe<TC?vec3(0.):vec3(p.x,sign(p.y)*mix(min(abs(p.y),4.42),abs(p.y),leve(p)),p.z); }
`;
export const SCENE = /* glsl */`
uniform sampler2D uOpaque, uProf; uniform mat4 uVP; uniform vec2 uTaille; uniform vec2 uPlans; uniform vec3 uAvant;
float lin(float z){ return uPlans.x*uPlans.y/(uPlans.y-z*(uPlans.y-uPlans.x)); }
float profA(vec2 u){ return lin(textureLod(uProf,u,0.).r); }
`;

// ---------- roche ----------
const solide = (naitre, brut) => naitre + /* glsl */`
in vec4 aP; in vec4 aN; uniform mat4 viewMatrix, projectionMatrix; out vec3 vP; out vec3 vN; out float vAO; out float vBrut;
void main(){ vec3 p=aP.xyz*9.; vN=aN.xyz; vAO=aP.w; ${brut} vP=naitre(p); gl_Position=projectionMatrix*viewMatrix*vec4(vP,1.); }`;
export const palaisV = solide(PIECE, 'vBrut=aW.w>0.?1.+fract(dot(aC.xyz,vec3(.37,.73,.59)))*3.:0.;');
export const rocheV = solide(TERRE, 'float k=leve(p); vBrut=1.-k; vN=mix(vec3(0.,sign(p.y),0.),vN,k);');
const BOIS = /* glsl */`in vec4 aC; out float vCoupe;\n`, FRONT = 'vCoupe=distance(p,aC.xyz)-(uNe-aC.w)*3.6;';
export const boisV = solide(NAIT + BOIS + 'vec3 naitre(vec3 p){ return p; }\n', 'vBrut=0.; ' + FRONT);
export const rocheF = COMMUN + /* glsl */`
in vec3 vP; in vec3 vN; in float vAO; in float vBrut; out vec4 sortie;
float relief(vec3 p){ p.y*=1.5; return texture(uB3,p*.11).r*.55+texture(uB3,p*.31).g*.26+texture(uB3,p*.93).r*.12+texture(uB3,p*2.7).g*.04; }
void main(){
  vec3 N=normalize(vN), V=normalize(uOeil-vP); float dist=length(uOeil-vP); vec3 p=vP;
  float e=.016+dist*.0009, h=relief(p); vec3 g=vec3(relief(p+vec3(e,0.,0.)),relief(p+vec3(0.,e,0.)),relief(p+vec3(0.,0.,e)))-h; g/=e;
  vec3 n=normalize(N-.25*(g-dot(g,N)*N));
  float sens=hautLocal(p), haut=n.y*sens, b=texture(uB3,p*.07).r, b2=texture(uB3,p*.23).g;
  float st=texture(uB3,vec3(.13,p.y*.085+.05*b,.37)).r, st2=texture(uB3,vec3(p.xz*.01,p.y*.42+.12*b2)).g;
  vec3 c=mix(vec3(.30,.275,.26),vec3(.60,.53,.45),smoothstep(.34,.66,st)); c=mix(c,vec3(.68,.64,.58),smoothstep(.52,.72,st2)*.55); c=mix(c,vec3(.40,.33,.28),smoothstep(.55,.75,b)*.5);
  c*=.24+.98*h; c*=mix(.42,1.,smoothstep(.25,.85,vAO));
  float eau=0.; float rug=.75;
  float mousse=smoothstep(.30,.66,haut+(b2-.5)*1.1+(b-.5)*.7)+.5*smoothstep(.50,.68,b2)*smoothstep(-.25,.35,haut)+eau*.45*smoothstep(.42,.6,b2)*smoothstep(-.4,.3,haut);
  mousse=clamp(mousse,0.,1.); vec3 cm=mix(vec3(.045,.105,.018),vec3(.19,.27,.045),smoothstep(.3,.7,texture(uB3,p*.6).r+.35*(b-.5)));
  float lac=smoothstep(4.66,4.58,abs(p.y))*step(3.2,abs(p.y))*step(max(abs(p.x),abs(p.z)),4.75)*step(.15,n.y*sign(p.y)+.35);
  float rive=smoothstep(4.95,4.68,abs(p.y))*step(3.2,abs(p.y))*step(max(abs(p.x),abs(p.z)),4.8);
  float bord=smoothstep(4.62,4.72,abs(p.y)+.06*(b2-.5)); mousse*=mix(1.,bord,step(.5,lac+rive));
  c=mix(c,cm,mousse); c=mix(c,vec3(.66,.60,.47)*(.75+.5*h),lac*.8*smoothstep(.2,.7,haut));
  c=mix(c,vec3(.72,.63,.50)*(.7+.6*h),smoothstep(.35,.85,vBrut)); lac*=1.-smoothstep(.1,.5,vBrut);
  float mouille=clamp(eau*(.75+.5*(b2-.3))+rive*.8,0.,1.)*(1.-lac); c*=mix(1.,.42,mouille); rug=mix(.8,.24,mouille);
  float so=ombre(p,N), nl=max(dot(n,uSoleil),0.)*so; vec3 S=uCSoleil;
  if(lac>.01){ vec2 q=p.xz*.55; float t=uTemps*.05; vec2 w=vec2(texture(uB2,q*.35+t).r,texture(uB2,q*.35-t*1.1+.4).g)*.35;
    float ca=1.-abs(texture(uB2,q*.42+w+t*.6).r*2.-1.), cb=1.-abs(texture(uB2,q*.57-w-t*.5).g*2.-1.); nl*=mix(1.,.45+3.4*pow(ca*cb,5.),lac); }
  float ao=vAO*vAO; vec3 am=ambiance(n)*ao;
  am+=vec3(.05,.24,.27)*(1.-smoothstep(4.6,5.8,abs(p.y)))*smoothstep(4.,4.7,abs(p.y))*max(0.,-dot(n,vec3(sign(p.x)*.5,0.,sign(p.z)*.5)))*1.2;
  vec3 col=c*(S*nl+am*.95);
  vec3 H=normalize(V+uSoleil); float a=rug*rug, d=max(dot(n,H),0.); d=d*d*(a*a-1.)+1.; float D=a*a/(PI*d*d); float F=.04+.96*pow(1.-max(dot(V,H),0.),5.);
  col+=S*nl*min(D*F*.25/max(.25,dot(n,V)),4.)*mix(.15,1.,mouille);
  col+=ambiance(reflect(-V,n))*mouille*(.05+.5*pow(1.-max(dot(n,V),0.),4.))*ao*.8;
  col+=cm*S*mousse*so*.10*pow(1.-max(dot(n,V),0.),2.);
  sortie=vec4(col,1.); }`;

// ---------- palais : pierre, tuiles, mosaïque, fenêtres, jardins, or ----------
export const palaisF = COMMUN + /* glsl */`
in vec3 vP; in vec3 vN; in float vAO; in float vBrut; out vec4 sortie; uniform sampler3D uRecoins;
float hh(vec2 p){ p=fract(p*vec2(.1031,.1030)); p+=dot(p,p.yx+33.33); return fract((p.x+p.y)*p.x); }
vec2 plein(vec3 p){ return texture(uRecoins,p/17.2+.5).rg; }
// appareil : x joint, y teinte du bloc, zw pente du bloc
vec4 blocs(vec2 q,vec2 t,float jo,float px){ q/=t; float l=floor(q.y); q.x+=.5*mod(l,2.)+.17*hh(vec2(l,3.)); vec2 c=vec2(floor(q.x),l), f=fract(q); vec2 d=min(f,1.-f)*t; float m=min(d.x,d.y);
  float j=1.-smoothstep(jo,jo+.008+px,m); vec2 bi=(step(.5,f)*2.-1.)*(1.-smoothstep(jo,jo+.02,d)); return vec4(j,hh(c+7.),bi); }
void main(){
  vec3 N=normalize(vN), V=normalize(uOeil-vP), p=vP; float dist=length(uOeil-p), px=dist*.0006; int m=int(vAO*8.+.5);
  vec3 W=abs(p.z)>abs(p.x)?vec3(0.,0.,sign(p.z)):vec3(sign(p.x),0.,0.); if(abs(p.y)>max(abs(p.x),abs(p.z))) W=vec3(0.,sign(p.y),0.);
  float h=dot(p,W)-4.5, sol=dot(N,W); vec3 A=abs(W.y)>.5?vec3(1,0,0):vec3(0,1,0), B=cross(W,A); vec2 q; vec3 tx,ty;
  if(abs(sol)>.6){ q=vec2(dot(p,A),dot(p,B)); tx=A; ty=B; } else { tx=normalize(cross(W,N)); vec3 lat=abs(dot(N,A))>abs(dot(N,B))?B:A; tx=lat; ty=W; q=vec2(dot(p,lat),h); }
  float b=texture(uB3,p*.09).r, b2=texture(uB3,p*.31).g, g=texture(uB3,p*1.3).r, g2=texture(uB3,p*3.7).g;
  vec2 oc=plein(p+N*.17); float o2=plein(p+N*.55).y; float ao=clamp(1.25-1.05*oc.x-.55*o2,.12,1.); ao*=mix(.75,1.,smoothstep(-.05,.35,h+.35*step(.6,sol))); if(vBrut>.5) ao=.85;
  vec3 n=N, c; float rug=.7, met=0., emi=0.;
  if(m==0){ bool dalle=sol>.6; vec4 k=dalle?blocs(q,vec2(.46,.46),.004,px):blocs(q,vec2(.36,.165),.003,px);
    c=mix(vec3(.60,.505,.385),vec3(.80,.725,.60),smoothstep(.3,.7,b)); c*=.86+.26*k.y; c=mix(c,c*vec3(1.04,.90,.78),step(.78,fract(k.y*7.3))*.6); c*=.80+.40*g; c*=mix(1.,.90+.2*g2,exp(-dist*.05));
    float vis=exp(-px*22.); c*=1.-.50*k.x*vis; n=normalize(N+(tx*k.z+ty*k.w)*.30*vis+(vec3(g,g2,b2)-.5)*.22);
    float bas=1.-smoothstep(.0,.9,h); float mo=smoothstep(.56,.74,b2*.7+b*.35+.22*(1.-ao)+.10*bas+.10*k.x-.02)*smoothstep(-.3,.5,sol+.25*bas); if(vBrut>.5) mo=0.; c=mix(c,mix(vec3(.085,.135,.028),vec3(.22,.27,.06),g),mo*.85);
    float cou=(1.-abs(sol))*smoothstep(.45,.75,texture(uB3,vec3(q.x*.55,h*.05,.3)).r)*.30; c*=1.-cou; }
  else if(m==1){ float rg=h/.075; float an=q.x/.09+.5*mod(floor(rg),2.); vec2 f=fract(vec2(an,rg)); float vis=exp(-px*26.); float ec=smoothstep(.0,.35,f.y)*.5+.5; c=mix(vec3(.015,.20,.235),vec3(.05,.42,.42),hh(floor(vec2(an,rg)))*.7+.3*b); c*=mix(.8,ec,vis); n=normalize(N+W*(f.y-.5)*.28*vis); rug=.26; }
  else if(m==2){ vec2 f=abs(fract(q/vec2(.09,.13))-.5); float barre=smoothstep(.40,.45,max(f.x,f.y)); c=vec3(.10,.06,.03); emi=(1.-barre)*(.75+.5*b2); rug=.3; }
  else if(m==3){ vec2 t=q/.058; vec2 f=abs(fract(t)-.5); float al=hh(floor(t)); c=mix(vec3(.24,.50,.47),vec3(.38,.60,.54),al); c=mix(c,vec3(.10,.36,.42),step(.86,al)); c*=.80+.4*b2; float vis=exp(-px*38.); c=mix(mix(c,vec3(.29,.52,.49),1.-vis),vec3(.42,.40,.34),smoothstep(.42,.48,max(f.x,f.y))*vis*.7); rug=.25; }
  else if(m==4){ c=mix(vec3(.05,.115,.018),vec3(.22,.31,.05),smoothstep(.3,.7,g*.6+b2*.4)); n=normalize(N+(vec3(g,g2,b2)-.5)*1.3); rug=.9; }
  else if(m==6){ c=vec3(.60,.55,.49)*(.86+.22*g)*mix(1.,.93+.14*g2,exp(-dist*.05)); c*=1.-.28*smoothstep(.55,.8,texture(uB3,vec3(p.xz*.9,p.y*.12)).r); n=normalize(N+(vec3(g,g2,b2)-.5)*.10); rug=.55; }   // marbre de la statue
  else { c=vec3(.95,.62,.20); met=1.; rug=.28; }
  float so=ombre(p,N), nl=max(dot(n,uSoleil),0.)*so; vec3 S=uCSoleil;
  if(m==3){ float t=uTemps*.06; vec2 w=vec2(texture(uB2,q*.35+t).r,texture(uB2,q*.35-t*1.1+.4).g)*.35; float ca=1.-abs(texture(uB2,q*.5+w+t*.6).r*2.-1.), cb=1.-abs(texture(uB2,q*.68-w-t*.5).g*2.-1.); nl*=.62+1.7*pow(ca*cb,5.); }
  vec3 am=ambiance(n)*ao+vec3(.40,.30,.19)*.55*(1.-ao)*ao*1.6;            // la pierre claire se renvoie sa lumière
  vec3 col=c*(1.-met)*(S*nl+am*1.02);
  vec3 H=normalize(V+uSoleil), F0=mix(vec3(.04),c,met); float a=rug*rug, d=max(dot(n,H),0.); d=d*d*(a*a-1.)+1.; vec3 F=F0+(1.-F0)*pow(1.-max(dot(V,H),0.),5.);
  col+=S*nl*min(a*a/(PI*d*d)*F*.25/max(.25,dot(n,V)),vec3(5.)); if(rug<.5) col+=ciel(reflect(-V,n))*(F0+(1.-F0)*pow(1.-max(dot(n,V),0.),5.))*ao*(met>.5?1.:.8);
  // lueur des fenêtres
  col+=emi*vec3(2.6,1.25,.38);
  sortie=vec4(col,1.); }`;
// ---------- la ville : des milliers de blocs, chacun avec sa face, son angle et sa matière ----------
const BLOC = /* glsl */`
in vec3 position; in vec3 aO, aS; in vec4 aF; in float aT, aD;   // aF : face + 4 x matière, angle, retrait du haut, teinte
void repere(float f,out vec3 U,out vec3 W){ if(f<.5){U=vec3(1,0,0);W=vec3(0,0,1);} else if(f<1.5){U=vec3(0,0,-1);W=vec3(1,0,0);} else if(f<2.5){U=vec3(-1,0,0);W=vec3(0,0,-1);} else {U=vec3(0,0,1);W=vec3(-1,0,0);} }
vec3 place(vec3 q,vec3 U,vec3 W){ float c=cos(aF.y),s=sin(aF.y); return U*(q.x*c-q.y*s)+vec3(0,1,0)*(q.x*s+q.y*c)+W*q.z; }
vec3 coin(out vec3 q){ vec2 d=max(aS.xy-aF.z*position.z,vec2(.001)); q=vec3(position.xy*mix(aS.xy,d,position.z),position.z*aS.z); return q; }
vec3 tombe(vec3 p,vec3 W){ float a=(uNe-aT)/.5; if(a<=0.) return aO; if(a>=1.) return p; float e=1.-a; e*=e*e; return aO+(p-aO)*mix(1.,.3,e)+W*1.3*e; }
`;
export const villeV = NAIT + BLOC + /* glsl */`
in vec3 aM; uniform mat4 viewMatrix, projectionMatrix; out vec3 vP, vN, vQ, vW; flat out vec4 vI; out vec2 vH;
void main(){ vec3 U,W,q; float m=floor(aF.x/4.), f=floor(aF.x-m*4.); repere(f,U,W); coin(q); vP=tombe(aO+place(q,U,W),W);
  vec3 n=aM; if(aF.z>0.&&n.z<.5) n=normalize(n*aS.z+vec3(0.,0.,min(aF.z,dot(abs(n.xy),aS.xy)))); vN=place(n,U,W); vW=W;
  vQ=aM.z>.5?vec3(q.xy,-1.):abs(aM.x)>.5?vec3(q.y,q.z,aS.y):vec3(q.x,q.z,aS.x); vI=vec4(m,aF.w,aM.x+aM.y*2.,aS.z); vH=vec2(aD+q.z,q.z); gl_Position=projectionMatrix*viewMatrix*vec4(vP,1.); }`;
export const villeO = NAIT + BLOC + /* glsl */`uniform mat4 uProjOmbre; void main(){ vec3 U,W,q; float m=floor(aF.x/4.); repere(floor(aF.x-m*4.),U,W); coin(q); gl_Position=uProjOmbre*vec4(tombe(aO+place(q,U,W),W),1.); }`;
export const villeF = COMMUN + /* glsl */`
in vec3 vP, vN, vQ, vW; flat in vec4 vI; in vec2 vH; out vec4 sortie; uniform sampler3D uRecoins;
float hh(vec2 p){ p=fract(p*vec2(.1031,.1030)); p+=dot(p,p.yx+33.33); return fract((p.x+p.y)*p.x); }
void main(){ vec3 N=normalize(vN), V=normalize(uOeil-vP), p=vP; float dist=length(uOeil-p), px=dist*.0006, te=vI.y; int m=int(vI.x+.5); bool dessus=vQ.z<0.;
  float b=texture(uB3,p*.31).g, g=texture(uB3,p*2.3).r, g2=texture(uB3,p*6.1).g; vec3 oq=p+N*.12; vec2 oc=texture(uRecoins,oq/17.2+.5).rg; float ao=clamp(1.22-.85*oc.x-.62*oc.y,.14,1.)*mix(.5,1.,smoothstep(-.02,.16,vH.x));
  vec3 clair=te<.34?vec3(.80,.66,.50):te<.62?vec3(.78,.57,.43):te<.84?vec3(.84,.75,.62):vec3(.66,.47,.37), c=clair*(.84+.22*g)*(.92+.16*b), n=N; float rug=.8, emi=0.;
  if(m==0&&!dessus){ float vis=exp(-px*34.);                       // façade : fenêtres enfoncées, étage par étage
    float nb=max(1.,floor(vQ.z*2./.062)), lx=vQ.z*2./nb; vec2 f=vec2((vQ.x+vQ.z)/lx,vQ.y/.1), k=floor(f), r=fract(f); float id=hh(k+floor(te*917.)+vI.z*13.);
    vec2 dm=vec2(.24,.30)*(te<.5?vec2(1.,1.):vec2(1.25,.92)); vec2 o=vec2(.5,.50); vec3 vx=normalize(cross(vW,N)); vec2 pa=vec2(dot(V,vx),dot(V,vW))/max(dot(V,N),.25)*.012/vec2(lx,.1);
    vec2 d=abs(r-o)-dm, e=max(fwidth(f),vec2(.002)); float baie=(1.-smoothstep(-e.x,e.x,d.x))*(1.-smoothstep(-e.y,e.y,d.y))*step(id,.90); vec2 di=abs(r-o+pa)-dm; float fond=(1.-smoothstep(-e.x,e.x,di.x))*(1.-smoothstep(-e.y,e.y,di.y));
    float cadre=(1.-smoothstep(.0,.05,max(d.x*lx/.1,d.y)))*(1.-baie); float moy=dm.x*dm.y*4.*.86; float bv=mix(moy,baie,vis);
    c*=1.+.16*cadre*vis; c*=1.-.16*smoothstep(.90,.97,r.y)*vis; float allume=step(.76,hh(k*1.7+te*311.)); vec3 trou=mix(clair*.42,vec3(.055,.045,.045),mix(.8,fond,vis)); c=mix(c,trou,bv*.93); emi=bv*mix(.24,allume*fond,vis)*.62; ao*=1.-.25*bv; rug=mix(.8,.35,baie*vis);
    c*=1.-.30*smoothstep(.5,.75,texture(uB3,vec3(vQ.x*1.1+te*7.,vH.x*.12,te)).r)*(1.-bv); }
  else if(m==0){ vec2 f=abs(fract(vQ.xy/.045)-.5); c=clair*.86*(.85+.3*g)*(1.-.22*smoothstep(.42,.48,max(f.x,f.y))*exp(-px*60.)); }
  else if(m==1) c=mix(clair,vec3(.86,.77,.64),.55)*(.82+.28*g);
  else if(m==2){ float rg=vQ.y/.017; vec2 f=vec2(vQ.x/.024+.5*mod(floor(rg),2.),rg); float vis=exp(-px*70.); c=mix(vec3(.30,.115,.062),vec3(.56,.25,.13),hh(floor(f)+te*50.)*.6*vis+.3*b+.2*te); if(te>.80) c=mix(vec3(.02,.20,.23),vec3(.05,.40,.40),hh(floor(f)))*1.; c*=mix(.86,.62+.5*fract(f.y),vis); n=normalize(N+vW*(fract(f.y)-.5)*.3*vis); rug=.5; }
  else if(m==3) c=vec3(.20,.105,.06)*(.7+.6*g);
  else { c=mix(vec3(.05,.115,.018),vec3(.22,.31,.05),smoothstep(.3,.7,g*.6+b*.4)); n=normalize(N+(vec3(g,g2,b)-.5)*1.3); rug=.9; }
  float so=ombre(p,N), nl=max(dot(n,uSoleil),0.)*so; vec3 am=ambiance(n)*ao+vec3(.46,.27,.15)*.6*(1.-ao)*ao*1.5; vec3 col=c*(uCSoleil*nl+am);
  vec3 H=normalize(V+uSoleil); float a=rug*rug, d=max(dot(n,H),0.); d=d*d*(a*a-1.)+1.; col+=uCSoleil*nl*min(a*a/(PI*d*d)*.04*.25/max(.25,dot(n,V)),4.);
  col+=emi*vec3(2.5,1.15,.32); sortie=vec4(col,1.); }`;
export const boisF = COMMUN + /* glsl */`
in vec3 vP; in vec3 vN; in float vAO; in float vCoupe; out vec4 sortie;
void main(){ if(vCoupe>0.) discard; vec3 N=normalize(vN); float b=texture(uB3,vP*vec3(1.4,.35,1.4)).r; vec3 c=mix(vec3(.10,.072,.052),vec3(.30,.235,.18),b*b*1.4);
  c=mix(c,vec3(.10,.15,.04),.6*smoothstep(.55,.7,texture(uB3,vP*.5).g));
  sortie=vec4(c*(uCSoleil*max(dot(N,uSoleil),0.)*ombre(vP,N)+ambiance(N)*.55),1.); }`;

// ---------- feuilles, fleurs et lierre ----------
const VENT = /* glsl */`
vec3 vent(vec3 p, float s){ float t=uTemps; float r=.6+.4*sin(t*.5+p.x*.45+p.z*.3); return s*r*vec3(sin(t*1.7+p.x*1.3+p.y*2.),.35*sin(t*2.3+p.z*2.1+p.x),cos(t*1.45+p.z*1.2+p.y*1.7)); }`;
export const feuilleV = '#define SOMMETS\n' + COMMUN + VENT + NAIT + /* glsl */`
in float aT; in vec3 position; in vec3 aO, aN; in vec4 aD; uniform mat4 viewMatrix, projectionMatrix; uniform mat4 uProjOmbre; uniform float uEnOmbre;
out vec3 vP, vN; out vec2 vU; flat out vec4 vD;
void main(){ float g=aD.y, r=aD.z; vec3 n=normalize(aN+vec3(0.,1e-4,0.));
  float a=r*61.7, b=r*173.3; vec3 k=g<1.5?normalize(n+1.1*vec3(sin(a*3.1),cos(a*5.3),sin(b*2.7))):normalize(n+.35*vec3(sin(a),cos(b),sin(b*1.7)));
  vec3 t=normalize(cross(k,vec3(.31,.12,.94))), u=cross(k,t); float ca=cos(a),sa=sin(a); vec2 q=mat2(ca,sa,-sa,ca)*position.xy;
  vec3 p=aO+(t*q.x+u*q.y+k*(dot(position.xy,position.xy)*-.35))*aD.x*pousse(aT,.45); p+=vent(aO,g<1.5?.028:.008);
  vP=p; vN=normalize(mix(k,n,.72)); vU=vec2((position.x+.5+min(g,3.))/4.,position.y+.5); vD=vec4(g,r,aD.w,0.);
  gl_Position=uEnOmbre>.5?uProjOmbre*vec4(p,1.):projectionMatrix*viewMatrix*vec4(p,1.); }`;
export const feuilleF = COMMUN + /* glsl */`
in vec3 vP, vN; in vec2 vU; flat in vec4 vD; out vec4 sortie; uniform sampler2D uFeuilles;
void main(){ vec4 t=texture(uFeuilles,vU); vec2 gx=dFdx(vU)*vec2(1024.,256.), gy=dFdy(vU)*vec2(1024.,256.); float lod=max(0.,.5*log2(max(dot(gx,gx),dot(gy,gy)))); t.a*=1.+lod*.30;   // de loin, le motif se dilue : garder la même masse de feuilles

  float a=clamp((t.a-.42)/max(fwidth(t.a),1e-3)+.5,0.,1.); if(a<.02) discard;
  float g=vD.x, r=fract(vD.y*7.31); vec3 c;
  if(g<.5) c=mix(vec3(.075,.17,.028),vec3(.235,.33,.055),r); else if(g<1.5) c=mix(vec3(.80,.40,.50),vec3(.96,.80,.82),r); else if(g<2.5) c=mix(vec3(.05,.12,.025),vec3(.15,.25,.05),r); else c=r<.6?vec3(.92,.90,.86):r<.85?vec3(.95,.62,.70):vec3(.96,.78,.30);
  c*=t.rgb*1.15; vec3 N=normalize(vN), V=normalize(uOeil-vP); float so=ombre(vP,N), nl=dot(N,uSoleil);
  float dif=max(nl*.8+.2,0.), tr=pow(max(dot(-V,uSoleil),0.),3.)*.9+max(-nl,0.)*.45; vec3 ct=g<.5||g>1.5&&g<2.5?c*vec3(1.35,1.35,.5):c*vec3(1.1,.85,.85);
  vec3 col=c*uCSoleil*dif*so*mix(.55,1.,vD.z)+ct*uCSoleil*tr*so*.55+c*ambiance(N)*vD.z*.85; sortie=vec4(col,a); }`;

export const feuilleOmbreF = /* glsl */`precision highp float; in vec2 vU; uniform sampler2D uFeuilles; out vec4 sortie; void main(){ if(texture(uFeuilles,vU).a<.45) discard; sortie=vec4(1.); }`;

// ---------- herbe ----------
export const herbeV = '#define SOMMETS\n' + COMMUN + VENT + NAIT + /* glsl */`
in vec3 position; in vec4 aO; in float aS; uniform mat4 viewMatrix, projectionMatrix; out vec3 vP; out vec3 vC;
void main(){ float r=aO.w, h=position.y, a=r*91.+position.z*2.1; vec2 d=vec2(cos(a),sin(a)); float ht=(.075+.13*fract(r*17.3))*(.7+.5*fract(position.z*.37+r)); float ne=pousse(TC+.75+.13*length(aO.xz)+.4*r,.5); ht*=ne;
  vec3 p=aO.xyz; vec3 l=vec3(d.x,0.,d.y); p+=l*(.025*fract(position.z*.71+r*3.)); p+=vec3(-d.y,0.,d.x)*position.x*.011*ne; p.y+=aS*(h*ht-.01); p+=l*h*h*ht*.55; p+=vent(aO.xyz,.03)*h*h;
  vP=p; vC=mix(vec3(.05,.115,.018),mix(vec3(.22,.34,.05),vec3(.42,.42,.12),fract(r*37.)*.6),h); gl_Position=projectionMatrix*viewMatrix*vec4(p,1.); }`;
export const herbeF = COMMUN + /* glsl */`
in vec3 vP; in vec3 vC; out vec4 sortie; void main(){ vec3 V=normalize(uOeil-vP), U=vec3(0.,hautLocal(vP),0.); float so=ombre(vP,U);
  sortie=vec4(vC*(uCSoleil*so*(.62*max(dot(U,uSoleil),.12)+.5*pow(max(dot(-V,uSoleil),0.),3.))+ambiance(U)*.7),1.); }`;

// ---------- lacs ----------
export const lacV = NAIT + /* glsl */`in vec3 position; uniform mat4 viewMatrix, projectionMatrix; out vec3 vP; void main(){ vP=uNe<TC+.9?vec3(0.):vec3(position.x,sign(position.y)*mix(3.45,abs(position.y),smoothstep(TC+.9,TC+2.1,uNe)),position.z); gl_Position=projectionMatrix*viewMatrix*vec4(vP,1.); }`;
export const lacF = COMMUN + SCENE + /* glsl */`
in vec3 vP; out vec4 sortie;
void main(){ vec2 e=gl_FragCoord.xy/uTaille; float zi=dot(vP-uOeil,uAvant), zf=profA(e); if(zf<zi) discard;
  float bordC=max(abs(vP.x),abs(vP.z)); if(bordC>5.04) discard;
  float s=sign(vP.y), t=uTemps; vec3 V=normalize(uOeil-vP);
  vec2 q=vP.xz; if(s<0.) q=q.yx;               // q.y : vers la sortie, q.x : vers l'arrivée
  vec2 f=vec2(-sign(q.x)*.10,sign(q.y)*(.12+.5*smoothstep(3.2,5.,abs(q.y))));
  vec2 n=vec2(0.); float ph=fract(t*.35), ph2=fract(t*.35+.5);
  for(int i=0;i<2;i++){ float a=i==0?ph:ph2, w=1.-abs(2.*a-1.); vec2 u=q-f*(a-.5)*2.8+float(i)*3.7;
    n+=w*((texture(uB2,u*.21+t*.011).ba-.5)*.9+(texture(uB2,u*.67-t*.017).ba-.5)*.55+(texture(uB2,u*1.9+t*.03).ba-.5)*.25); }
  vec2 ar=vec2(abs(q.x)-3.45,q.y-(q.x>0.?-2.4:2.4)); float dc=length(ar); float agit=exp(-max(0.,dc-.45)*1.35);
  float dd=dc+(texture(uB2,q*.16).r-.5)*1.1; n+=vec2(sign(q.x),1.)*ar/max(dc,.1)*cos(dd*9.-t*5.5)*agit*.33; n+=(texture(uB2,q*.9+t*vec2(.21,.13)).ba-.5)*agit*1.5;
  float dep=max(0.,zf-zi); float dv=dep*max(abs(dot(V,vec3(0,1,0))),.12);
  vec3 N=normalize(vec3(n.x*.30,1.,n.y*.30)); if(s<0.) N=normalize(vec3(n.y*.30,-1.,n.x*.30)); bool dessous=dot(V,vec3(0.,s,0.))<0.; if(dessous) N=-N;
  vec2 ec=(uVP*vec4(N.x,0.,N.z,0.)).xy; vec2 er=e+ec*.55*min(dv,1.)/max(zi,1.)*1.2; float zr=profA(er); if(zr<zi){ er=e; zr=zf; }
  float dr=max(0.,zr-zi); vec3 fond=textureLod(uOpaque,er,0.).rgb; float so=ombre(vP,vec3(0.,s,0.));
  vec3 T=exp(-dr*vec3(.95,.17,.13)); vec3 diff=vec3(.012,.29,.36)*(uCSoleil*mix(.35,1.,so)*.26*max(s*uSoleil.y,.16)+ambiance(vec3(0.,s,0.))*.55);
  vec3 col=fond*T+diff*(1.-exp(-dr*.85));
  float F=.02+.98*pow(1.-max(dot(N,V),0.),5.); vec3 R=reflect(-V,N); if(R.y*s<0.) R.y=-R.y*.5; vec3 rc=ciel(R);
  float pas=.16, l=.12; for(int i=0;i<22;i++){ l+=pas; pas*=1.14; vec3 p=vP+R*l; vec4 c=uVP*vec4(p,1.); vec2 u=c.xy/c.w*.5+.5; if(any(lessThan(u,vec2(0.)))||any(greaterThan(u,vec2(1.)))) break;
    float zs=profA(u), zp=dot(p-uOeil,uAvant); if(zp>zs && zp-zs<pas*1.6){ float k=smoothstep(0.,.06,min(min(u.x,u.y),min(1.-u.x,1.-u.y))); rc=mix(rc,textureLod(uOpaque,u,0.).rgb,k); break; } }
  col=mix(col,min(rc,vec3(3.)),F*(dessous?.3:1.));
  vec3 H=normalize(V+uSoleil); col+=uCSoleil*so*pow(max(dot(N,H),0.),650.)*9.*step(0.,s);
  float m1=texture(uB2,(q-f*(ph-.5)*2.8)*.55+vec2(0.,t*.02)).r, m2=texture(uB2,(q-f*(ph2-.5)*2.8)*.55+.37).r; float mo=mix(m1,m2,abs(2.*ph-1.)); float fin=texture(uB2,q*1.7-f*t*.3).g;
  float ec1=smoothstep(.62,.95,agit*1.35+mo*.42+fin*.22-.06); float ec2=(1.-smoothstep(.0,.13,dv))*smoothstep(.45,.62,mo*.6+fin*.5);
  float sortieL=0.;
  float ecume=clamp(ec1+ec2*.55+sortieL,0.,1.); col=mix(col,vec3(.90,.95,.97)*(uCSoleil*so*max(uSoleil.y*s,.18)*.75+ambiance(vec3(0.,s,0.))*.75),ecume*.92);
  float lit=1.-smoothstep(.53,.57,abs(q.x+2.4*sign(q.y))); if(bordC>(abs(q.y)>abs(q.x)?mix(4.25,s>0.?4.3:4.62,step(.5,lit)):4.25)) discard; sortie=vec4(col,smoothstep(0.,.03,dv)); }`;

// ---------- bassins et canaux ----------
export const nappeV = NAIT + /* glsl */`in float aT; in vec3 aP, aN, aL; in vec4 aU; uniform mat4 viewMatrix, projectionMatrix; out vec3 vP; flat out vec3 vN, vL; out vec4 vU; void main(){ vP=uNe<aT?vec3(0.):aP-aN*.26*(1.-pousse(aT,.6)); vN=aN; vL=aL; vU=aU; gl_Position=projectionMatrix*viewMatrix*vec4(vP,1.); }`;
export const nappeF = COMMUN + SCENE + /* glsl */`
in vec3 vP; flat in vec3 vN, vL; in vec4 vU; out vec4 sortie;      // vU : latéral, sens du courant, vitesse
void main(){ vec2 e=gl_FragCoord.xy/uTaille; float zi=dot(vP-uOeil,uAvant), zf=profA(e); if(zf<zi) discard; vec3 V=normalize(uOeil-vP); if(dot(V,vN)<=0.) discard;
  vec3 G=cross(vN,vL); if(dot(G,G)<.5) G=vec3(1,0,0); vec3 A=abs(vN.y)>.5?vec3(1,0,0):vec3(0,1,0), B=cross(vN,A); vec2 q=vec2(dot(vP,A),dot(vP,B)); float t=uTemps, vi=vU.z; vec2 f=vec2(dot(G,A),dot(G,B))*vi; vec2 n=vec2(0.); float mo=0., ph=fract(t*.6), ph2=fract(t*.6+.5);
  for(int i=0;i<2;i++){ float a=i==0?ph:ph2, w=1.-abs(2.*a-1.); vec2 al=(q-f*(a-.5)*1.7+float(i)*3.7)*.75;
    n+=w*((texture(uB2,al*.42+t*.011).ba-.5)*.8+(texture(uB2,al*1.3-t*.017).ba-.5)*.55+(texture(uB2,al*3.1+t*.03).ba-.5)*.16); mo+=w*(texture(uB2,al*1.1).r*.6+texture(uB2,al*3.3).g*.4); }
  float agit=0.; for(int i=0;i<8;i++){ vec3 d=vP-uImp[i].xyz; if(dot(vN,uImpN[i])<.9||abs(dot(d,vN))>.3) continue; float l=length(d), a=exp(-max(0.,l-uImp[i].w*.38)*1.9); agit=max(agit,a); n+=vec2(dot(d,A),dot(d,B))/max(l,.1)*cos((l+(texture(uB2,q*.4).r-.5)*.4)*13.-t*7.)*a*.40; }
  n+=(texture(uB2,q*1.5+t*vec2(.21,.13)).ba-.5)*agit*1.6;
  vec3 N=normalize(vN+(A*n.x+B*n.y)*.27); vec2 er=e+(uVP*vec4(N-vN*dot(N,vN),0.)).xy*.16/max(zi,1.); float zr=profA(er); if(zr<zi){ er=e; zr=zf; }
  float dr=max(0.,zr-zi)*2.7; vec3 fond=textureLod(uOpaque,er,0.).rgb; float so=ombre(vP,vN), nl=max(dot(vN,uSoleil),0.);
  vec3 T=exp(-dr*vec3(1.1,.20,.14)); vec3 am=ambiance(vN); vec3 diff=vec3(.012,.30,.36)*(uCSoleil*mix(.3,1.,so)*.26*max(nl,.2)+am*.55); vec3 col=fond*T+diff*(1.-exp(-dr*.85));
  float F=.02+.98*pow(1.-max(dot(N,V),0.),5.); vec3 R=reflect(-V,N); float rn=dot(R,vN); if(rn<.02) R+=vN*(.04-rn); vec3 rc=ciel(R);
  float pas=.10, l=.06; for(int i=0;i<14;i++){ l+=pas; pas*=1.24; vec3 p=vP+R*l; vec4 c=uVP*vec4(p,1.); vec2 u=c.xy/c.w*.5+.5; if(any(lessThan(u,vec2(0.)))||any(greaterThan(u,vec2(1.)))) break;
    float zs=profA(u), zp=dot(p-uOeil,uAvant); if(zp>zs && zp-zs<pas*1.7){ rc=textureLod(uOpaque,u,0.).rgb; break; } }
  col=mix(col,min(rc,vec3(3.)),F); vec3 H=normalize(V+uSoleil); col+=uCSoleil*so*pow(max(dot(N,H),0.),420.)*7.;
  float fin=texture(uB2,q*2.6+t*vec2(.07,-.05)).g, dent=1.-abs(texture(uB2,q*1.7+vec2(fin*.12,t*.05)).r*2.-1.), riv=1.-smoothstep(0.,.10,max(0.,zf-zi));
  float ec=smoothstep(.70,1.25,agit*.95+mo*.38+fin*.22+(dent-.6)*.55*(1.-agit*.6)-.05)+.10*smoothstep(.64,.78,mo)*smoothstep(.5,1.1,vi)+riv*smoothstep(.45,.62,mo)*.4;
  col=mix(col,vec3(.90,.95,.97)*(uCSoleil*so*max(nl,.2)*.75+am*.78),clamp(ec,0.,1.)*(.62+.36*fin)); sortie=vec4(col,1.); }`;

// ---------- chutes ----------
export const chuteV = '#define SOMMETS\n' + COMMUN + NAIT + /* glsl */`
in vec2 aT; out float vCoupe; in vec3 aP, aN, aL; in vec4 aU; in vec2 aG; uniform mat4 viewMatrix, projectionMatrix; out vec3 vP, vN, vL; out vec4 vU; out vec2 vG;
void main(){ vCoupe=aU.y-(uNe-aT.x)/aT.y; float q=uTemps-aU.z, k=aG.y; float w=smoothstep(.10,.75,k)*smoothstep(0.,.10,aU.y)*.8;
  float d=(textureLod(uB2,vec2(aU.x*.11+aG.x,q*.16),0.).r-.5)*.62+(textureLod(uB2,vec2(aU.x*.31+aG.x,q*.42),0.).g-.5)*.26;
  vec3 p=aP+aN*d*w*mix(.45,1.,k); p+=aL*(textureLod(uB2,vec2(aG.x*3.+.2,q*.2),0.).r-.5)*.16*w;
  vP=p; vN=aN; vL=aL; vU=aU; vG=aG; gl_Position=projectionMatrix*viewMatrix*vec4(p,1.); }`;
export const chuteF = COMMUN + SCENE + /* glsl */`
in float vCoupe; in vec3 vP, vN, vL; in vec4 vU; in vec2 vG; out vec4 sortie;   // aU : latéral en mètres, avancée 0..1, instant du trajet, demi-largeur
float filets(float u,float q,float s){ u+=(texture(uB2,vec2(u*.13+s,q*.30)).r-.5)*.24;
  return texture(uB2,vec2(u*.42+s,q*.46)).r*.30+texture(uB2,vec2(u*1.7+s*2.,q*.62)).g*.27+texture(uB2,vec2(u*4.9+s*3.,q*1.05)).r*.25+texture(uB2,vec2(u*12.7+s,q*1.9)).g*.18; }
void main(){ vec2 e=gl_FragCoord.xy/uTaille; float zi=dot(vP-uOeil,uAvant), zf=profA(e); if(vCoupe+.12*texture(uB2,vec2(vU.x*.9,vG.x)).r>.06) discard; if(zf<zi) discard;
  float u=vU.x, k=vG.y, av=vU.y, q=uTemps-vU.z, s=vG.x, dl=vU.w; float d=filets(u,q,s);
  float eps=.02, dx=(filets(u+eps,q,s)-d)/eps, dq=(filets(u,q+.03,s)-d)/.03;
  vec3 N=normalize(vN), V=normalize(uOeil-vP); if(dot(N,V)<0.) N=-N; vec3 n=normalize(N-vL*clamp(dx,-3.,3.)*.13+cross(vL,N)*dq*.07);
  float b=dl-abs(u)+(texture(uB2,vec2(sign(u)*.3+s,q*.33)).r-.5)*.9*k*k*min(1.,dl); float bord=smoothstep(0.,.30*k*min(1.,dl)+.015,b);
  float seuil=mix(-.10,.45,smoothstep(.0,.75,k))+(1.-bord)*.18; float corps=smoothstep(seuil-.17,seuil+.10,d);
  float a=corps*smoothstep(0.,.03,b)*smoothstep(0.,.035,av)*(1.-smoothstep(.97,1.,av)*.6);
  if(a<.01) discard;
  float so=ombre(vP,vec3(0.)); vec2 er=e+(uVP*vec4(n-N,0.)).xy/max(zi,1.)*.55; if(profA(er)<zi) er=e; vec3 fond=textureLod(uOpaque,er,0.).rgb;
  vec3 verre=fond*vec3(.42,.80,.84)+vec3(.010,.20,.235)*(uCSoleil*so*.20+.42);
  float F=.03+.97*pow(1.-max(dot(n,V),0.),5.); verre=mix(verre,ciel(reflect(-V,n)),F*.75);
  float blanc=smoothstep(seuil-.01,seuil+.36,d+.07*smoothstep(.1,.7,k)); blanc*=smoothstep(.02,.5,k); blanc=max(blanc,.55*smoothstep(.62,.78,d)*(1.-k));
  float dif=.30+.55*max(dot(n,uSoleil),0.), tr=.35*pow(max(dot(-V,uSoleil),0.),2.)+.22*max(dot(-n,uSoleil),0.);
  vec3 ec=mix(vec3(.50,.86,.92),vec3(.90,.97,.99),smoothstep(.45,.95,blanc))*(uCSoleil*so*(dif+tr)*(.62+.75*(d-.3))+mix(vec3(.50,.72,.92),vec3(.80,.84,.90),.5-.5*n.y)*(.52+.7*(d-.25)));
  vec3 col=mix(verre,ec,clamp(blanc,0.,1.)); vec3 H=normalize(V+uSoleil); col+=uCSoleil*so*pow(max(dot(n,H),0.),90.)*1.1*(1.-.6*blanc);
  sortie=vec4(col,a*mix(.80,.97,blanc)); }`;

// ---------- gouttes ----------
export const goutteV = '#define SOMMETS\n' + COMMUN + SCENE + NAIT + /* glsl */`
uniform vec2 uRubT[16]; uniform float uImpT[8]; in vec2 position; in vec4 aA; in vec4 aB; in vec2 aC; uniform sampler2D uTrajet; uniform mat4 viewMatrix, projectionMatrix; out vec2 vU; out float vA; out vec3 vP; out float vZ;
vec4 tr(int l,float k){ float x=clamp(k,0.,1.)*255.; int i=int(x); return mix(texelFetch(uTrajet,ivec2(i,l),0),texelFetch(uTrajet,ivec2(min(i+1,255),l),0),fract(x)); }
vec3 lieu(float t,out float op){ int i=int(aA.x); if(aA.z<.5){ float k=t/aA.w; vec4 p=tr(i*3,k); float e=p.w; op=step(uRubT[i].x+k*uRubT[i].y,uNe)*smoothstep(.0,.08,k)*(1.-smoothstep(.95,1.,k))*smoothstep(.12,.5,e);
    return p.xyz+tr(i*3+2,k).xyz*((aB.x-.5)*aC.x*(1.04+.25*e*aB.z)+sin(t*3.+aB.w*40.)*.03)+tr(i*3+1,k).xyz*(aB.y*aB.y*.42-.10)*e; }
  vec4 c=uImp[i]; vec3 n=uImpN[i], a=normalize(cross(n,vec3(.37,.61,.70))), b=cross(n,a); float w=aB.x*6.283, v=.9+2.0*aB.z*aB.z, h=.05+v*t-2.1*t*t; vec2 d=vec2(cos(w),sin(w))*(sqrt(aB.y)*c.w*.75+(.15+.75*aB.w)*t); op=h<0.||uNe<uImpT[i]?0.:1.; return c.xyz+a*d.x+b*d.y+n*h; }
void main(){ float t=fract(uTemps/aA.w+aA.y)*aA.w; float op,o2; vec3 p=lieu(t,op), p2=lieu(min(t+.022,aA.w),o2); vec3 v=p2-p; vec3 V=normalize(uOeil-p); float L=length(v); vec3 a=L>1e-4?v/L:vec3(0,1,0); vec3 cote=normalize(cross(a,V));
  float r=(.004+.010*pow(fract(aB.x*13.7+aB.w*5.1),3.)); float z=dot(p-uOeil,uAvant); float mini=z*.00052; float cr=min(1.,r/mini); r=max(r,mini);
  p+=cote*position.x*r+a*position.y*(r+min(L*.55,.12)); vU=position; vA=op*cr*cr*.9; vP=p; vZ=z; gl_Position=projectionMatrix*viewMatrix*vec4(p,1.); }`;
export const goutteF = COMMUN + SCENE + /* glsl */`
in vec2 vU; in float vA; in vec3 vP; in float vZ; out vec4 sortie;
void main(){ float r=dot(vU,vU); if(r>1.||vA<.01||profA(gl_FragCoord.xy/uTaille)<vZ) discard; vec3 V=normalize(uOeil-vP); float so=ombre(vP,vec3(0.));
  sortie=vec4(vec3(.88,.96,1.)*(uCSoleil*so*(.55+1.6*pow(max(dot(-V,uSoleil),0.),6.))+vec3(.42,.56,.72)*.8),vA*(1.-r)*1.2); }`;

// ---------- brume en volume, avec son arc-en-ciel ----------
export const pleinV = /* glsl */`in vec3 position; out vec2 vU; void main(){ vU=position.xy*.5+.5; gl_Position=vec4(position.xy,0.,1.); }`;
export const brumeF = COMMUN + SCENE + /* glsl */`
in vec2 vU; out vec4 sortie; uniform mat4 uInv;
float dens(vec3 p){ float g=0.; for(int i=0;i<8;i++){ vec3 d=p-uImp[i].xyz; float h=dot(d,uImpN[i]), r=uImp[i].w; if(h<-.4||h>2.4) continue; vec3 l=d-uImpN[i]*h; g+=2.4*exp(-dot(l,l)/(r*r*1.15*(1.+h*.9)))*exp(-max(h,0.)*1.9)*smoothstep(-.3,.05,h); }
  if(g<.015) return 0.; vec3 w=uTemps*vec3(.02,.035,.012); float n=texture(uB3,p*.13-w).r*.6+texture(uB3,p*.36-w*2.).g*.4; return max(0.,g*(.2+1.9*smoothstep(.36,.66,n))-.05*(1.-n)); }
void main(){ vec4 c=uInv*vec4(vU*2.-1.,1.,1.); vec3 rd=normalize(c.xyz/c.w-uOeil); float zmax=profA(vU)/max(dot(rd,uAvant),.1);
  vec3 B=vec3(8.4,7.4,8.4), a=(-B-uOeil)/rd, b=(B-uOeil)/rd, mi=min(a,b), ma=max(a,b); float t0=max(max(mi.x,mi.y),max(mi.z,0.)), t1=min(min(ma.x,ma.y),min(ma.z,zmax));
  vec3 L=vec3(0.); float T=1.; if(t1>t0){ const int NB=30; float pas=(t1-t0)/float(NB); float j=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    float mu=dot(rd,uSoleil), hg=.75+.9*pow(max(mu,0.),5.); float ang=degrees(acos(clamp(-mu,-1.,1.)));
    vec3 arc=exp(-pow((vec3(ang)-vec3(42.6,41.2,39.9))/vec3(.85,.75,.80),vec3(2.)))+.22*exp(-pow((vec3(ang)-vec3(50.6,52.2,53.8))/1.1,vec3(2.)));
    for(int i=0;i<NB;i++){ vec3 p=uOeil+rd*(t0+(float(i)+j)*pas); float d=dens(p); if(d<.004) continue; float k=1.-exp(-d*pas*.55);
      vec4 q=uMatOmbre*vec4(p,1.); float so=texture(uOmbre,vec3(q.xy*.5+.5,q.z*.5+.498));
      vec3 l=uCSoleil*so*(hg*.40+arc*.85)+mix(vec3(.62,.66,.74),vec3(.46,.60,.84),p.y*.05+.5)*.72; L+=T*k*l; T*=1.-k; if(T<.02) break; } }
  sortie=vec4(L,T); }`;

// ---------- fin d'image ----------
export const cielV = /* glsl */`in vec3 position; uniform mat4 uInv; uniform vec3 uOeil; out vec3 vD; void main(){ vec4 c=uInv*vec4(position.xy,1.,1.); vD=c.xyz/c.w-uOeil; gl_Position=vec4(position.xy,1.,1.); }`;
export const cielF = COMMUN + /* glsl */`in vec3 vD; out vec4 sortie; void main(){ sortie=vec4(min(ciel(normalize(vD)),vec3(6.)),1.); }`;
export const copieF = /* glsl */`precision highp float; uniform sampler2D uImage; in vec2 vU; out vec4 sortie; void main(){ sortie=vec4(textureLod(uImage,vU,0.).rgb,1.); }`;
export const melangeF = /* glsl */`precision highp float; uniform sampler2D uImage,uBrume; uniform vec2 uPas; in vec2 vU; out vec4 sortie;
void main(){ vec4 b=vec4(0.); for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++) b+=texture(uBrume,vU+vec2(i,j)*uPas); b/=9.; sortie=vec4(textureLod(uImage,vU,0.).rgb*b.a+b.rgb,1.); }`;
export const reduireF = /* glsl */`precision highp float; uniform sampler2D uImage; uniform vec2 uPas; uniform float uSeuil; in vec2 vU; out vec4 sortie;
void main(){ vec3 c=vec3(0.); for(int i=-1;i<=1;i+=2) for(int j=-1;j<=1;j+=2) c+=min(texture(uImage,vU+vec2(i,j)*uPas).rgb,vec3(12.)); c*=.25; float l=max(c.r,max(c.g,c.b)); c*=max(l-uSeuil,0.)/max(l,1e-3); sortie=vec4(c,1.); }`;
export const agrandirF = /* glsl */`precision highp float; uniform sampler2D uImage,uFin2; uniform vec2 uPas; in vec2 vU; out vec4 sortie;
void main(){ vec3 c=vec3(0.); for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++) c+=texture(uImage,vU+vec2(i,j)*uPas).rgb*float((2-abs(i))*(2-abs(j))); sortie=vec4(c/16.+textureLod(uFin2,vU,0.).rgb,1.); }`;
export const finalF = /* glsl */`precision highp float; uniform sampler2D uImage,uHalo; uniform float uExpo,uVoile; in vec2 vU; out vec4 sortie;
vec3 ton(vec3 c){ const mat3 A=mat3(.59719,.07600,.02840,.35458,.90834,.13383,.04823,.01566,.83777), B=mat3(1.60475,-.10208,-.00327,-.53108,1.10813,-.07276,-.07367,-.00605,1.07602);
  c=A*c; c=(c*(c+.0245786)-.000090537)/(c*(.983729*c+.4329510)+.238081); return clamp(B*c,0.,1.); }
void main(){ vec3 c=textureLod(uImage,vU,0.).rgb+textureLod(uHalo,vU,0.).rgb*.085; c=ton(c*uExpo); c=mix(vec3(dot(c,vec3(.25,.65,.10))),c,1.10); c=mix(c*12.92,1.055*pow(max(c,vec3(0.)),vec3(1./2.4))-.055,step(.0031308,c));
  c+=(fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5)/255.; sortie=vec4(mix(vec3(.93,.95,.97),c,uVoile),1.); }`;
const portee = (naitre, plus = '') => naitre + /* glsl */`in vec4 aP; uniform mat4 uProjOmbre; void main(){ vec3 p=aP.xyz*9.; ${plus} gl_Position=uProjOmbre*vec4(naitre(p),1.); }`;
export const palaisO = portee(PIECE), rocheO = portee(TERRE), boisO = portee(NAIT + BOIS + 'vec3 naitre(vec3 p){ return p; }\n', FRONT);
export const ombreF = /* glsl */`precision highp float; out vec4 sortie; void main(){ sortie=vec4(1.); }`;
export const boisOF = /* glsl */`precision highp float; in float vCoupe; out vec4 sortie; void main(){ if(vCoupe>0.) discard; sortie=vec4(1.); }`;
