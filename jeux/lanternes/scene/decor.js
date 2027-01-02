// Ce qui entoure la piste : le ciel, les montagnes, la vallée et son village, les sapins, les lanternes et l'arrivée.
import * as T from "./vendor/three.module.js";
import {TREMPLINS, hauteur, centre, demiLargeur, niveau, bruit, hasard, doux, portes, sapins, DEBUT, FIN, ARRIVEE} from "./piste.js";
import {matiere, unie, LUMIERE, commun, SOLEIL} from "./lumiere.js";

const teinte=x=>new T.Color(x);
/// Réunit des morceaux colorés en une seule forme.
export function reunir(morceaux) {
  const P=[], N=[], C=[], I=[]; let o=0;
  for(const [g, couleur, m] of morceaux) {
    const q=g.clone(); if(m) q.applyMatrix4(m); const p=q.attributes.position, n=q.attributes.normal, c=q.attributes.color, t=couleur!=null ? teinte(couleur) : null;
    for(let i=0;i<p.count;i++) { P.push(p.getX(i), p.getY(i), p.getZ(i)); N.push(n.getX(i), n.getY(i), n.getZ(i)); if(c) C.push(c.getX(i), c.getY(i), c.getZ(i)); else C.push(t.r, t.g, t.b); }
    if(q.index) for(let i=0;i<q.index.count;i++) I.push(o+q.index.getX(i)); else for(let i=0;i<p.count;i++) I.push(o+i);
    o+=p.count;
  }
  const g=new T.BufferGeometry(); g.setAttribute("position", new T.Float32BufferAttribute(P, 3)); g.setAttribute("normal", new T.Float32BufferAttribute(N, 3)); g.setAttribute("color", new T.Float32BufferAttribute(C, 3)); g.setIndex(I); return g;
}
export const place=(x=0, y=0, z=0, rx=0, ry=0, rz=0, sx=1, sy=sx, sz=sx)=>new T.Matrix4().compose(new T.Vector3(x, y, z), new T.Quaternion().setFromEuler(new T.Euler(rx, ry, rz, "YXZ")), new T.Vector3(sx, sy, sz));

export function ciel() {
  const m=new T.ShaderMaterial({side:T.BackSide, depthWrite:false, uniforms:{...commun},
    vertexShader:"varying vec3 d; void main(){ d=position; vec4 p=projectionMatrix*mat4(mat3(viewMatrix))*vec4(position,1.); gl_Position=p.xyww; }",
    fragmentShader:`varying vec3 d; ${LUMIERE}
    float nu(vec2 p){ return vn(p)*.5+vn(p*2.1+3.)*.27+vn(p*4.3+7.)*.15+vn(p*9.1)*.08; }
    void main(){ vec3 v=normalize(d); vec3 c=ciel(v); float s=dot(v,soleil);
      float y=max(v.y,.02); vec2 p=v.xz/(y+.16)*vec2(.55,1.5)+temps*.002; p=mat2(.82,-.57,.57,.82)*p;
      float n=smoothstep(.50,.82,nu(p*1.25)), b=smoothstep(.50,.90,nu(p*1.25+soleil.xz*.16));
      vec3 t=mix(vec3(1.25,.50,.34),vec3(.34,.28,.50),clamp(b*1.1,0.,1.))+vec3(1.4,.75,.35)*pow(max(s,0.),10.);
      c=mix(c,t,n*.72*smoothstep(.02,.14,v.y)*(1.-smoothstep(.45,.8,v.y)));
      c+=vec3(9.,5.2,2.1)*smoothstep(.9990,.9994,s);
      vec3 q=floor(v*190.); float e=h21(q.xy+q.z*7.1); c+=vec3(.9,.95,1.1)*step(.9975,e)*smoothstep(.34,.75,v.y)*.8*(1.-n);
      gl_FragColor=vec4(rendre(c),1.); }`});
  const o=new T.Mesh(new T.SphereGeometry(10, 48, 24), m); o.frustumCulled=false; o.renderOrder=-10; return o;
}

