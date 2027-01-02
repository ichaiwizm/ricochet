// L'allumeur : un petit bonhomme au manteau rouge, une lanterne sur le dos. Chaque articulation est calculée à partir de la neige.
import * as T from "./vendor/three.module.js";
import {hauteur} from "./piste.js";
import {unie, commun} from "./lumiere.js";
import {reunir, place, papier, matierePapier} from "./decor.js";
const V=(x=0, y=0, z=0)=>new T.Vector3(x, y, z), vers=(a, b, k)=>a+(b-a)*k, borne=(x, a, b)=>Math.max(a, Math.min(b, x));
const tour=(points, n=14)=>new T.LatheGeometry(points.map(([r, y])=>new T.Vector2(r, y)), n);
const ROUGE="#c63a2a", SOMBRE="#8f2420", BLEU="#26324f", CREME="#f0e3cb", CUIR="#4a2c20", VERT="#1d6e74", BOIS="#a8713f";

export function allumeur() {
  const g=new T.Group(); g.matrixAutoUpdate=false; const m=unie(), P={};
  const faire=(nom, morceaux)=>{ const o=new T.Mesh(reunir(morceaux), m); o.castShadow=o.receiveShadow=true; o.matrixAutoUpdate=false; o.frustumCulled=false; g.add(o); P[nom]=o; return o; };
  const boule=(r)=>new T.SphereGeometry(r, 14, 10);
  for(const c of ["G", "D"]) {
    faire("cuisse"+c, [[tour([[0,-.02],[.085,0],[.108,.2],[.098,.6],[.083,1],[0,1.02]]), BLEU], [boule(.084), BLEU, place(0, 1, 0, 0, 0, 0, 1, .22, 1)]]);
    faire("genou"+c, [[boule(.088), BLEU]]);
    faire("tibia"+c, [[tour([[0,-.02],[.084,0],[.090,.25],[.092,.66],[.108,.74],[.108,.80],[0,.82]]), BLEU], [tour([[.072,.72],[.076,1],[0,1]]), CUIR]]);
    faire("pied"+c, [[new T.CapsuleGeometry(.062, .19, 5, 12), CUIR, place(0, .075, -.045, Math.PI/2)], [tour([[.072,0],[.076,.16],[.07,.2],[0,.2]]), CUIR, place(0, .06, .05)], [new T.BoxGeometry(.13, .03, .07), "#d9b36a", place(0, .135, -.02)], [new T.BoxGeometry(.12, .04, .36), "#2b2326", place(0, .02, 0)]]);
    // Le ski : étroit au pied, spatule relevée.
    const S=new T.PlaneGeometry(1, 1, 2, 26).rotateX(-Math.PI/2), D=S.attributes.position, K=[]; for(let i=0;i<D.count;i++) { const t=D.getZ(i), z=t*1.72, a=Math.abs(t)*2, l=.088+.034*a*a-.10*Math.max(0, a-.9)*8*.11; D.setX(i, D.getX(i)*l*(a>.985 ? .5 : 1)); D.setY(i, .016+(t<-.38 ? ((-t-.38)/.12)**2*.11 : 0)+(t>.45 ? (t-.45)**2*6 : 0)); D.setZ(i, z-.08); const q=new T.Color(Math.abs(D.getX(i))<.01 ? "#e7b04a" : "#1d6e74"); K.push(q.r, q.g, q.b); } S.setAttribute("color", new T.Float32BufferAttribute(K, 3)); S.computeVertexNormals();
    const s2=S.clone(); s2.translate(0, -.014, 0); faire("ski"+c, [[S, null], [s2, "#2b2326"]]); P["ski"+c].material=unie({side:T.DoubleSide});
    faire("bras"+c, [[tour([[0,-.03],[.072,0],[.078,.25],[.068,1],[0,1.02]]), ROUGE]]);
    faire("coude"+c, [[boule(.070), ROUGE]]);
    faire("avant"+c, [[tour([[0,-.02],[.068,0],[.066,.5],[.060,.80],[.072,.83],[.072,.90],[0,.91]]), ROUGE], [tour([[.046,.88],[.05,1],[0,1]]), CREME]]);
    faire("main"+c, [[new T.CapsuleGeometry(.048, .05, 5, 10), CUIR, place(0, 0, 0, 0, 0, Math.PI/2)], [new T.CapsuleGeometry(.022, .05, 4, 8), CUIR, place(0, .03, -.04, .6)]]);
    faire("baton"+c, [[new T.CylinderGeometry(.0085, .0065, 1.12, 6), BOIS, place(0, -.46)], [new T.CylinderGeometry(.018, .017, .13, 8), CUIR, place(0, .03)], [new T.TorusGeometry(.05, .007, 5, 14), CUIR, place(0, -.94, 0, Math.PI/2)]]);
  }
  // Le manteau : court, évasé, ceinturé. De dos : le châssis de bois et la lanterne.
  faire("tronc", [[tour([[.0,-.17],[.205,-.17],[.208,-.145],[.190,-.02],[.166,.08],[.172,.22],[.192,.38],[.184,.46],[.12,.53],[.06,.56],[0,.56]], 20), ROUGE, place(0, 0, 0, 0, 0, 0, 1.06, 1, .80)], [tour([[.207,-.185],[.213,-.165],[.209,-.14]], 20), CREME, place(0, 0, 0, 0, 0, 0, 1.06, 1, .80)], [tour([[.170,.055],[.176,.075],[.172,.10]], 20), CUIR, place(0, 0, 0, 0, 0, 0, 1.06, 1, .82)],
    [new T.CapsuleGeometry(.018, .36, 4, 8), CUIR, place(-.10, .30, -.145, .08)], [new T.CapsuleGeometry(.018, .36, 4, 8), CUIR, place(.10, .30, -.145, .08)],
    ...[-1, 1].flatMap(s=>[[new T.BoxGeometry(.026, .62, .026), BOIS, place(s*.135, .30, .185)], [new T.BoxGeometry(.022, .022, .24), BOIS, place(s*.135, .03, .29)]]), [new T.BoxGeometry(.30, .026, .026), BOIS, place(0, .60, .185)], [new T.BoxGeometry(.30, .026, .026), BOIS, place(0, .30, .185)], [new T.BoxGeometry(.30, .022, .25), "#7d5230", place(0, .02, .29)], [new T.CylinderGeometry(.065, .065, .30, 12), CREME, place(0, -.055, .24, 0, 0, Math.PI/2)], [new T.BoxGeometry(.024, .024, .18), BOIS, place(0, .60, .26)]]);
  faire("tete", [[new T.SphereGeometry(.112, 18, 14), "#d99a78", place(0, .02, 0, 0, 0, 0, .94, 1.06, 1)], [tour([[.118,.035],[.131,.045],[.133,.10],[.122,.112],[.116,.14],[.088,.20],[.045,.235],[0,.245]], 18), CREME], [tour([[.131,.055],[.136,.072],[.132,.09]], 18), ROUGE], [new T.SphereGeometry(.052, 12, 9), ROUGE, place(0, .275, .012)],
    [new T.TorusGeometry(.112, .016, 6, 22), "#2b2326", place(0, .035, 0, Math.PI/2)], [new T.SphereGeometry(.062, 14, 9), "#e58a2e", place(0, .035, -.082, 0, 0, 0, 1.35, .72, .62)], [new T.SphereGeometry(.018, 8, 6), "#cf8a68", place(0, -.012, -.116)]]);
  faire("col", [[new T.TorusGeometry(.088, .046, 9, 20), VERT, place(0, 0, 0, Math.PI/2)], [new T.TorusGeometry(.094, .036, 8, 20), "#185d63", place(.008, .05, 0, Math.PI/2+.12)]]);
  const pg=papier.clone().scale(.72, .80, .72); pg.setAttribute("color", new T.Float32BufferAttribute(Array.from({length:pg.attributes.position.count}, ()=>[.95,.72,.5]).flat(), 3)); const feu=new Float32Array(pg.attributes.position.count).fill(.9); pg.setAttribute("feu", new T.BufferAttribute(feu, 1));
  const lanterne=new T.Mesh(pg, matierePapier()); lanterne.matrixAutoUpdate=false; lanterne.frustumCulled=false; lanterne.castShadow=true; g.add(lanterne);
  const cap=faire("chapeau", [[new T.ConeGeometry(.115, .075, 10), "#2c2226", place(0, .175)], [new T.CylinderGeometry(.045, .045, .04, 10), "#2c2226", place(0, -.17)], [new T.TorusGeometry(.03, .006, 5, 10), "#2c2226", place(0, .23)]]);

  // L'écharpe : onze points qui suivent le vent, dans le repère du monde.
  const N=12, E=Array.from({length:N}, ()=>({p:V(), q:V()})), eg=new T.BufferGeometry(), ep=new Float32Array(N*6), en=new Float32Array(N*6), ec=[], ei=[]; for(let i=0;i<N;i++) { const c=new T.Color(i>=N-2 ? CREME : i%4===3 ? "#2a8a8c" : VERT); ec.push(c.r, c.g, c.b, c.r, c.g, c.b); if(i) ei.push(2*i-2, 2*i-1, 2*i, 2*i, 2*i-1, 2*i+1); }
  eg.setAttribute("position", new T.BufferAttribute(ep, 3)); eg.setAttribute("normal", new T.BufferAttribute(en, 3)); eg.setAttribute("color", new T.Float32BufferAttribute(ec, 3)); eg.setIndex(ei); const echarpe=new T.Mesh(eg, unie({side:T.DoubleSide})); echarpe.castShadow=true; echarpe.frustumCulled=false;

  const r={phi:0, tuck:0, flex:0, air:0, vv:0, ecart:0, tetey:0, bal:0, bv:0}, X=V(), Y=V(), Z=V(), M=new T.Matrix4(), a=V(), b=V(), n=V(), tmp=V();
  const os=(nom, A, B, cote)=>{ Y.subVectors(B, A); const l=Y.length(); Y.divideScalar(l||1); X.copy(cote).addScaledVector(Y, -cote.dot(Y)).normalize(); Z.crossVectors(X, Y); const o=P[nom]; o.matrix.makeBasis(X, Y.clone().multiplyScalar(l), Z).setPosition(A); };
  const poser=(nom, p, x, y, z)=>P[nom].matrix.makeBasis(x, y, z).setPosition(p);
  /// Deux os, une direction pour le pli.
  const plier=(A, B, l1, l2, pole)=>{ const d=V().subVectors(B, A), l=borne(d.length(), .05, l1+l2-.004); d.normalize(); const c=(l1*l1+l*l-l2*l2)/(2*l1*l), s=Math.sqrt(Math.max(0, 1-c*c)), p=pole.clone().addScaledVector(d, -pole.dot(d)).normalize(); return [A.clone().addScaledVector(d, l1*c).addScaledVector(p, l1*s), A.clone().addScaledVector(d, l)]; };
  const autour=(v, axe, t)=>v.clone().applyAxisAngle(axe, t);
  let premier=true;
  /// `s` : l'état de la glisse, `p` : la position lissée, `regard` : où va la piste.
  function animer(s, p, dt, regard) {
    const k=x=>1-Math.exp(-dt*x), v=s.vitesse;
    a.set(...s.avant); n.set(...s.n); if(!s.sol) { n.lerp(V(0, 1, 0), .5).normalize(); a.addScaledVector(n, -a.dot(n)).normalize(); }
    b.crossVectors(a, n).normalize(); a.crossVectors(n, b).normalize();
    r.air=vers(r.air, s.sol ? 0 : 1, k(s.sol ? 14 : 7)); r.tuck=vers(r.tuck, s.recherche*(1-r.air*.5), k(7));
    r.phi=vers(r.phi, s.carre*borne(v/15, .12, 1)*(s.sol ? .92 : .25), k(11));
    const coup=s.sol ? borne(s.choc*.035, 0, .30) : 0; r.vv+=((.06+.17*r.tuck+.24*s.charge+coup+.10*Math.abs(s.carre)+.20*r.air-r.flex)*210-r.vv*19)*Math.min(dt, .02); r.flex=borne(r.flex+r.vv*Math.min(dt, .02), -.04, .42);
    const phi=r.phi, dr=autour(n, a, phi*.94), cote=b.clone();                                                            // le corps penche vers l'intérieur
    const bosse=.010*Math.sin(p.z*5.1)*borne(v/12, 0, 1)*(1-r.air), base=p.clone();
    const H=.80-r.flex, bassin=base.clone().addScaledVector(dr, H+bosse).addScaledVector(a, -.10-.10*r.tuck-.12*s.charge).addScaledVector(b, -phi*.035);
    const droit=autour(n, a, phi*.52), incl=.42+.50*r.tuck+.28*s.charge-.10*r.air+coup*.8, tronc=droit.clone().multiplyScalar(Math.cos(incl)).addScaledVector(a, Math.sin(incl)).normalize();
    const vise=regard.clone().addScaledVector(tronc, -regard.dot(tronc)).normalize(), ep2=V().crossVectors(vise, tronc).normalize().lerp(V().crossVectors(a, tronc).normalize(), .35).normalize(), dos=V().crossVectors(ep2, tronc);
    poser("tronc", bassin, ep2, tronc, dos);
    const cou=bassin.clone().addScaledVector(tronc, .555), yt=tronc.clone().lerp(V(0, 1, 0), .62).addScaledVector(regard, -.10).normalize(), zt=regard.clone().negate().addScaledVector(yt, regard.dot(yt)).normalize(), xt=V().crossVectors(yt, zt);
    poser("col", cou.clone().addScaledVector(tronc, -.01), ep2, tronc, dos); poser("tete", cou.clone().addScaledVector(yt, .125).addScaledVector(regard, .035), xt, yt, zt);
    // La lanterne se balance à son crochet.
    r.bv+=((-s.carre*.5-r.bal)*60-r.bv*4)*Math.min(dt, .02); r.bal+=r.bv*Math.min(dt, .02);
    const yl=autour(V(0, 1, 0).lerp(tronc, .35).normalize(), a, -r.bal*.5), zl=V().crossVectors(ep2, yl).normalize(), xl=V().crossVectors(yl, zl), cl=bassin.clone().addScaledVector(tronc, .56).addScaledVector(dos, .32).addScaledVector(yl, -.235);
    lanterne.matrix.makeBasis(xl, yl, zl).setPosition(cl); cap.matrix.copy(lanterne.matrix); feu.fill(.80+.08*Math.sin(commun.temps.value*11)+.06*Math.sin(commun.temps.value*17.3)); pg.attributes.feu.needsUpdate=true; r.flamme=cl;
    for(const [c, q] of [["G", -1], ["D", 1]]) {
      // Le ski intérieur avance, l'extérieur porte.
      const inter=q*Math.sign(phi), e=.135+.035*Math.abs(phi), pied=base.clone().addScaledVector(b, q*e).addScaledVector(a, inter>0 ? .13*Math.abs(phi) : -.04*Math.abs(phi));
      // Passé le bord d'une bosse, la neige se dérobe : le pied suit le corps, il ne la cherche pas.
      const sol=Math.max(hauteur(pied.x, pied.z), base.y-(s.sol ? .22 : .05)); pied.y=vers(Math.max(pied.y, sol), sol, 1-r.air)+.012; if(r.air>.01) pied.addScaledVector(n, r.air*.10*(q>0 ? 1 : .6));
      const tourne=phi*1.06, xs=autour(b, a, tourne), ys=autour(n, a, tourne), as=a.clone().addScaledVector(ys, r.air*.16).normalize(), zs=as.clone().negate(); ys.crossVectors(zs, xs).normalize();
      poser("ski"+c, pied, xs, ys, zs); poser("pied"+c, pied.clone().addScaledVector(ys, .016), xs, ys, zs);
      const cheville=pied.clone().addScaledVector(ys, .16).addScaledVector(as, -.045), hanche=bassin.clone().addScaledVector(ep2, q*.088).addScaledVector(dr, -.045);
      const pole=as.clone().addScaledVector(xs, .30*s.carre+q*.10*(1-Math.abs(phi))), [G, C]=plier(hanche, cheville, .395, .385, pole);
      os("cuisse"+c, hanche, G, ep2); poser("genou"+c, G, ep2, tronc, dos); os("tibia"+c, G, cheville, xs);
      // Les bras : ouverts en virage, ramassés en recherche de vitesse, écartés en l'air.
      const ouvert=(.40+.14*Math.abs(phi)+.30*r.air)*(1-.66*r.tuck*(1-r.air)), ep=bassin.clone().addScaledVector(tronc, .445).addScaledVector(ep2, q*.185), plante=Math.max(0, q*s.carre)*.10;
      const main=bassin.clone().addScaledVector(tronc, .20+.20*r.tuck+.30*r.air).addScaledVector(vise, vers(.34, .43, r.tuck)+plante).addScaledVector(ep2, q*ouvert).addScaledVector(V(0, 1, 0), .03*Math.sin(commun.temps.value*3+q)*(1-r.tuck)-plante*.6);
      const [J, F]=plier(ep, main, .285, .275, ep2.clone().multiplyScalar(q*.9).addScaledVector(tronc, -.75).addScaledVector(dos, .5));
      os("bras"+c, ep, J, dos); poser("coude"+c, J, ep2, tronc, dos); os("avant"+c, J, F, dos); poser("main"+c, F, ep2, tronc, dos);
      const yb=V(0, 1, 0).lerp(tronc, .2).addScaledVector(a, .62+1.9*r.tuck+.5*borne(v/25, 0, 1)).addScaledVector(b, -q*.13*(1-r.tuck)).normalize(), xb=b.clone().addScaledVector(yb, -b.dot(yb)).normalize(); poser("baton"+c, F, xb, yb, V().crossVectors(xb, yb));
    }
    // La chute : tout roule autour du ventre, la neige cache le reste.
    if(s.chute>0) { const t=1.35-s.chute, c=base.clone().addScaledVector(n, .5); g.matrix.makeTranslation(c.x, c.y-.15*Math.sin(Math.min(1, t)*3), c.z).multiply(M.makeRotationAxis(b, -7.2*(1-Math.exp(-1.5*t)))).multiply(M.makeRotationAxis(a, 2.1*Math.sin(t*2.3))).multiply(M.makeTranslation(-c.x, -c.y, -c.z)); } else g.matrix.identity();
    // L'écharpe.
    const att=cou.clone().addScaledVector(dos, .10).addScaledVector(ep2, -.17), W=commun.temps.value; if(s.chute>0) att.applyMatrix4(g.matrix);
    if(premier || att.distanceTo(E[0].p)>6) { E.forEach((e, i)=>{ e.p.copy(att).addScaledVector(a, -.1*i); e.q.copy(e.p); }); premier=false; }
    const pas=Math.max(1, Math.round(dt*120)), h=dt/pas; tmp.copy(E[0].p);
    for(let j=0;j<pas;j++) { E[0].p.lerpVectors(tmp, att, (j+1)/pas); for(let i=1;i<N;i++) { const e=E[i], vx=(e.p.x-e.q.x)/h, vy=(e.p.y-e.q.y)/h, vz=(e.p.z-e.q.z)/h, f=7; e.q.copy(e.p); e.p.x+=(vx-vx*f*h-b.x*v*.32*h+(Math.sin(W*9+i*.9)*(3+v*.9))*h)*h; e.p.y+=(vy-vy*f*h+(-5+Math.sin(W*11-i*.8)*(1.5+v*.55)+v*.10)*h)*h; e.p.z+=(vz-vz*f*h-b.z*v*.32*h)*h; }
      for(let q=0;q<3;q++) for(let i=1;i<N;i++) { const d=V().subVectors(E[i].p, E[i-1].p), l=d.length()||1, f=(l-.092)/l; if(i===1) E[1].p.addScaledVector(d, -f); else { E[i].p.addScaledVector(d, -f*.5); E[i-1].p.addScaledVector(d, f*.5); } }
      for(const e of E) { const y=hauteur(e.p.x, e.p.z)+.03; if(e.p.y<y) e.p.y=y; } }
    for(let i=0;i<N;i++) { const d=V().subVectors(E[Math.min(i+1, N-1)].p, E[Math.max(i-1, 0)].p).normalize(), l=V().crossVectors(d, autour(V(0, 1, 0), a, .5+.5*Math.sin(i*.5+W*3))).normalize(), no=V().crossVectors(l, d), w=.052+.018*i/N; for(const c of [0, 1]) { const o=6*i+3*c, q=E[i].p; ep[o]=q.x+l.x*w*(c ? 1 : -1); ep[o+1]=q.y+l.y*w*(c ? 1 : -1); ep[o+2]=q.z+l.z*w*(c ? 1 : -1); en[o]=no.x; en[o+1]=no.y; en[o+2]=no.z; } }
    eg.attributes.position.needsUpdate=eg.attributes.normal.needsUpdate=true;
  }
  return {groupe:g, echarpe, animer, etat:r, remettre() { premier=true; }};
}
