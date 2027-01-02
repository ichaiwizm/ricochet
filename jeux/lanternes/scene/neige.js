// La neige : le terrain, la trace des skis et ce qui s'envole.
import * as T from "./vendor/three.module.js";
import {hauteur, normale, centre, demiLargeur, poudre, DEBUT, FIN} from "./piste.js";
import {matiere, LUMIERE, commun} from "./lumiere.js";

const GRAIN=/* glsl */`
vec3 relief(vec3 N, vec3 W, vec2 u, float l, out float damee){
  damee=1.-smoothstep(-.6,1.6,u.y); float pres=exp(-l*.035), loin=exp(-l*.008);
  vec2 p=W.xz, e=vec2(.07,0.); vec2 g=vec2(0.);
  #define H(q) (vn((q)*1.3)*.5+vn((q)*3.7+9.)*.22)
  g+=vec2(H(p+e.xy)-H(p-e.xy),H(p+e.yx)-H(p-e.yx))/.14*mix(.15,.05,damee)*loin;
  #define F(q) vn((q)*19.)
  vec2 f=vec2(.02,0.); g+=vec2(F(p+f.xy)-F(p-f.xy),F(p+f.yx)-F(p-f.yx))/.04*.007*pres*(1.-.5*damee);
  g.x+=cos(u.x*6.2832/.24)*.12*damee*exp(-l*.055);                       // les stries de la dameuse
  g.y+=(vn(vec2(p.x*.5,p.y*3.))-.5)*.10*damee*loin;
  return normalize(N-vec3(g.x,0.,g.y));
}
vec3 neiger(vec3 N, vec3 W, vec3 V, float ombre, float creux){
  float n=dot(N,soleil), f=pow(max(dot(-V,soleil),0.),3.);
  vec3 a=vec3(.90,.93,.99);
  vec3 c=a*(OR*.52*pow(smoothstep(-.12,.95,n),1.5)*1.12*ombre*1.15+mix(BAS,HAUT,.5+.5*N.y)*mix(1.,.72,creux)+feux(W,N)*vec3(.50,.42,.36));
  c+=vec3(.95,.38,.15)*(.05+.42*f)*smoothstep(-.25,.2,n)*mix(.12,1.,ombre)*.55;      // la lumière qui traverse
  vec3 R=reflect(-V,N); c+=OR*.16*pow(max(dot(R,soleil),0.),14.)*ombre;
  float l=length(cameraPosition-W);
  for(int k=0;k<2;k++){ float t=k==0?26.:9.; vec2 q=W.xz*t, i=floor(q); float r=h21(i+float(k)*17.); if(r>.965){ vec2 o=fract(q)-.5; vec3 m=normalize(vec3(h21(i+3.)-.5,.55,h21(i+7.)-.5)); float s=pow(max(dot(reflect(-V,m),soleil),0.),26.); c+=vec3(5.,3.6,2.4)*s*smoothstep(.34,.05,length(o))*ombre*exp(-l*(k==0?.10:.035)); } }
  return c;
}`;
export function terrain() {
  const g=new T.Group(), m=matiere("float dm; N=relief(N,W,vU,length(cameraPosition-W),dm); c=neiger(N,W,V,ombre,clamp(-vU.y*.0,0.,1.));", {tete:GRAIN});
  const U=[]; for(let u=-16.5;u<=16.5;u+=.75) U.push(u); let p=.9, u=16.5; while(u<150) { u+=p; p*=1.145; U.push(u); U.unshift(-u); }
  const n=U.length, r=[0,1,0], DZ=1;
  for(let d0=DEBUT;d0<FIN;d0+=52) {
    const k=Math.min(52, FIN-d0)/DZ+1, P=new Float32Array(n*k*3), Q=new Float32Array(n*k*3), X=new Float32Array(n*k*2), I=[];
    for(let j=0;j<k;j++) for(let i=0;i<n;i++) {
      const d=d0+j*DZ, w=demiLargeur(d), x=centre(d)+U[i], o=j*n+i;
      P[3*o]=x; P[3*o+1]=hauteur(x, -d); P[3*o+2]=-d; normale(x, -d, Math.abs(U[i])>30 ? 1.2 : .4, r); Q.set(r, 3*o); X[2*o]=U[i]; X[2*o+1]=Math.abs(U[i])-w;
      if(j && i) I.push(o-n-1, o-n, o-1, o-1, o-n, o);
    }
    const q=new T.BufferGeometry(); q.setAttribute("position", new T.BufferAttribute(P, 3)); q.setAttribute("normal", new T.BufferAttribute(Q, 3)); q.setAttribute("uv", new T.BufferAttribute(X, 2)); q.setIndex(I);
    const o=new T.Mesh(q, m); o.receiveShadow=true; g.add(o);
  }
  return g;
}

