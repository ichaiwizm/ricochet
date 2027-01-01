// La mousse : un gros pinceau rond l'étale, la pousse, y laisse ses plis. Elle gonfle derrière lui, garde le tour du geste,
// fait une pointe quand il se lève et des boules sur ses bords. Tout le relief vit dans `t.r` : l'éponge n'a qu'à le baisser.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { surface, boudin, tourne, galet, mets, FUCHSIA } from '../formes.js';
import { appui, APPUI, BRUIT, COTE, pate } from '../matiere.js';

const { sin, cos, PI, min, max, exp, hypot, random } = Math, C = COTE.toFixed(1), RAYON = .3, BLANC = '#fffaf4';

// Le tour du visage, les yeux et la bouche restent libres.
const ZONE = /* glsl */`vec2 zq=vec2(abs(p.x),p.y); float zone=(1.-smoothstep(.95,1.04,length(p)))*smoothstep(.95,1.9,length((zq-vec2(.385,.095))/vec2(.15,.095)))*smoothstep(1.,1.5,length((p-vec2(0.,-.405))/vec2(.15,.06)));`;
export const passes = {
  mousse: /* glsl */`${ZONE}
    vec2 D=normalize(uDir+1e-5), mv=uB-uA; float x=d/uR, cote=dot(v,vec2(-D.y,D.x))/uR, devant=dot(v,D)/uR;
    float lobe=br(vec3(p*3.6,3.))*.6+br(vec3(p*6.8,7.))*.4, xx=x+(lobe-.5)*1.25;
    float r=texture2D(uT,vUv-mv*.8*(1.-smoothstep(.35,1.15,x))/${C}).r;
    float pli=.5+.5*cos(cote*6.2+br(vec3(p*1.9,11.))*5.);
    float vise=mix(.5,.98,smoothstep(.15,.85,x))*(.42+.68*pli)*(.62+.8*br(vec3(p*5.6,41.)));
    float dessous=1.-smoothstep(.48,1.06,xx), paquet=mix(.10,1.,smoothstep(.28,.52,br(vec3(p*4.2,23.))));
    r=mix(r,vise,uForce*dessous*(r>.3?1.:paquet));
    r+=uForce*.42*exp(-pow((xx-.98)/.16,2.))*smoothstep(-.1,.8,devant)*smoothstep(1.2,.9,r)*smoothstep(.02,.35,r);
    t.r=clamp(r,0.,zone*1.7);`,
  // Derrière le pinceau, la mousse reprend du volume et s'arrondit.
  mousseGonfle: /* glsl */`${ZONE} float o=1.-smoothstep(uR*.55,uR,d); vec2 h=vec2(.0065/${C},0.);
    float l=.25*(texture2D(uT,vUv+h.xy).r+texture2D(uT,vUv-h.xy).r+texture2D(uT,vUv+h.yx).r+texture2D(uT,vUv-h.yx).r);
    vec2 H=vec2(.055,.039)/${C}; float large=.125*(texture2D(uT,vUv+vec2(H.x,0.)).r+texture2D(uT,vUv-vec2(H.x,0.)).r+texture2D(uT,vUv+vec2(0.,H.x)).r+texture2D(uT,vUv-vec2(0.,H.x)).r+texture2D(uT,vUv+H.yy).r+texture2D(uT,vUv-H.yy).r+texture2D(uT,vUv+vec2(H.y,-H.y)).r+texture2D(uT,vUv+vec2(-H.y,H.y)).r);
    float a=o*min(1.,uForce*30.), r=mix(mix(t.r,l,a*.2),large,a*.018); r*=1.-a*.14*smoothstep(.34,.14,large);   // les pointes trop fines se rentrent
    r*=1.+uForce*o*(1.-smoothstep(.8,1.15,r))*smoothstep(.1,.25,r); t.r=min(r,zone*1.7);`,
  // La pointe que tire le pinceau en se levant, enroulée et couchée dans le sens du geste.
  moussePic: /* glsl */`${ZONE} vec2 q=p-uA; float x=length(q)/uR; q-=uDir*uR*.45*max(0.,1.-x); x=length(q)/uR;
    float spire=.5+.5*cos(atan(q.y,q.x)-x*8.); t.r=min(t.r+uForce*smoothstep(.12,.4,t.r)*(pow(max(0.,1.-x),1.5)*1.1+(spire-.55)*.45*smoothstep(1.,.5,x)*smoothstep(0.,.3,x)),zone*1.7);`,
  // Au repos, seuls les sommets retombent un peu.
  mousseTombe: /* glsl */`t.r-=uForce*max(0.,t.r-.86);`,
};