const FOND=niveau(FIN)-46;
function loin(x, z) {
  const d=-z, dd=Math.max(DEBUT, Math.min(FIN, d)), u=x-centre(dd), a=Math.abs(u), avant=Math.max(0, d-FIN), arriere=Math.max(0, DEBUT-d);
  let h=niveau(dd)-avant*.13+arriere*.34;
  if(a<150) h=hauteur(x, -dd)-avant*.13+arriere*.34-1.5-7*(1-doux(60, 140, a));
  else h=hauteur(centre(dd)+Math.sign(u)*150, -dd)-1.5-avant*.13+arriere*.34+(u>0 ? (a-150)*.62 : -(a-150)*.55);
  // Les chaînes : des crêtes qui se croisent, ouvertes du côté du soleil.
  const r=Math.hypot(x, z+600), t=Math.atan2(x, -(z+600)), es=Math.atan2(SOLEIL.x, -SOLEIL.z);
  let e=t-es; e=Math.abs(Math.atan2(Math.sin(e), Math.cos(e)));
  const crete=(k, g)=>1-Math.abs(bruit(x*k+g, z*k-g)), c=crete(.00052, 11)**2*.62+crete(.0013, 47)**2*.27*1+crete(.0034, 90)**2*.10+crete(.009, 5)*.035;
  const haut=(u>0 || d<0 ? 760 : 980)*(.16+.84*doux(.30, .95, e)), mur=doux(900, 2900, r)*(.55+.45*doux(2400, 5200, r));
  const montagne=FOND+haut*1.5*mur*(c-.12);
  if(u>0 && a>150) h=Math.min(h, 620+.0*a)+ (c-.5)*150*doux(150, 700, a);
  const bas=FOND+6*bruit(x*.004, z*.004)+2.5;
  return Math.max(h*(1-doux(900, 2100, r))+montagne*doux(900, 2100, r), bas-4, montagne*(a>150 || avant>0 || arriere>0 ? 1 : 0)+(a>150 || avant>0 || arriere>0 ? 0 : -9999));
}
export function montagnes() {
  const A=420, R=104, P=new Float32Array((A+1)*R*3), N=new Float32Array((A+1)*R*3), I=[];
  for(let j=0;j<R;j++) { const r=40*(7600/40)**(j/(R-1)); for(let i=0;i<=A;i++) {
    const t=i/A*Math.PI*2, x=Math.sin(t)*r, z=-600-Math.cos(t)*r, o=j*(A+1)+i, e=Math.max(6, r*.012), nx=loin(x-e, z)-loin(x+e, z), nz=loin(x, z-e)-loin(x, z+e), l=1/Math.hypot(nx, 2*e, nz);
    P.set([x, loin(x, z), z], 3*o); N.set([nx*l, 2*e*l, nz*l], 3*o);
    if(i && j) I.push(o-A-2, o-1, o-A-1, o-A-1, o-1, o);
  } }
  const g=new T.BufferGeometry(); g.setAttribute("position", new T.BufferAttribute(P, 3)); g.setAttribute("normal", new T.BufferAttribute(N, 3)); g.setAttribute("uv", new T.BufferAttribute(new Float32Array((A+1)*R*2), 2)); g.setIndex(I);
  const m=matiere(`
    float a=vn(W.xz*.012)*.5+vn(W.xz*.045)*.3+vn(W.xz*.17)*.2, r=vn(W.xz*.045+W.y*.02)*.45+vn(W.xz*.13-W.y*.04)*.35+vn(W.xz*.37)*.2;
    float pente=N.y+.16*(a-.5)+.30*(r-.5);
    N=normalize(N+vec3(vn(W.xz*.03)-.5,0.,vn(W.zx*.03+9.)-.5)*.42);
    c=mix(vec3(.15,.15,.23)*(.6+.8*r),vec3(.86,.90,.98),smoothstep(.56,.70,pente));
    float foret=smoothstep(.46,.56,a+.20*smoothstep(${(FOND+330).toFixed(1)},${(FOND+40).toFixed(1)},W.y)-.22*smoothstep(${(FOND+180).toFixed(1)},${(FOND+420).toFixed(1)},W.y))*smoothstep(.60,.78,N.y+.1)*step(${(FOND+4).toFixed(1)},W.y);
    c=mix(c,vec3(.035,.07,.075)+.10*step(.62,vn(W.xz*.35)),foret*.9);
    vec3 L=eclairer(c,N,W,1.,.12);
    if(W.y<${(FOND+.9).toFixed(1)}){ vec3 M=normalize(vec3(vn(W.xz*.05+temps*.1)-.5,38.,vn(W.zx*.05-temps*.1)-.5)); L=ciel(reflect(-V,M))*.72; }
    c=L;`);
  const o=new T.Mesh(g, m); o.frustumCulled=false; return o;
}

/// Les fenêtres du village, tout en bas.
export function village() {
  const r=hasard(7), P=[], K=[]; for(let i=0;i<230;i++) { const g=i%4, cx=[-620,-880,-480,-1250][g], cz=[-1750,-1500,-2150,-2000][g], a=r()*6.28, l=r()**.7*[190,110,130,90][g], x=cx+Math.cos(a)*l*1.5, z=cz+Math.sin(a)*l; P.push(x, Math.max(loin(x, z), FOND)+3+r()*5, z); K.push(r()); }
  const g=new T.BufferGeometry(); g.setAttribute("position", new T.Float32BufferAttribute(P, 3)); g.setAttribute("k", new T.Float32BufferAttribute(K, 1));
  const m=new T.ShaderMaterial({transparent:true, depthWrite:false, blending:T.AdditiveBlending, uniforms:{...commun, pixels:{value:800}},
    vertexShader:"attribute float k; uniform float pixels, temps; varying float a; void main(){ vec4 p=viewMatrix*vec4(position,1.); gl_Position=projectionMatrix*p; gl_PointSize=clamp(pixels*(6.+7.*k)/-p.z,2.2,18.); a=.65+.35*sin(temps*(.6+k)+k*40.)*k; }",
    fragmentShader:"varying float a; void main(){ float r=length(gl_PointCoord-.5)*2.; gl_FragColor=vec4(vec3(1.,.62,.26)*a*(pow(max(1.-r,0.),2.)*.8+smoothstep(.34,.2,r)),1.); }"});
  const o=new T.Points(g, m); o.frustumCulled=false; return o;
}