/// Deux rubans, un par ski : fins quand le ski coupe, larges quand il dérape.
export function traces(places=2600) {
  const m=matiere("float a=vU.x, b=abs(a); N=normalize(N-vT*(a*(1.-smoothstep(.75,1.,b))*1.15-smoothstep(.80,.95,b)*sign(a)*.6)*(1.-.65*vU.y)); N=normalize(N+vec3(vn(W.xz*16.)-.5,0.,vn(W.zx*16.)-.5)*.35*vU.y); c=neiger(N,W,V,ombre,1.-b*.7)*mix(.70+.24*vU.y,1.04,b*b); alpha=(1.-smoothstep(.86,1.,b))*vA;",
    {tete:GRAIN+"varying vec3 vT; varying float vA;", transparent:true, depthWrite:false, polygonOffset:true, polygonOffsetFactor:-2, polygonOffsetUnits:-4});
  m.vertexShader=m.vertexShader.replace("void main(){", "attribute vec4 cote; varying vec3 vT; varying float vA;\nvoid main(){ vT=cote.xyz; vA=cote.w;");
  const P=new Float32Array(places*12), Q=new Float32Array(places*12), X=new Float32Array(places*8), C=new Float32Array(places*16), I=new Uint32Array(places*12);
  const g=new T.BufferGeometry(), at=(n, a, k)=>{ const b=new T.BufferAttribute(a, k); b.setUsage(T.DynamicDrawUsage); g.setAttribute(n, b); return b; };
  const A=[at("position", P, 3), at("normal", Q, 3), at("uv", X, 2), at("cote", C, 4)]; g.setIndex(new T.BufferAttribute(I, 1));
  const o=new T.Mesh(g, m); o.frustumCulled=false; o.receiveShadow=true; o.renderOrder=1;
  let i=0, r=[0,1,0]; const avant=[null, null];
  o.userData={
    /// `ou` : le milieu du ski, `t` : la direction en travers de la marche, `large` : demi-largeur, `brasse` : neige remuée, `force` : 0 lève la trace.
    poser(ski, x, z, tx, tz, large, brasse, force) {
      const pre=avant[ski]; if(force<=0) { avant[ski]=null; return; }
      if(pre && Math.hypot(pre.x-x, pre.z-z)<.22) return;
      const b=(i%places)*4+ski*2*0, s=i%places; i++;
      for(let k=0;k<2;k++) { const c=k ? 1 : -1, px=x+tx*large*c, pz=z+tz*large*c, v=s*4+k; P[3*v]=px; P[3*v+1]=hauteur(px, pz)+.018; P[3*v+2]=pz; normale(px, pz, .3, r); Q.set(r, 3*v); X[2*v]=c; X[2*v+1]=brasse; C.set([tx, 0, tz, 0], 4*v); }
      for(let q=pre, k=1;q && k<5;q=q.pre, k++) { for(const v of [q.s*4, q.s*4+1]) C[4*v+3]=k/4; A[3].addUpdateRange(q.s*16, 8); if(k===4) q.pre=null; }
      I.fill(0, s*6, s*6+6);
      if(pre) { const a=pre.s*4, c=s*4; I.set([a, a+1, c, c, a+1, c+1], s*6); }
      avant[ski]={x, z, s, pre}; 
      for(const [q, k, n] of [[A[0],3,4],[A[1],3,4],[A[2],2,4],[A[3],4,4]]) { q.addUpdateRange(s*n*k, n*k); q.needsUpdate=true; }
      g.index.addUpdateRange(s*6, 6); g.index.needsUpdate=true;
      // La place la plus ancienne se libère juste devant.
      const w=((s+1)%places); I.fill(0, w*6, w*6+6); g.index.addUpdateRange(w*6, 6);
    },
    vider() { I.fill(0); g.index.needsUpdate=true; avant[0]=avant[1]=null; }
  };
  return o;
}