const LIRE = /* glsl */`uniform sampler2D uC; float bru(vec2 p){ return texture2D(uC,p/${C}+.5).r; }
  float mo(vec2 p){ float x=max(0.,bru(p)-.12); return (.085*sqrt(x/(x+.10))+.185*x)*(.9+.2*br(vec3(p*4.,2.))); }
  float lisse(vec2 p){ const float e=.013; return .28*mo(p)+.18*(mo(p+vec2(e,0.))+mo(p-vec2(e,0.))+mo(p+vec2(0.,e))+mo(p-vec2(0.,e))); }   // au pas du maillage, pour des flancs sans dents`;
export function couche(couches, ombre) {
  const m = ombre ? new T.MeshDepthMaterial({ depthPacking: T.RGBADepthPacking }) : new T.MeshPhysicalMaterial({ color: BLANC, roughness: .6, sheen: .6, sheenRoughness: .5, sheenColor: new T.Color('#ffe6e4'), clearcoat: .1, clearcoatRoughness: .5, emissive: '#ffd9cf', emissiveIntensity: .19 });
  m.onBeforeCompile = h => {
    Object.assign(h.uniforms, appui, { uC: couches.texture });
    h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;' + APPUI + BRUIT + LIRE)
      .replace('#include <begin_vertex>', 'vP=position; vec3 transformed=presser(position+normalize(normal+vec3(0.,0.,.4))*(lisse(position.xy)-.004));');
    h.fragmentShader = h.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vP;\n' + (ombre ? '' : 'uniform mat3 normalMatrix;') + BRUIT + LIRE)
      .replace('#include <clipping_planes_fragment>', '#include <clipping_planes_fragment>\nif(bru(vP.xy)<.13||vP.z<-.05) discard;')
      .replace('#include <color_fragment>', /* glsl */`#include <color_fragment>
        float hm=mo(vP.xy); const float w=.04; float creux=.25*(mo(vP.xy+vec2(w,0.))+mo(vP.xy-vec2(w,0.))+mo(vP.xy+vec2(0.,w))+mo(vP.xy-vec2(0.,w)))-hm;
        diffuseColor.rgb*=mix(vec3(1.),vec3(.83,.69,.70),clamp(creux*16.,0.,1.));
        diffuseColor.rgb*=mix(vec3(.93,.78,.76),vec3(1.),smoothstep(.0,.075,hm));`)
      .replace('#include <normal_fragment_maps>', /* glsl */`{ const float e=.007; vec2 g=vec2(mo(vP.xy+vec2(e,0.))-mo(vP.xy-vec2(e,0.)),mo(vP.xy+vec2(0.,e))-mo(vP.xy-vec2(0.,e)))/(2.*e);
        float l=length(g); g*=min(1.,2.4/max(l,1e-4));
        float ph=hm*720., fin=1.-smoothstep(.9,2.2,fwidth(ph)); g*=1.+.30*cos(ph)*fin*smoothstep(.42,.62,br(vec3(vP.xy*3.1,31.)));
        normal=normalize(normal-normalMatrix*vec3(g,0.)*.92); }`);
  };
  m.customProgramCacheKey = () => 'mousse-plis' + !!ombre;
  return m;
}