function sapin(genre) {
  const r=hasard(90+genre), M=[], etages=[9,8,10][genre], V=new T.Vector3();
  M.push([new T.CylinderGeometry(.02, .042, .34, 7), "#3a2a26", place(0, .15, 0)]);
  const P=[], N=[], C=[], I=[], vert=[teinte("#16312f"), teinte("#1c3c38"), teinte("#21403a")][genre], clair=teinte("#456a5c"), blanc=teinte("#eef3fb");
  const nappe=(y, ray, haut, pend, neige, n, a0)=>{
    const o=P.length/3, cran=Array.from({length:n}, ()=>.80+.34*r()), chute=Array.from({length:n}, ()=>r());
    for(let k=0;k<3;k++) for(let i=0;i<n*2;i++) {
      const a=a0+i/(n*2)*Math.PI*2, b=i>>1, p=i%2===0, t=[.06,.58,1][k], q=ray*t*(k===2 ? (p ? cran[b] : .66) : k===1 ? (p ? 1 : .90) : 1), yy=y+haut*(1-t)-pend*t*t*(p ? 1+.5*chute[b] : .55)+(neige ? .010+(k<2 ? .012 : 0) : 0);
      P.push(Math.cos(a)*q, yy, Math.sin(a)*q); V.set(Math.cos(a)*.75, .75-(k===2 && !neige ? .5 : 0), Math.sin(a)*.75).normalize(); N.push(V.x, V.y, V.z);
      const c=neige ? blanc.clone().multiplyScalar(k===2 ? .88 : 1) : vert.clone().lerp(clair, k===2 && p ? .55 : 0).multiplyScalar(k===0 ? .5 : 1); C.push(c.r, c.g, c.b);
    }
    for(let k=0;k<2;k++) for(let i=0;i<n*2;i++) { const j=(i+1)%(n*2), a=o+k*n*2, b=a+n*2; I.push(a+i, a+j, b+i, b+i, a+j, b+j); }
  };
  for(let e=0;e<etages;e++) {
    const t=e/(etages-1), y=.16+.72*t**.92, ray=(.235-.19*t)*(.9+.2*r()), a=r()*6.28, n=e<etages-3 ? 8 : 6;
    nappe(y, ray, .13, .055, false, n, a); nappe(y+.004, ray*(.84+.06*r()), .125, .045, true, n, a+.12);
  }
  const g=new T.BufferGeometry(); g.setAttribute("position", new T.Float32BufferAttribute(P, 3)); g.setAttribute("normal", new T.Float32BufferAttribute(N, 3)); g.setAttribute("color", new T.Float32BufferAttribute(C, 3)); g.setIndex(I);
  M.push([g, null]); return reunir(M);
}
export function foret() {
  const g=new T.Group(), m=unie({side:T.DoubleSide}), M=new T.Matrix4();
  // Par tranches de piste : la carte graphique ne dessine que celles qu'on voit.
  for(let t=0;t<22;t++) for(let k=0;k<3;k++) {
    const l=sapins.filter(s=>s.genre===k && Math.floor((s.d+50)/60)===t); if(!l.length) continue;
    const o=new T.InstancedMesh(SAPINS[k] ??= sapin(k), m, l.length);
    l.forEach((s, i)=>o.setMatrixAt(i, M.copy(place(s.x, s.y, s.z, s.penche, s.tour, s.penche*.7, s.taille*(.92+.16*(i%3)/2), s.taille, s.taille)))); o.castShadow=o.receiveShadow=true; o.computeBoundingSphere(); g.add(o);
  }
  // Au-delà, la forêt qui monte n'a besoin que de sa silhouette.
  const c=reunir([[.20,.34,.26],[.165,.32,.45],[.125,.30,.63],[.085,.30,.82]].flatMap(([q, h, y], i)=>[[new T.ConeGeometry(q, h, 7, 1, true), i%2 ? "#20403c" : "#1b3836", place(0, y, 0, 0, i)], [new T.ConeGeometry(q*.6, h*.6, 7, 1, true), "#e6edf8", place(.008, y+h*.2+.014, .004, 0, i+.3)]])), r=hasard(12), L=[];
  while(L.length<1500) { const d=-40+r()*1330, cote=r()<.68 ? 1 : -1, s=cote>0 ? 62+r()**1.3*210 : 45+r()*95, x=centre(Math.min(d, FIN))+cote*(demiLargeur(Math.min(d, FIN))+s); if(bruit(x*.017+9, d*.014)+r()*.7<.16) continue; const y=s<133 && d<FIN-2 ? hauteur(x, -d) : loin(x, -d); L.push([x, y-.6, -d, 7+r()*8, r()*6]); }
  const o=new T.InstancedMesh(c, m, L.length); L.forEach(([x, y, z, t, a], i)=>o.setMatrixAt(i, place(x, y, z, 0, a, 0, t))); o.frustumCulled=false; g.add(o);
  return g;
}
const SAPINS=[];

