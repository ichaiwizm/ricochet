// Le rouleau de pierre : il roule sans glisser, se met en travers du geste, et la peau s'écrase sous lui.
import * as T from 'three';
import { pate } from '../matiere.js';
import { boudin, tourne, mets, CANARD } from '../formes.js';

const { sin, cos, PI, abs, exp, max, min, pow, atan2, hypot } = Math;
const R = .215, L = .4, GALBE = 3.2;                           // rayon, demi-longueur et arrondi de la pierre
const FOND = .15, VOL = .4;                                     // enfoncement dans la peau, hauteur de survol
const n1 = v => v.toFixed(4);

// --- La peau sous le rouleau -------------------------------------------------------------------------------
// uCreux : point de contact sur la peau au repos, puis force (1 appuyé, négatif pendant le rebond).
// uCreuxF : profondeur du creux, selon la souplesse de l'endroit touché.
// uCreuxA : axe de la pierre et demi-longueur. uCreuxN : normale de la peau. uCreuxV : vitesse signée vers le manche.
export const uniforms = { uCreux: { value: new T.Vector4(0, 0, 9, 0) }, uCreuxA: { value: new T.Vector4(1, 0, 0, L) }, uCreuxN: { value: new T.Vector3(0, 0, 1) }, uCreuxV: { value: 0 }, uCreuxF: { value: FOND } };
const EMPREINTE = /* glsl */`
uniform vec4 uCreux, uCreuxA; uniform vec3 uCreuxN; uniform float uCreuxV, uCreuxF;
float bordCreux(vec2 l){ vec2 d=abs(l)-vec2(uCreuxA.w-.13,.02); return length(max(d,0.))+min(max(d.x,d.y),0.)-.13; }
float cloche(float x){ return exp(-x*x); }
float souple(vec2 p){                                         // 1 en pleine joue, 0 sur le nez, l'œil, le sourcil, la bouche et le bord
  vec2 q=vec2(abs(p.x),p.y);
  float libre=min(min(smoothstep(.15,.28,length((q-vec2(0.,-.05))*vec2(1.,.8))),smoothstep(.13,.27,length((q-vec2(.385,.12))*vec2(1.,1.25)))),
    min(smoothstep(.1,.24,length((q-vec2(.39,.375))*vec2(.6,1.))),smoothstep(.1,.22,length((q-vec2(0.,-.41))*vec2(1.,1.3)))));
  return libre*(1.-.7*smoothstep(-.1,.16,p.y))*(1.-smoothstep(.66,.92,length((q-vec2(0.,.05))/vec2(1.03,1.08))));
}`;
// Remplace APPUI de matiere.js : le creux rond des autres outils ne change pas, celui du rouleau s'y ajoute.
export const APPUI = /* glsl */`
uniform vec4 uAppui; uniform vec2 uTire; uniform float uNez;${EMPREINTE}
vec3 rouler(vec3 p){
  vec3 q=p-uCreux.xyz, B=cross(uCreuxN,uCreuxA.xyz); float h=dot(q,uCreuxN); vec2 l=vec2(dot(q,uCreuxA.xyz),dot(q,B));
  float pres=(1.-smoothstep(.62,.98,length(l)))*smoothstep(-.8,-.45,h)*souple(p.xy); if(pres<=0.) return p;
  float d=bordCreux(l), cote=clamp(l.y/.18,-1.,1.);
  float u=max(d-.06,0.)/.19, bourrelet=exp(-u*u*u)-.16*cloche((d-.36)/.08);   // un boudin plein, puis le pli qui le détache
  bourrelet*=1.-.2*cote+.5*uCreuxV*cote;                      // la vague passe devant, le sillage se referme derrière
  vec2 o=sign(l)*max(abs(l)-vec2(uCreuxA.w-.13,.02),0.); o/=length(o)+1e-4;
  vec2 m=l+o*.02*cloche((d-.02)/.13);                         // la chair s'écarte
  float x=abs(m.x), y=abs(m.y), r=${n1(R)}*pow(max(0.,1.-pow(min(1.,x/uCreuxA.w),${n1(GALBE)})),${n1(1 / GALBE)});
  float pierre=${n1(R)}-uCreuxF-sqrt(max(0.,r*r-y*y))+5.*(max(0.,y-r)+max(0.,x-uCreuxA.w));
  float a=h+.27*bourrelet, k=max(.03-abs(a-pierre),0.)/.03, z=min(a,pierre)-k*k*.0075;   // elle épouse la pierre sans la traverser
  return p+pres*uCreux.w*(uCreuxA.xyz*(m.x-l.x)+B*(m.y-l.y)+uCreuxN*(z-h));
}
vec3 presser(vec3 p){
  if(p.z<-.2) return p;
  { vec2 q=(p.xy-vec2(0.,-.05))/vec2(.17,.21); float k=uNez*exp(-dot(q,q)*dot(q,q)); p.y+=.05*k; p.x*=1.+.16*k; p.z-=.02*k; }
  if(abs(uCreux.w)>.0005) p=rouler(p);
  vec2 v=p.xy-uAppui.xy; float r=length(v)/uAppui.z, f=exp(-r*r*1.6), b=exp(-(r-1.35)*(r-1.35)*5.);
  p.z+=uAppui.w*(-f+.42*b);
  p.xy+=normalize(v+1e-4)*uAppui.w*.35*b+uTire*exp(-r*r*.7);
  return p;
}
vec3 roulerNormale(vec3 p, vec3 n){                          // la normale du seul rouleau : sans elle le bourrelet ne prend pas la lumière
  if(p.z<-.19||abs(uCreux.w)<.0005) return n;
  const float e=.007; vec3 a=normalize(cross(abs(n.y)<.9?vec3(0,1,0):vec3(1,0,0),n)), b=cross(n,a);
  return normalize(cross(rouler(p+a*e)-rouler(p-a*e),rouler(p+b*e)-rouler(p-b*e)));
}`;
// Dans la matière de la peau : le sang monte dans le bourrelet, le contact se creuse d'ombre.
export const ROUGEUR = EMPREINTE + /* glsl */`
void rougir(inout vec3 c, vec3 p){
  float f=clamp(uCreux.w,0.,1.2); if(f<.001||p.z<-.1) return; f*=souple(p.xy);
  vec3 q=p-uCreux.xyz; vec2 l=vec2(dot(q,uCreuxA.xyz),dot(q,cross(uCreuxN,uCreuxA.xyz))); float d=bordCreux(l);
  c=mix(c,vec3(.90,.17,.13),f*.78*cloche(max(d-.12,0.)/.14));
  c*=mix(vec3(1.),vec3(.80,.55,.50),f*.55*cloche((d-.33)/.055));
  c*=mix(vec3(1.),vec3(.62,.34,.32),f*.75*cloche(max(d+.015,0.)/.05));
}`;
// Ombre portée de la peau déformée, pour visage.customDepthMaterial.
export function ombrePeau(appui) {
  const m = new T.MeshDepthMaterial({ depthPacking: T.RGBADepthPacking });
  m.onBeforeCompile = h => { Object.assign(h.uniforms, appui); h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\n' + APPUI).replace('#include <begin_vertex>', '#include <begin_vertex>\ntransformed=presser(transformed);'); };
  m.customProgramCacheKey = () => 'ombrePeau'; return m;
}

// --- Ce que le passage laisse sur la peau : une bande large comme la pierre, l'éclat poussé et lissé ----------
export const passes = { rouleau: /* glsl */`
  vec2 w=vec2(-uDir.y,uDir.x), z=p-uB; float s=dot(z,uDir), l=dot(z,w), long_=length(uB-uA);
  float bande=(1.-smoothstep(uR*.72,uR,abs(l)+(n-.5)*.07))*smoothstep(-long_-.12,-long_-.03,s)*(1.-smoothstep(.02,.1,s));
  vec2 e=uDir/2.6, c=w/2.6; float m=0., moy=0.;
  for(int i=1;i<6;i++) m=max(m,texture2D(uT,vUv-e*float(i)*.026).b-.012*float(i));
  for(int i=-2;i<3;i++) moy+=texture2D(uT,vUv+c*float(i)*.03).b*.2;
  float but=max(max(mix(t.b,moy,.35),m),min(.3,t.b+.03));
  t.b=mix(t.b,but,bande*.8*uForce); t.g=mix(t.g,min(t.g,.55),bande*.3); t.r*=1.-bande*.12;` };

// --- L'objet ------------------------------------------------------------------------------------------------
// Repère : la pierre touche la peau à l'origine, son axe suit X, la peau regarde vers +Z, le manche part vers +Y.
function pierre() {
  const m = pate(CANARD, { roughness: .3, clearcoat: .85, clearcoatRoughness: .16, sheen: .2, grain: .55 }), avant = m.onBeforeCompile;
  m.onBeforeCompile = (h, r) => { avant(h, r); h.fragmentShader = h.fragmentShader.replace('#include <color_fragment>', /* glsl */`#include <color_fragment>
    { vec3 q=vP*vec3(3.2,4.6,4.6)+3.; vec3 t=vec3(br(q*.9+1.7),br(q*.9+8.3),br(q*.9+4.1))-.5; q+=t*2.6;
      float nuage=br(q*.8)*.65+br(q*1.9)*.35, fil=1.-abs(2.*br(q*vec3(.75,1.2,1.2)+5.)-1.), fin=1.-abs(2.*br(q*1.7+11.)-1.);
      diffuseColor.rgb=mix(diffuseColor.rgb*vec3(.60,.78,.80),diffuseColor.rgb*vec3(1.35,1.15,1.12),smoothstep(.26,.74,nuage));
      diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.36,.70,.66),smoothstep(.72,1.,fil)*.28);
      diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.62,.86,.80),smoothstep(.95,1.,fin)*.22*smoothstep(.4,.7,nuage)); }`); };
  m.customProgramCacheKey = () => 'pierreRouleau'; return m;
}
function fabriquer() {
  const g = new T.Group(), roc = pierre(), rose = pate('#e58f8c', { roughness: .16, clearcoat: 1, clearcoatRoughness: .07, sheen: .5, sheenColor: new T.Color('#ffd2c8'), grain: .3 });
  const prof = []; for (let i = 0; i <= 72; i++) { const a = PI * (i / 72 - .5), s = sin(a), c = max(0, cos(a)), q = 2 / GALBE; prof.push(new T.Vector2(max(.0005, R * pow(c, q)), L * Math.sign(s) * pow(abs(s), q))); }
  const geo = new T.LatheGeometry(prof, 72); geo.rotateZ(-PI / 2);
  const cylindre = new T.Group(); cylindre.position.z = R; cylindre.add(mets(geo, roc)); g.add(cylindre);
  for (const c of [-1, 1]) {
    const bouton = mets(tourne([[.001, -.012], [.05, -.01], [.062, .006], [.05, .024], [.001, .028]], 32), rose); bouton.rotation.z = -c * PI / 2; bouton.position.x = c * (L - .004); cylindre.add(bouton);
    g.add(mets(boudin([[c * (L - .03), 0, R], [c * (L + .05), 0, R], [c * (L + .105), .045, R + .005], [c * (L + .115), .14, R + .02], [c * (L + .07), .25, R + .05], [c * .27, .335, R + .075], [c * .13, .4, R + .09], [c * .05, .48, R + .105], [c * .032, .58, R + .13]], t => .034 - .004 * sin(PI * t), { n: 96, m: 20 }), rose));
  }
  const manche = new T.Group(); manche.position.set(0, .47, R + .095); manche.rotation.x = .28; g.add(manche);
  manche.add(mets(tourne([[.001, 0], [.062, .001], [.086, .016], [.092, .05], [.1, .16], [.118, .34], [.122, .48], [.11, .6], [.094, .655], [.001, .66]], 56), roc));
  manche.add(mets(tourne([[.09, .064], [.106, .068], [.114, .085], [.106, .102], [.09, .106]], 56), rose));
  manche.add(mets(tourne([[.001, .64], [.09, .642], [.104, .665], [.092, .705], [.055, .735], [.001, .745]], 48), rose));
  return { g, cylindre };
}
// Couché en biais sur le comptoir, la pierre au fond, le bout du manche posé vers la joueuse.
function pose() {
  const a = .52, X = new T.Vector3(-cos(a), 0, sin(a)), Y = new T.Vector3(sin(a), 0, cos(a)), m = new T.Matrix4().makeBasis(X, Y, new T.Vector3(0, 1, 0));
  const r = new T.Euler().setFromRotationMatrix(m.multiply(new T.Matrix4().makeRotationX(-.3))); return [r.x, r.y, r.z];
}

// La même souplesse que dans la peau : là où elle ne cède pas, la pierre s'enfonce moins.
const marche = (a, b, x) => { const t = min(1, max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); };
function souple(x, y) {
  const a = abs(x);
  const libre = min(marche(.15, .28, hypot(a, (y + .05) * .8)), marche(.13, .27, hypot(a - .385, (y - .12) * 1.25)), marche(.1, .24, hypot((a - .39) * .6, y - .375)), marche(.1, .22, hypot(a, (y + .41) * 1.3)));
  return libre * (1 - .7 * marche(-.1, .16, y)) * (1 - marche(.66, .92, hypot(a / 1.03, (y - .05) / 1.08)));
}

export function creer(ctx) {
  const { g, cylindre } = fabriquer(), U = ctx.appui, { tete, surface } = ctx;
  for (const k in uniforms) U[k] ??= uniforms[k];
  const PREF = -.9, tour = a => atan2(sin(a), cos(a)), P2 = new T.Vector2(), D2 = new T.Vector2(1, 0);
  const N = new T.Vector3(0, 0, 1), A = new T.Vector3(1, 0, 0), B = new T.Vector3(0, 1, 0), C = new T.Vector3(), avant = new T.Vector3(), v = new T.Vector3(), M = new T.Matrix4(), q = new T.Quaternion(), qt = new T.Quaternion(), qb = new T.Quaternion(), un = new T.Quaternion();
  let angle = PREF, pris = 0, force = 0, elan = 0, lance = 0, haut = VOL, z = 1.1, vif = 0, neuf = true, fond = FOND;
  // Un rouleau large repose sur l'ensemble de ce qu'il couvre, pas sur le seul point visé.
  const lire = (x, y, h0) => max(surface(x, y), h0 - .3);
  function assise(x, y, dt, mou) {
    const h0 = surface(x, y), ax = cos(angle), ay = sin(angle), a = lire(x - ay * .24, y + ax * .24, h0), b = lire(x + ay * .24, y - ax * .24, h0), c = lire(x + ax * .15, y + ay * .15, h0), d = lire(x - ax * .15, y - ay * .15, h0);
    const l = min(1.3, max(-1.3, (b - a) / .48)), t = min(1.3, max(-1.3, (c - d) / .3));
    v.set(-(l * ay + t * ax), -(-l * ax + t * ay), 1).normalize(); N.lerp(v, min(1, dt * 14)).normalize();
    const m = .5 * mou; return h0 * (1 - m) + ((a + b + c + d) / 4 + .03) * m;
  }
  const arrive = e => pris > .7 && hypot(C.x - e.p.x, C.y - e.p.y) < .5;       // la pierre n'écrase rien avant d'être là
  const o = {
    id: 'rouleau', g, cylindre, rayon: L, incline: [0, 0, 0], repos: [.92, 0, -.42], couche: pose(), haut: 1.2, son: 'rouleau', appui: 0, recul: 0,
    glisser(e) {
      if (!arrive(e)) { neuf = true; return; }
      P2.set(C.x, C.y); if (neuf) { D2.copy(P2); neuf = false; }
      const dx = P2.x - D2.x, dy = P2.y - D2.y; if (hypot(dx, dy) < .004) return;
      avantPasse.copy(D2); D2.copy(P2); const s = dx * cos(angle) + dy * sin(angle) < 0 ? -1 : 1; sens.set(s * cos(angle), s * sin(angle));
      ctx.couches.passer('rouleau', avantPasse, P2, L * .98, 1, sens); ctx.outils?.serum?.ecraser?.(P2, L * .8);
    },
    lacher() { neuf = true; },
    vider() { force = elan = 0; U.uCreux.value.w = 0; },
    temps(dt, tenu, e) {
      const touche = tenu && e.contact && arrive(e);
      // La chair est un ressort : elle dépasse un peu, puis se pose.
      for (let i = 0; i < 4; i++) { elan += (((touche ? 1 : 0) - force) * 300 - elan * 15) * dt / 4; force += elan * dt / 4; }
      if (!touche && abs(force) < .002 && abs(elan) < .02) force = elan = 0;
      U.uCreux.value.w = force;
      pris += ((tenu ? 1 : 0) - pris) * min(1, dt * 11); if (!tenu && pris < .002) pris = 0;
      const bt = o.boite; if (!bt) return;
      if (tenu) {
        avant.copy(C); C.copy(bt.position); tete.worldToLocal(C); if (pris < .3) avant.copy(C);
        const vit = hypot(C.x - avant.x, C.y - avant.y) / max(dt, 1e-3);
        if (vit > .06) {                                        // en travers du geste, le manche du côté de la main
          const d = atan2(C.y - avant.y, C.x - avant.x); let c = angle + tour(d - angle); if (abs(tour(c - angle)) > PI / 2) c += PI;
          if (abs(tour(c - PREF)) > 2.1) c += PI;
          angle += tour(c - angle) * min(1, dt * 11 * min(1, vit / .5));
        }
        const sur = e.sur && surface(C.x, C.y) > .12, mou = souple(C.x, C.y), h = assise(C.x, C.y, dt, mou); fond += (FOND * mou - fond) * min(1, dt * 18);
        haut += ((touche ? 0 : VOL * .5) - haut) * min(1, dt * 20); z += ((sur ? h : C.z) - z) * min(1, dt * 30); C.z = z;
        B.set(cos(angle), sin(angle), 0).addScaledVector(N, -(cos(angle) * N.x + sin(angle) * N.y)).normalize(); A.crossVectors(B, N);
        // Sans glisser : l'arc parcouru par la pierre est exactement le chemin fait sur la peau.
        const pas = v.subVectors(C, avant).dot(B); if (touche) { cylindre.rotation.x -= pas / R; lance = -pas / R / max(dt, 1e-3); }
        vif += ((touche ? min(1, max(-1, pas / max(dt, 1e-3) / 1.1)) : 0) - vif) * min(1, dt * 9);
        if (touche) { U.uCreux.value.set(C.x, C.y, C.z, force); U.uCreuxA.value.set(A.x, A.y, A.z, L); U.uCreuxN.value.copy(N); U.uCreuxF.value = fond; }
        q.setFromRotationMatrix(M.makeBasis(A, B, N)); v.copy(C).addScaledVector(N, haut - (touche ? fond * force : 0));
      } else vif += -vif * min(1, dt * 9);
      if (!touche) { lance *= exp(-dt * 2.4); cylindre.rotation.x += lance * dt; }
      U.uCreuxV.value = vif;
      if (!tenu) { const k = exp(-dt * 11); g.position.multiplyScalar(k); g.quaternion.slerp(un, 1 - k); return; }
      tete.localToWorld(v); qb.copy(bt.quaternion).invert(); tete.getWorldQuaternion(qt).multiply(q).premultiply(qb);
      g.quaternion.slerpQuaternions(un, qt, pris); g.position.copy(v).sub(bt.position).applyQuaternion(qb).multiplyScalar(pris);
    },
  };
  const avantPasse = new T.Vector2(), sens = new T.Vector2(1, 0);
  return o;
}