// --- Le pinceau : des boudins de pâte crème qui s'évasent, épousent la joue et traînent derrière la main.
const LONG = .4;
function poils(u) {
  const b = []; let s = 5; const h = () => { s = (s * 16807) % 2147483647; return s / 2147483647 - .5; };
  for (const [R, n] of [[0, 1], [.075, 7], [.15, 14], [.22, 21], [.285, 29]]) for (let i = 0; i < n; i++) {
    const a = (i + R * 9 + h() * .22) / n * 2 * PI, c = cos(a), d = sin(a), bas = R * R * .55 + h() * .014, k = 1.1 + h() * .06;
    b.push(boudin([[R * k * c, bas, R * k * d], [R * 1.05 * c, .15, R * 1.05 * d], [R * .97 * c, .29, R * .97 * d], [R * .9 * c, LONG + .02, R * .9 * d]], .0325 + h() * .005, { n: 14, m: 9 }));
  }
  const plier = m => {
    const avant = m.onBeforeCompile; m.onBeforeCompile = x => {
      avant?.call(m, x); Object.assign(x.uniforms, u);
      x.vertexShader = x.vertexShader.replace('#include <common>', '#include <common>\nuniform vec3 uPoil; uniform vec2 uPente;').replace('#include <begin_vertex>', /* glsl */`#include <begin_vertex>
        { float hp=clamp(1.-position.y/${LONG.toFixed(2)},0.,1.), k=pow(hp,1.35); transformed.xz*=1.+uPoil.x*(.42*k+.35*hp*(1.-hp)); transformed.xz+=uPoil.yz*k;
          transformed.y+=k*(clamp(dot(transformed.xz,uPente),-.2,.2)+uPoil.x*.1); }`);
    }; const cle = m.customProgramCacheKey?.() ?? ''; m.customProgramCacheKey = () => cle + 'poils'; return m;
  };
  const o = mets(mergeGeometries(b), plier(pate('#f3dfbd', { grain: .5 }))); o.customDepthMaterial = plier(new T.MeshDepthMaterial({ depthPacking: T.RGBADepthPacking })); o.frustumCulled = false; return o;
}
function noix() {                                             // la mousse portée par le pinceau
  const g = galet(.29, .1, .29, 2.2, 64), p = g.attributes.position;
  for (let i = 0; i < p.count; i++) { const x = p.getX(i), y = p.getY(i), z = p.getZ(i), a = Math.atan2(z, x), r = hypot(x, z) / .29, k = 1 + .1 * sin(a * 5 + 1) * r + .06 * sin(a * 8) * r; p.setXYZ(i, x * k, y * (1 + .3 * sin(a * 3 + r * 6)), z * k); }
  g.computeVertexNormals(); return g;
}