/// Ce qui brille : un cœur et un halo, par points.
export function halos(n) {
  const g=new T.BufferGeometry(), P=new Float32Array(n*3), F=new Float32Array(n*2); g.setAttribute("position", new T.BufferAttribute(P, 3)); g.setAttribute("feu", new T.BufferAttribute(F, 2));
  const m=new T.ShaderMaterial({transparent:true, depthWrite:false, blending:T.AdditiveBlending, uniforms:{...commun, pixels:{value:800}},
    vertexShader:"attribute vec2 feu; uniform float pixels; varying float f; void main(){ vec4 p=viewMatrix*vec4(position,1.); p.xyz*=1.-.35/max(length(p.xyz),.4); gl_Position=projectionMatrix*p; gl_PointSize=min(pixels*feu.y/max(-p.z,.3),pixels*.9)*step(.001,feu.x); f=feu.x*smoothstep(.8,3.,-p.z)*exp(p.z*.0016); }",
    fragmentShader:"varying float f; void main(){ float r=length(gl_PointCoord-.5)*2.; if(r>1.) discard; float a=pow(1.-r,2.6); gl_FragColor=vec4(vec3(1.,.50,.17)*f*(a+.25*pow(1.-r,9.)*vec3(1.,1.5,2.)),1.); }"});
  const o=new T.Points(g, m); o.frustumCulled=false; o.renderOrder=7;
  o.userData.mettre=(i, x, y, z, f, t)=>{ P.set([x, y, z], 3*i); F.set([f, t], 2*i); g.attributes.position.needsUpdate=g.attributes.feu.needsUpdate=true; }; return o;
}
const COUPE=[[0,-.20],[.085,-.195],[.135,-.13],[.155,-.02],[.15,.06],[.115,.15],[.08,.185],[0,.19]].map(([x, y])=>new T.Vector2(x, y));
export const papier=new T.LatheGeometry(COUPE, 14);
export const matierePapier=()=>{ const m=matiere("float h=vP.y, cote=.86+.14*cos(h*160.); vec3 p=mix(c,vec3(1.),.0)*cote; float f=vF; c=eclairer(p*.75,N,W,ombre,.5)*(1.-.6*min(f,1.))+vec3(3.4,1.35,.34)*f*(.45+.75*pow(max(dot(N,V),0.),1.4))*cote*(1.-1.6*max(0.,-h-.02));", {vertexColors:true, tete:"varying float vF; varying vec3 vP;"}); m.vertexShader=m.vertexShader.replace("void main(){", "attribute float feu; varying float vF; varying vec3 vP;\nvoid main(){ vF=feu; vP=position;"); return m; };

const HAUT_MAT=3.75;
function mature() {
  const H=HAUT_MAT, bois="#5a3526";
  return reunir([[new T.CylinderGeometry(.045, .065, H+1, 8), bois, place(0, H/2-.5)], [new T.BoxGeometry(.62, .06, .06), bois, place(.24, H-.18)], [new T.CylinderGeometry(.012, .012, .5, 5), "#2c2226", place(.47, H-.42)],
    [new T.ConeGeometry(.21, .13, 12), "#2c2226", place(.47, H-.62)], [new T.CylinderGeometry(.07, .07, .05, 10), "#2c2226", place(.47, H-1.245)], [new T.SphereGeometry(.10, 10, 7), "#eef3fb", place(0, H+.01, 0, 0, 0, 0, 1, .6, 1)], [new T.SphereGeometry(.3, 12, 8), "#eef3fb", place(0, .02, 0, 0, 0, 0, 1, .45, 1)]]);
}
const lanterne=()=>{ const g=papier.clone().scale(1.45, 1.45, 1.45).translate(0, -.10, 0); g.setAttribute("color", new T.Float32BufferAttribute(Array.from({length:g.attributes.position.count}, ()=>[.95,.72,.50]).flat(), 3)); return g; };