/// La neige soulevée. Chaque flocon naît avec sa vitesse, la carte graphique fait le reste.
export function gerbes(places=5200) {
  const g=new T.InstancedBufferGeometry(); g.setAttribute("position", new T.BufferAttribute(new Float32Array([-1,-1,0,1,-1,0,1,1,0,-1,1,0]), 3)); g.setIndex([0,1,2,0,2,3]); g.instanceCount=places;
  const N=new Float32Array(places*4).fill(-99), M=new Float32Array(places*4), K=new Float32Array(places*4), A=[["naissance", N], ["elan", M], ["genre", K]].map(([n, a])=>{ const b=new T.InstancedBufferAttribute(a, 4); b.setUsage(T.DynamicDrawUsage); g.setAttribute(n, b); return b; });
  const m=new T.ShaderMaterial({
    transparent:true, depthWrite:false, uniforms:{...commun, pente:{value:new T.Vector3(0, 1, 0)}},
    vertexShader:/* glsl */`attribute vec4 naissance, elan, genre; uniform float temps; uniform vec3 pente; varying vec2 q; varying float vV, vG, vR, vH, vS; varying vec3 vW;
      void main(){ float t=temps-naissance.w, v=elan.w, a=t/v; q=position.xy; vV=a; vG=genre.y; vR=genre.z;
        if(t<0.||a>1.){ gl_Position=vec4(2.,2.,2.,1.); return; }
        float k=genre.w, f=(1.-exp(-k*t))/k; vec3 p=naissance.xyz+elan.xyz*f+vec3(0.,-9.8*mix(.5*t*t,(t-f)/k,clamp(k*.5,0.,1.)),0.);
        float s=genre.x*mix(1.+2.3*sqrt(a),1.,vG), c=cos(vR*6.3+t*2.*(vR-.5)), d=sin(vR*6.3+t*2.*(vR-.5));
        vec4 w=viewMatrix*vec4(p,1.); w.xy+=mat2(c,d,-d,c)*position.xy*s; vec3 e=(vec4(w.xyz-(viewMatrix*vec4(p,1.)).xyz,0.)*viewMatrix).xyz; vW=p+e; vS=dot(vW-naissance.xyz,pente)+.05; vH=smoothstep(-.05,.75,p.y-naissance.y+position.y*s*.6); gl_Position=projectionMatrix*w; }`,
    fragmentShader:/* glsl */`varying vec2 q; varying float vV, vG, vR, vH, vS; varying vec3 vW;
      ${LUMIERE}
      void main(){ float r=length(q); if(r>1.) discard; vec3 V=normalize(vW-cameraPosition); float f=max(dot(V,soleil),0.);
        float b=vn(q*2.1+vR*40.)*.6+vn(q*5.+vR*90.)*.4, doux=pow(1.-r,1.1)*smoothstep(.24+.34*vV,.56+.30*vV,b+.26*(1.-r)), a=mix(doux*.62,1.-smoothstep(.55,1.,r),vG);
        vec3 c=mix(vec3(.50,.47,.86),vec3(2.25,1.50,1.00),clamp(-.02+.85*vH+1.0*(b-.5)+.34*q.y+.5*vG,0.,1.25))+OR*(.50*pow(f,5.)+.18*f)*(.35+.65*vH);
        a*=mix(smoothstep(.0,.26,vS),smoothstep(0.,.02,vS),vG)*(1.-vV)*(1.-vV*.35)*smoothstep(0.,.04,vV+.02)*smoothstep(.5,2.2,length(vW-cameraPosition)); gl_FragColor=vec4(rendre(brume(c,vW)),a); }`
  });
  const o=new T.Mesh(g, m); o.frustumCulled=false; o.renderOrder=5; let i=0;
  /// `boule` : 0 pour un nuage, 1 pour une boulette nette. `air` : ce que l'air retient.
  o.userData.jeter=(x, y, z, vx, vy, vz, vie, taille, boule, air)=>{
    const k=i++%places; N.set([x, y, z, commun.temps.value], 4*k); M.set([vx, vy, vz, vie], 4*k); K.set([taille, boule, Math.random(), air], 4*k);
    for(const a of A) { a.addUpdateRange(4*k, 4); a.needsUpdate=true; }
  };
  return o;
}
/// Les cristaux qui flottent autour de la caméra.
export function cristaux(n=900) {
  const g=new T.BufferGeometry(), P=new Float32Array(n*3); for(let i=0;i<n*3;i++) P[i]=Math.random(); g.setAttribute("position", new T.BufferAttribute(P, 3));
  const m=new T.ShaderMaterial({transparent:true, depthWrite:false, blending:T.AdditiveBlending, uniforms:{...commun, pixels:{value:800}},
    vertexShader:`uniform float temps, pixels; varying float a; void main(){ vec3 L=vec3(26.,12.,26.), p=position*L+vec3(temps*.5,-temps*.45,temps*.25)+.25*sin(temps*.7+position.zxy*40.); p=mod(p-cameraPosition+L*.5,L)-L*.5; float l=length(p); vec4 w=viewMatrix*vec4(p+cameraPosition,1.); gl_Position=projectionMatrix*w; gl_PointSize=clamp(pixels*.013/max(l,.5),1.,7.); a=(1.-smoothstep(7.,13.,l))*smoothstep(.6,2.,l)*(.35+.65*pow(.5+.5*sin(temps*3.+position.x*90.),3.)); }`,
    fragmentShader:"varying float a; void main(){ float r=length(gl_PointCoord-.5)*2.; gl_FragColor=vec4(vec3(1.,.78,.55)*a*(1.-r*r)*.8,1.); if(r>1.) discard; }"});
  const o=new T.Points(g, m); o.frustumCulled=false; o.renderOrder=6; return o;
}
/// Les mêmes cristaux, étirés par la vitesse.
export function filets(n=420) {
  const g=new T.BufferGeometry(), P=new Float32Array(n*6), B=new Float32Array(n*2); for(let i=0;i<n;i++) { for(let k=0;k<3;k++) P[6*i+k]=P[6*i+3+k]=Math.random(); B[2*i+1]=1; } g.setAttribute("position", new T.BufferAttribute(P, 3)); g.setAttribute("bout", new T.BufferAttribute(B, 1));
  const m=new T.ShaderMaterial({transparent:true, depthWrite:false, blending:T.AdditiveBlending, uniforms:{...commun, allure:{value:new T.Vector3()}},
    vertexShader:`attribute float bout; uniform float temps; uniform vec3 allure; varying float a; void main(){ vec3 L=vec3(18.,5.,24.), p=position*L+vec3(temps*.6,-temps*.5,0.); p=mod(p-cameraPosition+L*.5,L)-L*.5; float v=length(allure), l=length(p); p+=allure*bout*.030; gl_Position=projectionMatrix*viewMatrix*vec4(p+cameraPosition,1.); a=smoothstep(9.,24.,v)*(1.-bout)*smoothstep(1.6,4.,l)*(1.-smoothstep(8.,12.,l))*(1.-smoothstep(-.5,.5,p.y))*.17; }`,
    fragmentShader:"varying float a; void main(){ gl_FragColor=vec4(vec3(1.,.86,.70)*a,1.); }"});
  const o=new T.LineSegments(g, m); o.frustumCulled=false; o.renderOrder=6; return o;
}