const NB = 26;
export function creer(ctx) {
  const u = { uPoil: { value: new T.Vector3() }, uPente: { value: new T.Vector2() } }, blanc = pate(BLANC, { roughness: .6, grain: .8, sheenColor: new T.Color('#ffe6e4'), emissive: '#ffd9cf', emissiveIntensity: .19 });
  const g = new T.Group(), tete = new T.Group(), charge = mets(noix(), blanc); charge.position.y = .02; charge.scale.setScalar(.001); charge.visible = false;
  tete.add(poils(u), mets(tourne([[.001, .345], [.2, .345], [.285, .37], [.315, .43], [.29, .505], [.2, .565], [.115, .61], [.105, .67], [.15, .75], [.17, .84], [.14, .93], [.06, .975], [.001, .98]], 64), pate('#dc8a83')), mets(new T.TorusGeometry(.112, .03, 16, 48).rotateX(PI / 2).translate(0, .645, 0), pate(FUCHSIA)));
  g.add(tete, charge);

  // Les boules posées au bord des paquets.
  const billes = new T.InstancedMesh(new T.SphereGeometry(1, 28, 20), blanc, NB), B = Array.from({ length: NB }, () => ({ x: 0, y: 0, z: 0, r: 0, s: 0, v: 0, but: 0 })); let suivante = 0, vives = true;
  billes.castShadow = billes.receiveShadow = true; billes.frustumCulled = false; ctx.tete.add(billes);
  const M = new T.Matrix4(), P = new T.Vector3(), S = new T.Vector3(), Q0 = new T.Quaternion(), Q1 = new T.Quaternion(), N = new T.Vector3(0, 0, 1), L = new T.Vector3(), axe = new T.Vector3(0, 0, 1), HAUT = new T.Vector3(0, 1, 0), queue = new T.Vector2(9, 9), fin = new T.Vector2(), sens = new T.Vector2(1, 0);
  const normale = (x, y) => N.set(surface(x - .04, y) - surface(x + .04, y), surface(x, y - .04) - surface(x, y + .04), .08).normalize();
  function bille(e, cote) {
    const l = RAYON * (.92 + random() * .3), x = e.p.x - e.dir.y * l * cote - e.dir.x * .06, y = e.p.y + e.dir.x * l * cote - e.dir.y * .06, r = random() < .4 ? .068 + random() * .026 : .032 + random() * .018;
    if (hypot(x, y) > .9 || surface(x, y) < .25 || hypot((Math.abs(x) - .385) / .2, (y - .1) / .15) < 1 || hypot(x / .2, (y + .41) / .11) < 1 || hypot(x / .16, (y + .03) / .2) < 1) return false;
    for (const b of B) if (b.but && hypot(b.x - x, b.y - y) < b.r + r + .03) return false;
    const b = B[suivante]; suivante = (suivante + 1) % NB; normale(x, y); b.x = x + N.x * r * .8; b.y = y + N.y * r * .8; b.z = surface(x, y) + N.z * r * .8; b.r = r; b.s = 0; b.v = 5; b.but = 1; return vives = true;
  }

  let ecrase = 0, vE = 0, tx = 0, ty = 0, vx = 0, vy = 0, plein = 0, vF = 0, chemin = 0, chemin2 = .2, cote = 1, depuis = 99, pic = 0, tic = 0;
  const o = {
    g, id: 'mousse', rayon: .27, incline: [1.6, 0, -.62], repos: [-1.72, 0, 0], haut: 1, son: 'mousse', appui: .05,
    appuyer(e) { queue.copy(e.p); vE += 5; depuis = 0; ctx.ambiance.bulles(P.set(e.p.x, e.p.y, surface(e.p.x, e.p.y) + .15), 2); },
    glisser(e) {
      const v = min(1, e.vitesse * .6), l = hypot(e.p.x - e.avant.x, e.p.y - e.avant.y);
      ctx.couches.passer('mousse', e.avant, e.p, RAYON, 1 - exp(-e.dt * (5 + 17 * v)), e.dir);
      depuis = 0; fin.copy(e.p); sens.copy(e.dir); chemin += l; chemin2 += l;
      if (chemin > .2 && (bille(e, cote) || bille(e, -cote))) { chemin = random() * -.14; cote = -cote; }
      if (chemin2 > .55) { chemin2 = random() * -.2; ctx.ambiance.bulles(P.set(e.p.x, e.p.y, surface(e.p.x, e.p.y) + .2), 1 + (random() < .3)); }
    },
    lacher(e) { if (depuis > .1) return; pic = .2; vE -= 4; ctx.son.jouer('plop', { x: fin.x * .4, force: .2, hauteur: 1.25 }); ctx.ambiance.bulles(P.set(fin.x, fin.y, surface(fin.x, fin.y) + .2), 2); },
    vider() { for (const b of B) b.but = b.s = b.v = 0; vives = true; depuis = 99; pic = 0; },
    temps(dt, tenu, e) {
      const touche = tenu && e.contact, v = min(1, e.vitesse * .5);
      // le ressort des poils
      vE += ((touche ? .72 + .28 * v : tenu ? 0 : .16) - ecrase) * 230 * dt; vE *= exp(-dt * 15); ecrase = max(-.25, min(1.3, ecrase + vE * dt)); tete.position.y = -.1 * ecrase;
      const bx = touche ? -e.dir.x * .15 * v : 0, by = touche ? -e.dir.y * .15 * v : 0; vx += (bx - tx) * 200 * dt; vy += (by - ty) * 200 * dt; vx *= exp(-dt * 13); vy *= exp(-dt * 13); tx += vx * dt; ty += vy * dt;
      vF += ((tenu ? touche ? .8 : 1 : 0) - plein) * 120 * dt; vF *= exp(-dt * 13); plein += vF * dt; charge.visible = plein > .02; if (charge.visible) charge.scale.set(plein, plein * (1 - .4 * max(0, ecrase)), plein);
      if (tenu) {                                             // le manche suit la joue et s'ouvre vers la main, à droite
        normale(max(-.8, min(.8, e.p.x)), max(-.8, min(.9, e.p.y))); L.set(.62, -.3, .3).addScaledVector(N, .72); if (touche) { L.x += e.dir.x * .12 * v; L.y += e.dir.y * .12 * v; } L.normalize();
        axe.lerp(L, min(1, dt * 9)).normalize(); o.tenu?.setFromUnitVectors(HAUT, axe);
      }
      if (o.boite) {
        Q1.copy(o.boite.quaternion).invert(); L.set(tx, ty, 0).applyQuaternion(Q1); u.uPoil.value.set(ecrase, L.x, L.z);
        if (tenu) L.copy(N).applyQuaternion(Q1); else L.set(0, 1, 0); const k = min(1, dt * 14), n = max(.4, L.y), a = u.uPente.value; a.x += (-L.x / n * (touche ? 1 : .25) - a.x) * k; a.y += (-L.z / n * (touche ? 1 : .25) - a.y) * k;
        charge.quaternion.setFromUnitVectors(HAUT, L.normalize());
      }
      // la mousse vit encore un peu après le passage
      depuis += dt; tic += dt;
      if (pic > 0) { const a = min(dt, pic); pic -= a; ctx.couches.passer('moussePic', fin, fin, .17, a / .2 * .75, sens); }
      if (depuis < 1.6) { queue.lerp(fin, min(1, dt * 3.5)); if (tic > .03) { ctx.couches.passer('mousseGonfle', queue, touche ? queue : fin, touche ? .36 : .48, min(tic, .06) * (touche ? .9 : .7) * (1 - depuis / 1.6)); tic = 0; } }
      else if (depuis < 14 && tic > .1) { ctx.couches.passer('mousseTombe', fin, fin, 1, min(tic, .15) * .12); tic = 0; }
      // les boules naissent d'un rebond, un outil qui passe les emporte
      if (e.contact) { const r = tenu ? .2 : ctx.enMain === 'eponge' ? .36 : ctx.enMain === 'masque' ? .27 : 0; if (r) for (const b of B) if (b.but && hypot(b.x - e.p.x, b.y - e.p.y) < r) { b.but = 0; vives = true; } }
      if (vives) {
        vives = false; for (let i = 0; i < NB; i++) { const b = B[i]; b.v += (b.but - b.s) * 260 * dt; b.v *= exp(-dt * 14); b.s = max(0, b.s + b.v * dt); if (Math.abs(b.v) > .01 || Math.abs(b.but - b.s) > .002) vives = true; else b.s = b.but; const s = b.r * b.s; M.compose(P.set(b.x, b.y, b.z), Q0, S.set(s, s, s)); billes.setMatrixAt(i, M); }
        billes.instanceMatrix.needsUpdate = true;
      }
    },
  };
  return o;
}