/// Les portes : deux mâts, deux lanternes, et la guirlande qui dit par où passer.
export function allee() {
  const g=new T.Group(), n=portes.length, H=HAUT_MAT, B=[], U=[], L=[];
  const mat=mature();
  const fanions=[];
  portes.forEach((p, k)=>{ for(const c of [-1, 1]) {
    const x=p.x+Math.cos(p.cap)*c*p.large/2, z=-p.d+Math.sin(p.cap)*c*p.large/2, y=hauteur(x, z), a=-p.cap+(c>0 ? 0 : Math.PI);
    B.push([x, y, z, a]); U.push([x+Math.cos(a)*.47, y+H-.84, z-Math.sin(a)*.47]);
  } 
    const [a, b]=B.slice(-2), N=13; for(let i=0;i<N;i++) { const t=(i+.5)/N; fanions.push([a[0]+(b[0]-a[0])*t, a[1]+(b[1]-a[1])*t+H-.10-.42*4*t*(1-t), a[2]+(b[2]-a[2])*t, -p.cap, k, i]); }
    for(let i=0;i<12;i++) { const q=t=>new T.Vector3(a[0]+(b[0]-a[0])*t, a[1]+(b[1]-a[1])*t+H-.06-.42*4*t*(1-t), a[2]+(b[2]-a[2])*t); L.push([q(i/12), q((i+1)/12)]); }
  });
  const m=new T.InstancedMesh(mat, unie(), 2*n); B.forEach(([x, y, z, a], i)=>m.setMatrixAt(i, place(x, y, z, 0, a, 0))); m.castShadow=true; m.frustumCulled=false; g.add(m);
  const pg=lanterne(); const feu=new T.InstancedBufferAttribute(new Float32Array(2*n), 1); pg.setAttribute("feu", feu);
  const l=new T.InstancedMesh(pg, matierePapier(), 2*n); l.castShadow=true; l.frustumCulled=false; g.add(l);
  const tri=new T.BufferGeometry(); tri.setAttribute("position", new T.Float32BufferAttribute([-.20,0,0,.20,0,0,0,-.42,0], 3)); tri.setAttribute("normal", new T.Float32BufferAttribute([0,0,1,0,0,1,0,0,1], 3)); tri.setAttribute("color", new T.Float32BufferAttribute(Array(9).fill(1), 3)); tri.setAttribute("uv", new T.Float32BufferAttribute([0,0,0,0,0,1], 2));
  const tm=matiere("c=vT; c=eclairer(c,N,W,ombre,.3)+c*OR*.55*max(dot(-N,soleil),0.)*ombre;", {side:T.DoubleSide, tete:"varying vec3 vT;"}); tm.vertexShader=tm.vertexShader.replace("void main(){", "attribute vec3 tissu; uniform float temps; varying vec3 vT;\nvoid main(){ vT=tissu;").replace("vec4 worldPosition=M*vec4(transformed,1.)", "transformed.z+=uv.y*.16*sin(temps*3.1+M[3][0]*3.+M[3][2]); vec4 worldPosition=M*vec4(transformed,1.)"); tm.uniforms.temps=commun.temps;
  const T3=new Float32Array(fanions.length*3), q=["#c8342b", "#f1e4cc", "#1f6f78"].map(teinte); fanions.forEach((f, i)=>{ const c=q[f[5]%3]; T3.set([c.r, c.g, c.b], 3*i); }); tri.setAttribute("tissu", new T.InstancedBufferAttribute(T3, 3));
  const f=new T.InstancedMesh(tri, tm, fanions.length); fanions.forEach(([x, y, z, a], i)=>f.setMatrixAt(i, place(x, y, z, 0, a, 0))); f.castShadow=true; f.frustumCulled=false; g.add(f);
  const cg=new T.CylinderGeometry(.011, .011, 1, 4), cm=new T.InstancedMesh(reunir([[cg, "#3a2b2c"]]), unie(), L.length), X=new T.Vector3(), Y=new T.Vector3(0, 1, 0), Q=new T.Quaternion(); L.forEach(([a, b], i)=>{ X.subVectors(b, a); const e=X.length(); Q.setFromUnitVectors(Y, X.normalize()); cm.setMatrixAt(i, new T.Matrix4().compose(a.clone().lerp(b, .5), Q, new T.Vector3(1, e, 1))); }); cm.frustumCulled=false; g.add(cm);
  // Les jalons du bord : leur défilement donne la vitesse.
  const J=[]; for(let d=20;d<ARRIVEE-20;d+=16) for(const c of [-1, 1]) { const x=centre(d)+c*(demiLargeur(d)+.9); J.push([x, hauteur(x, -d), -d]); }
  const jg=reunir([[new T.CylinderGeometry(.022, .028, 1.7, 6), "#3c2c2e", place(0, .55)], [new T.CylinderGeometry(.034, .034, .30, 6), "#d9472f", place(0, 1.22)], [new T.SphereGeometry(.05, 6, 5), "#eef3fb", place(0, 1.42, 0, 0, 0, 0, 1, .6, 1)]]), j=new T.InstancedMesh(jg, unie(), J.length); J.forEach((p, i)=>j.setMatrixAt(i, place(...p, 0, p[2], Math.sin(p[2]*7)*.05))); j.castShadow=true; j.frustumCulled=false; g.add(j);
  const h=halos(2*n); g.add(h); const etat=new Float32Array(n), vise=new Float32Array(n);
  g.userData={lanternes:U, etat, vise,
    vider() { etat.fill(.16); vise.fill(.16); },
    /// `suivante` : la porte à prendre, qui respire.
    animer(dt, t, suivante) {
      for(let k=0;k<n;k++) {
        const w=k===suivante ? .55+.22*Math.sin(t*5) : vise[k]; etat[k]+=(w-etat[k])*(1-Math.exp(-dt*(vise[k]>1 ? 9 : 4)));
        for(let c=0;c<2;c++) { const i=2*k+c, [x, y, z]=U[i], b=Math.sin(t*1.7+i*2.1)*.10, e=etat[k]*(1+.06*Math.sin(t*13+i)+.05*Math.sin(t*7.3+i*3)); l.setMatrixAt(i, place(x, y, z, b*.5, i, b)); feu.array[i]=e; h.userData.mettre(i, x, y, z, e>.3 ? Math.min(e, 1.5)*.34 : .03, 2.3+1.5*Math.min(e, 1.4)); }
      }
      l.instanceMatrix.needsUpdate=feu.needsUpdate=true;
    }};
  g.userData.vider(); return g;
}

/// Le bord des tremplins : un trait bleu en travers de la neige et deux fanions, pour choisir son saut de loin.
export function bords() {
  const P=[], I=[], Q=[], M=[], bleu="#2456a8";
  const ruban=(n, lieu)=>{ const o=P.length/3; for(let i=0;i<=n;i++) for(const q of [-1, 1]) { const [x, d]=lieu(i/n, q); P.push(x, hauteur(x, -d)+.03, -d); Q.push(q, i/n); } for(let i=0;i<n;i++) { const a=o+2*i; I.push(a, a+2, a+1, a+1, a+2, a+3); } };
  for(const [ou, , long, large, ecart] of TREMPLINS) {
    const c=centre(ou)+ecart; ruban(24, (t, q)=>[c-large+2*large*t, ou-.29+.25*q]);
    // Les deux côtés montent avec la neige : la forme du tremplin se lit de loin.
    for(const s of [-1, 1]) ruban(28, (t, q)=>{ const d=ou-long*.85*(1-t)-.1; return [centre(d)+ecart+s*large+.17*q, d]; });
    for(const q of [-1, 1]) {
      const x=c+q*(large+1.5), y=hauteur(x, -ou+.3), f=new T.BufferGeometry();
      f.setAttribute("position", new T.Float32BufferAttribute([0,0,0,-q*.72,-.17,0,0,-.36,0], 3)); f.setAttribute("normal", new T.Float32BufferAttribute([0,0,1,0,0,1,0,0,1], 3));
      M.push([new T.CylinderGeometry(.024, .03, 2.1, 6), "#3c2c2e", place(x, y+.75, -ou+.3)], [f, bleu, place(x, y+1.76, -ou+.3)]);
    }
  }
  const g=new T.BufferGeometry(); g.setAttribute("position", new T.Float32BufferAttribute(P, 3)); g.setIndex(I); g.computeVertexNormals(); g.setAttribute("uv", new T.Float32BufferAttribute(Q, 2));
  const trait=new T.Mesh(g, matiere("float b=abs(vU.x)*1.3+.55*(vn(W.xz*7.)-.5)+.35*(vn(W.xz*31.)-.5); c=eclairer(vec3(.10,.27,.66)*(.8+.5*vn(W.xz*24.)),N,W,ombre,.18); alpha=.82*(1.-smoothstep(.55,1.,b));", {transparent:true, depthWrite:false, side:T.DoubleSide, polygonOffset:true, polygonOffsetFactor:-2, polygonOffsetUnits:-4})), fanions=new T.Mesh(reunir(M), unie({side:T.DoubleSide}));
  trait.receiveShadow=true; fanions.castShadow=true; const tout=new T.Group(); tout.add(trait, fanions); return tout;
}

/// L'ombre du saut, droit dessous : elle dit la hauteur et le point de chute.
export function ombreDuSaut() {
  const o=new T.Mesh(new T.PlaneGeometry(2, 2).rotateX(-Math.PI/2), new T.ShaderMaterial({transparent:true, depthWrite:false, polygonOffset:true, polygonOffsetFactor:-4, polygonOffsetUnits:-8, uniforms:{force:{value:0}},
    vertexShader:"varying vec2 q; void main(){ q=position.xz; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.); }", fragmentShader:"varying vec2 q; uniform float force; void main(){ gl_FragColor=vec4(.19,.22,.50,force*(1.-smoothstep(.25,1.,length(q)))); }"}));
  const haut=new T.Vector3(0, 1, 0), n=new T.Vector3(); o.renderOrder=2; o.frustumCulled=false;
  o.userData.poser=(x, z, vol, pente)=>{ o.visible=vol>.12; if(!o.visible) return; o.position.set(x, hauteur(x, z)+.05, z); o.quaternion.setFromUnitVectors(haut, n.set(...pente)); o.scale.set(.55+.12*vol, 1, .85+.16*vol); o.material.uniforms.force.value=Math.min(1, vol*1.5)*.62/(1+.10*vol); };
  return o;
}

/// Le chemin du chalet : ses lanternes dorment, puis s'allument l'une après l'autre quand on est arrivé.
export function retour() {
  const g=new T.Group(), L=[]; for(let i=0;i<5;i++) for(const c of [-1, 1]) { const d=1116+i*10, x=centre(d)-i*i*.6+c*(9-.9*i), z=-d; L.push([x, hauteur(x, z), z, c>0 ? 0 : Math.PI]); }
  const n=L.length, m=new T.InstancedMesh(mature(), unie(), n), p=lanterne(), feu=new T.InstancedBufferAttribute(new Float32Array(n), 1); p.setAttribute("feu", feu);
  const l=new T.InstancedMesh(p, matierePapier(), n), h=halos(n), U=L.map(([x, y, z, a])=>[x+Math.cos(a)*.47, y+HAUT_MAT-.84, z-Math.sin(a)*.47]);
  L.forEach(([x, y, z, a], i)=>{ m.setMatrixAt(i, place(x, y, z, 0, a)); l.setMatrixAt(i, place(...U[i], 0, i)); }); m.castShadow=l.castShadow=true; m.frustumCulled=l.frustumCulled=false; g.add(m, l, h);
  /// `depuis` : secondes passées depuis l'arrivée. Une lanterne trop près de l'œil s'efface.
  g.userData.animer=(t, depuis, oeil)=>{ U.forEach(([x, y, z], i)=>{ const [a, b, c, d]=L[i], ici=depuis && Math.hypot(a-oeil.x, c-oeil.z)<6.5 ? 0 : 1; m.setMatrixAt(i, place(a, b, c, 0, d, 0, ici)); l.setMatrixAt(i, place(x, y, z, 0, i, 0, ici)); const e=ici*(.14+1.25*doux(.3, .9, depuis-(i>>1)*.28))*(1+.06*Math.sin(t*12+i*2)); feu.array[i]=e; h.userData.mettre(i, x, y, z, e>.3 ? e*.34 : .03*ici, 2.3+1.5*e); }); feu.needsUpdate=m.instanceMatrix.needsUpdate=l.instanceMatrix.needsUpdate=true; };
  return g;
}

/// L'arrivée : une arche de bois, une banderole, un chalet aux fenêtres allumées.
export function arrivee(mot) {
  const g=new T.Group(), c=centre(ARRIVEE), y=hauteur(c, -ARRIVEE), w=7.6, bois="#55311f", M=[];
  for(const s of [-1, 1]) { const yy=hauteur(c+s*w, -ARRIVEE)-y; M.push([new T.CylinderGeometry(.16, .22, 7, 10), bois, place(s*w, yy+2.9)], [new T.CylinderGeometry(.10, .12, 3.2, 8), bois, place(s*(w-.95), 5.0, 0, 0, 0, s*-.72)], [new T.SphereGeometry(.7, 14, 9), "#eef3fb", place(s*w, yy+.05, 0, 0, 0, 0, 1, .5, 1)]); }
  M.push([new T.CylinderGeometry(.16, .16, 2*w+2.2, 10), bois, place(0, 6.2, 0, 0, 0, Math.PI/2)], [new T.CylinderGeometry(.17, .17, 2*w+1.8, 10, 1, false, 0, Math.PI), "#eef3fb", place(0, 6.27, 0, Math.PI/2*0, 0, Math.PI/2)]);
  const cadre=new T.Mesh(reunir(M), unie()); cadre.castShadow=true; g.add(cadre);
  const t=document.createElement("canvas"); t.width=1024; t.height=160; const k=t.getContext("2d"); k.fillStyle="#b92f27"; k.fillRect(0, 0, 1024, 160); k.fillStyle="#f6e9d2"; k.fillRect(0, 12, 1024, 5); k.fillRect(0, 143, 1024, 5); k.font="600 92px Georgia, 'Times New Roman', serif"; k.textAlign="center"; k.textBaseline="middle"; k.letterSpacing="14px"; k.fillText(mot, 512, 84);
  const tx=new T.CanvasTexture(t); tx.anisotropy=8; const bm=matiere("vec3 t=pow(texture2D(carte,vU).rgb,vec3(2.2)); c=eclairer(t,N,W,ombre,.3)+t*OR*.35*max(dot(-N,soleil),0.)+t*vec3(.5,.22,.08);", {side:T.DoubleSide, uniforms:{carte:{value:tx}}, tete:"uniform sampler2D carte;"});
  const b=new T.Mesh(new T.PlaneGeometry(10.5, 1.62, 24, 1), bm); b.position.y=5.2; b.castShadow=true; g.add(b); g.position.set(c, y, -ARRIVEE);
  // Le chalet, au bout du plat.
  const C=[], cx=centre(1172)-21, cz=-1172, cy=hauteur(cx, cz)-.5, mur="#6b3f28", toit="#eaf0fa";
  C.push([new T.BoxGeometry(11, 3.2, 8), mur, place(0, 1.6)], [new T.BoxGeometry(11.6, .5, 8.6), "#6f6a74", place(0, .2)]);
  for(let i=0;i<9;i++) C.push([new T.BoxGeometry(11.12, .05, 8.12), "#472818", place(0, .6+i*.3)]);
  const pig=new T.Shape(); pig.moveTo(-5.5, 0); pig.lineTo(5.5, 0); pig.lineTo(0, 3.6); C.push([new T.ExtrudeGeometry(pig, {depth:7.9, bevelEnabled:false}), "#5d3522", place(0, 3.2, -3.95)]);
  for(const s of [-1, 1]) C.push([new T.BoxGeometry(7.9, .2, 10.4), "#3d2318", place(s*3.05, 4.72, 0, 0, 0, -s*.58)], [new T.BoxGeometry(7.8, .55, 10.3), toit, place(s*3.2, 5.03, 0, 0, 0, -s*.58)]);
  C.push([new T.CylinderGeometry(.34, .34, 10.3, 10), toit, place(0, 7.2, 0, Math.PI/2)], [new T.BoxGeometry(.9, 2.4, .9), "#77707a", place(2.6, 7, -1.5)], [new T.BoxGeometry(1.05, .3, 1.05), toit, place(2.6, 8.3, -1.5)], [new T.BoxGeometry(11.4, .14, 1.7), "#5a3422", place(0, 3.15, 4.7)]);
  for(let i=0;i<12;i++) C.push([new T.BoxGeometry(.08, .9, .06), "#4a2a1b", place(-5.6+i*1.02, 3.6, 5.5)]); C.push([new T.BoxGeometry(11.4, .09, .1), "#4a2a1b", place(0, 4.05, 5.5)]);
  const ch=new T.Mesh(reunir(C), unie()); ch.castShadow=ch.receiveShadow=true; const V=[]; for(const [x, yy, l, h] of [[-3.6,1.7,1.3,1.3],[-1.4,1.7,1.3,1.3],[3.4,1.7,1.3,1.3],[-1.5,4.5,1.1,1.2],[1.5,4.5,1.1,1.2]]) V.push([x, yy, l, h]);
  const vit=new T.Mesh(reunir([...V.map(([x, yy, l, h])=>[new T.PlaneGeometry(l, h), "#ffffff", place(x, yy, 4.08)]), [new T.PlaneGeometry(1.15, 2.1), "#9a8a7a", place(1, 1.5, 4.08)]]), new T.ShaderMaterial({uniforms:{...commun}, vertexColors:true, vertexShader:"varying vec3 c, vW; void main(){ c=color; vec4 p=modelMatrix*vec4(position,1.); vW=p.xyz; gl_Position=projectionMatrix*viewMatrix*p; }", fragmentShader:`varying vec3 c, vW; ${LUMIERE} void main(){ gl_FragColor=vec4(rendre(brume(vec3(3.2,1.6,.52)*c*c*(.8+.3*vn(vW.xy*1.6)),vW)),1.); }`}));
  const croix=new T.Mesh(reunir(V.flatMap(([x, yy, l, h])=>[[new T.BoxGeometry(l, .07, .07), "#3d2318", place(x, yy, 4.1)], [new T.BoxGeometry(.07, h, .07), "#3d2318", place(x, yy, 4.1)], [new T.BoxGeometry(l+.3, .14, .2), toit, place(x, yy-h/2-.04, 4.16)]])), unie());
  const maison=new T.Group(); maison.add(ch, vit, croix); maison.position.set(cx, cy, cz); maison.rotation.y=.55; g.userData.maison=maison;
  const h=halos(8); h.userData.mettre(0, c-w+.3, y+5, -ARRIVEE, .5, 4); h.userData.mettre(1, c+w-.3, y+5, -ARRIVEE, .5, 4); V.slice(0, 5).forEach(([x, yy], i)=>{ const p=new T.Vector3(x, yy, 4.5).applyEuler(maison.rotation).add(maison.position); h.userData.mettre(2+i, p.x, p.y, p.z, .34, 5); });
  const tout=new T.Group(); tout.add(g, maison, h); return tout;
}
