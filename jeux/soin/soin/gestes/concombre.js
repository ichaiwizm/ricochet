// Les tranches de concombre : une petite assiette, on en prend une, elle s'écrase sur la peau, rebondit et reste collée.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate } from '../matiere.js';
import { tourne, galet, mets, ROSE } from '../formes.js';

const { sin, cos, PI, min, max, exp, hypot } = Math, V = (x, y, z) => new T.Vector3(x, y, z), Y = V(0, 1, 0);
const R = .225, H = .078, MAX = 4, REPOS = [1.75, 0, 0], OEIL = { x: .385, y: .1 };

// Sous la tranche, la mousse s'écarte, le masque s'aplatit et la peau reste fraîche.
export const passes = { concombre: /* glsl */`float s=1.-smoothstep(uR*.72,uR,d); t.r*=1.-s*uForce; t.g=mix(t.g,min(t.g,.34),s*uForce); t.b=max(t.b,s*.75*uForce);` };

function tranche() {
  const corps = tourne([[1e-5, .004], [.12, .002], [R * .86, .001], [R * .97, .012], [R, H * .5], [R * .975, H * .86], [R * .91, H], [R * .84, H * .955], [.13, H * .9], [.06, H * .87], [1e-5, H * .87]], 72);
  const marque = (g, v) => { g.deleteAttribute('uv'); g.setAttribute('aG', new T.Float32BufferAttribute(new Float32Array(g.attributes.position.count).fill(v), 1)); return g; };
  const p = corps.attributes.position;
  for (let i = 0; i < p.count; i++) { const x = p.getX(i), z = p.getZ(i), a = Math.atan2(z, x), k = 1 + .014 * sin(2 * a + 1) + .008 * sin(5 * a); p.setXYZ(i, x * k, p.getY(i) + .003 * sin(3 * a + 2) * hypot(x, z) / R, z * k); }
  const pieces = [marque(corps, 0)];
  for (let l = 0; l < 3; l++) for (const [da, r, s] of [[-.62, .098, 1], [-.22, .076, .86], [.24, .1, 1.05], [.66, .08, .9]]) {
    const a = l * 2 * PI / 3 + da + .05 * sin(l * 9 + r * 80), g = galet(.0155 * s, .011, .031 * s, 2, 14), q = g.attributes.position;
    for (let i = 0; i < q.count; i++) q.setX(i, q.getX(i) * (1 + .35 * q.getZ(i) / .027));                // graine en goutte, pointe vers le coeur
    pieces.push(marque(g.applyMatrix4(new T.Matrix4().makeRotationY(a).setPosition(r * sin(a), H * .885, r * cos(a))), 1));
  }
  const g = mergeGeometries(pieces), q = g.attributes.position, m = new Float32Array(q.count * 3);
  for (let i = 0; i < q.count; i++) m[i * 3 + 1] = -.55 * (q.getX(i) ** 2 + q.getZ(i) ** 2);              // la même, mollement épousée au visage
  g.morphAttributes.position = [new T.Float32BufferAttribute(m, 3)]; g.morphTargetsRelative = true; return g;
}

// Peau verte, liseré clair, chair pâle et coeur translucide en trois lobes.
function chair() {
  const m = pate('#ffffff', { roughness: .34, clearcoat: .75, clearcoatRoughness: .16, sheen: .25, sheenColor: new T.Color('#e9ffc0'), grain: .35 }), avant = m.onBeforeCompile;
  m.onBeforeCompile = (h, r) => {
    avant(h, r);
    h.vertexShader = h.vertexShader.replace('varying vec3 vP;', 'varying vec3 vP; attribute float aG; varying float vG;').replace('vP = position;', 'vP = position; vG = aG;');
    h.fragmentShader = h.fragmentShader.replace('varying vec3 vP;', 'varying vec3 vP; varying float vG; vec3 gLueur;')
      .replace('#include <color_fragment>', /* glsl */`#include <color_fragment>
        float r=length(vP.xz)/${R}, a=atan(vP.x,vP.z), b=br(vP*26.);
        float lobe=.60+.045*cos(3.*a)+(b-.5)*.04, coeur=1.-smoothstep(lobe-.05,lobe+.03,r);
        float rai=exp(-pow(sin(1.5*a+1.5708)*r*7.,2.))*coeur*smoothstep(.62,.3,r);
        vec3 c=mix(vec3(.63,.80,.40),vec3(.40,.64,.22),smoothstep(.70,.90,r));
        c=mix(c,vec3(.54,.74,.32),coeur); c=mix(c,vec3(.74,.86,.54),max(rai,exp(-pow((r-lobe)*15.,2.))*.6));
        c=mix(c,vec3(.80,.90,.62),1.-smoothstep(.05,.16,r));
        float rayon=br(vec3(a*22.,r*2.,3.)); c*=1.+(rayon-.5)*.10*smoothstep(.55,.8,r);
        float ecorce=smoothstep(.885,.925,r+(b-.5)*.02); c=mix(c,mix(vec3(.045,.23,.045),vec3(.10,.36,.07),br(vec3(a*7.,1.,1.))),ecorce);
        c*=mix(vec3(.88,.93,.80),vec3(1.),ecorce);
        c=mix(c,vec3(.90,.92,.62),vG);
        diffuseColor.rgb*=c; gLueur=c*(1.-ecorce)*mix(.05,.10,coeur);`)
      .replace('#include <emissivemap_fragment>', '#include <emissivemap_fragment>\ntotalEmissiveRadiance+=gLueur*(1.+3.2*smoothstep(.25,-.45,normal.y));');
  };
  m.customProgramCacheKey = () => 'concombre'; return m;
}

export function creer(ctx) {
  const geo = tranche(), mat = chair(), neuve = () => { const m = mets(geo, mat); m.morphTargetInfluences = [0]; return m; };
  // --- l'assiette et sa pile, posées une fois pour toutes sur le comptoir
  const assiette = new T.Group(); assiette.position.set(REPOS[0], -1.8, 1.62); ctx.scene.add(assiette);
  assiette.add(mets(tourne([[.001, 0], [.2, 0], [.235, .012], [.25, .03], [.33, .06], [.385, .088], [.4, .108], [.385, .124], [.35, .116], [.27, .076], [.2, .058], [.001, .055]], 64), pate(ROSE, { roughness: .42, clearcoat: .45 })));
  const pile = [[.02, .07, -.03, .03, .3, .02], [-.04, .15, -.06, .06, 1.7, -.04], [.03, .23, -.12, .5, 2.6, .05], [.15, .285, .03, .98, .8, -.3], [-.16, .275, 0, .9, 2.1, .3]].map(([x, y, z, rx, ry, rz]) => { const m = neuve(); m.position.set(x, y, z); m.quaternion.setFromEuler(new T.Euler(rx, 0, rz)).multiply(new T.Quaternion().setFromAxisAngle(Y, ry)); assiette.add(m); return m; }).reverse();

  // --- celle qu'on tient ; au repos elle s'appuie de face sur la pile
  const g = new T.Group(), main = neuve(), zone = new T.Mesh(new T.BoxGeometry(.8, .5, .7)); zone.position.y = .25; zone.visible = false; g.add(main, zone);
  const repos = V(-.01, .29, .15), qRepos = new T.Quaternion().setFromEuler(new T.Euler(1.02, 0, -.06)); main.position.copy(repos); main.quaternion.copy(qRepos); let grandeur = 1, attente = 0;

  const poses = Array.from({ length: MAX }, () => { const m = neuve(); m.visible = false; ctx.tete.add(m); return { m, etat: 'libre', p: new T.Vector2(), but: new T.Vector2(), tour: 0, s: 0, v: 0, t: 0, cote: 0, couvre: 0, rang: 0, de: V(0, 0, 0), qDe: new T.Quaternion() }; });
  const N = V(0, 0, 1), A = V(0, 0, 0), B = V(0, 0, 0), q1 = new T.Quaternion(), q2 = new T.Quaternion(), q3 = new T.Quaternion(); let active = null, rang = 0;
  const la = s => s.etat === 'colle' || s.etat === 'doigt', pres = (p, r) => { let m = null; for (const s of poses) { const d = la(s) ? hypot(s.p.x - p.x, s.p.y - p.y) : 9; if (d < r) { r = d; m = s; } } return m; };
  const borner = p => { const l = hypot(p.x / .8, (p.y + .08) / (p.y > -.08 ? .68 : .76)); if (l > 1) { p.x /= l; p.y = (p.y + .08) / l - .08; } return p; };
  const couvrir = (s, c) => { if (s.couvre === c) return; if (s.couvre) ctx.regard?.couvrir?.(s.couvre, false); s.couvre = c; if (c) ctx.regard?.couvrir?.(c, true); };

  // Le plan moyen de la peau sous la tranche, puis juste assez de hauteur pour que rien ne la traverse.
  const K = 8, hz = new Float32Array(K);
  function poser(s) {
    const { x, y } = s.p, r = R * .72; let gx = 0, gy = 0, hc = ctx.surface(x, y), h = hc;
    for (let i = 0; i < K; i++) { const a = i / K * 2 * PI, z = ctx.surface(x + r * cos(a), y + r * sin(a)); hz[i] = z; gx += z * cos(a); gy += z * sin(a); h += z; }
    gx *= 2 / (K * r); gy *= 2 / (K * r); const l = hypot(gx, gy), f = min(1, 1.5 / max(l, 1e-4)); N.set(-gx * f, -gy * f, 1).normalize(); h /= K + 1;
    let saut = 0; for (let i = 0; i <= K; i++) { const a = i / K * 2 * PI, o = i === K; saut = max(saut, (o ? hc - h : hz[i] - h - (gx * cos(a) + gy * sin(a)) * r) * N.z + (o ? 0 : .55 * r * r)); }
    const u = ctx.appui.uAppui.value, d = hypot(x - u.x, y - u.y) / u.z, creux = u.w * (-exp(-d * d * 1.6) + .42 * exp(-((d - 1.35) ** 2) * 5));
    const oeil = max(0, 1 - hypot(Math.abs(x) - OEIL.x, y - OEIL.y) / .2);
    s.m.position.set(x, y, h + creux * .2).addScaledVector(N, min(saut, .16) - .012 + .022 * oeil);
    q1.setFromUnitVectors(Y, N); s.m.quaternion.copy(q1).multiply(q2.setFromAxisAngle(Y, s.tour));
    s.m.scale.set(1 + s.s * .3, max(.45, 1 - s.s * .85), 1 + s.s * .3); s.m.morphTargetInfluences[0] = 1 + s.s * 1.5;
  }
  function envoler(s) { couvrir(s, 0); s.etat = 'vol'; s.t = 0; s.de.copy(s.m.position); s.qDe.copy(s.m.quaternion); if (active === s) active = null; }
  function lacher() {
    const s = active; if (!s) return; active = null; s.etat = 'colle'; s.v = -5; s.but.copy(s.p); s.cote = 0; attente = .28; grandeur = 0;
    for (const c of [-1, 1]) if (hypot(s.p.x - c * OEIL.x, s.p.y - OEIL.y) < .27 && !poses.some(o => o !== s && la(o) && o.cote === c)) { s.cote = c; s.but.set(c * OEIL.x, OEIL.y); }
    if (!s.cote) { for (const o of poses) if (o !== s && la(o)) { const x = s.but.x - o.but.x, y = s.but.y - o.but.y, l = hypot(x, y); if (l < .4) s.but.set(o.but.x + (l > .01 ? x / l : 1) * .4, o.but.y + (l > .01 ? y / l : 0) * .4); } borner(s.but); }
    ctx.couches.passer('concombre', s.but, s.but, R * 1.12, 1); ctx.ambiance?.eclats?.(s.m.position, 5);
  }

  return {
    id: 'concombre', g, rayon: .2, incline: [PI / 2, 0, 0], repos: REPOS, haut: .3, appui: .06,
    appuyer(e) {
      if (!e.sur) return; let s = pres(e.p, .2);
      if (!s) { s = poses.find(o => o.etat === 'libre') ?? poses.find(o => o.etat === 'vol'); if (!s) { s = poses.filter(la).sort((a, b) => a.rang - b.rang)[0]; couvrir(s, 0); } s.p.copy(borner(e.p.clone())); s.tour = rang * 2.4; s.s = 0; s.m.visible = true; }
      s.etat = 'doigt'; s.cote = 0; s.rang = ++rang; s.v = 7; active = s; ctx.son.jouer('plop', { x: e.p.x, force: .7, hauteur: .85 + .08 * (rang % 4) });
    },
    glisser(e) { if (active) { active.but.copy(e.p); borner(active.but); } },
    lacher,
    // La main nue touche une tranche : elle se décolle et retourne à l'assiette.
    retirer(p) { const s = pres(p, .23); if (!s) return false; envoler(s); ctx.son.jouer('arrache', { x: p.x, force: .45, hauteur: 1.3 }); return true; },
    vider() { active = null; for (const s of poses) if (la(s)) envoler(s); },
    temps(dt, tenu, e) {
      let dehors = 0;
      for (const s of poses) {
        if (s.etat === 'libre') continue; dehors++;
        if (s.etat === 'vol') {                                    // un petit bond vers nous, puis l'assiette
          s.t = min(1, s.t + dt / .62); const t = s.t, k = t * t * (3 - 2 * t); A.set(REPOS[0], -1.6, 1.62); ctx.tete.worldToLocal(A); B.set(s.de.x * .75 + A.x * .25, s.de.y + .5, 2.1);
          s.m.position.set(0, 0, 0).addScaledVector(s.de, (1 - k) * (1 - k)).addScaledVector(B, 2 * k * (1 - k)).addScaledVector(A, k * k);
          q1.setFromAxisAngle(A.set(1, 0, 0), -5.2 * k); s.m.quaternion.copy(s.qDe).premultiply(q1); const z = .3 * sin(min(1, t * 3) * PI); s.m.scale.set(1 - z * .3, 1 + z, 1 - z * .3); s.m.morphTargetInfluences[0] = 1 - k * 1.6;
          if (t >= 1) { s.etat = 'libre'; s.m.visible = false; dehors--; ctx.son.jouer('pose', { x: 1, force: .5, hauteur: 1.2 }); } continue;
        }
        const doigt = s.etat === 'doigt'; s.p.lerp(s.but, 1 - exp(-dt * (doigt ? 26 : 6)));
        for (let i = 0; i < 2; i++) { s.v += ((doigt ? .36 : 0) - s.s) * 300 * dt * .5 - s.v * min(1, (doigt ? 20 : 6.5) * dt * .5); s.s += s.v * dt * .5; }
        s.s = min(.6, max(-.4, s.s)); if (s.cote && hypot(s.p.x - s.but.x, s.p.y - s.but.y) < .07) couvrir(s, s.cote); else if (s.couvre && hypot(s.p.x - s.couvre * OEIL.x, s.p.y - OEIL.y) > .24) couvrir(s, 0);
        poser(s);
      }
      for (let i = 0; i < pile.length; i++) pile[i].visible = i >= dehors;
      // la tranche tenue suit la peau qu'elle survole
      main.visible = !active; if (attente > 0) attente -= dt; else grandeur += (1 - grandeur) * min(1, dt * 11);
      main.scale.setScalar(max(.001, grandeur)); const k = min(1, dt * (tenu ? 14 : 9));
      if (tenu) { if (e.sur) N.copy(ctx.normaleFace(e.p.x, e.p.y)); else N.set(0, .25, 1).normalize(); N.z += .35; N.normalize(); q3.copy(this.boite.quaternion).invert().multiply(q1.setFromUnitVectors(Y, N)); main.position.lerp(A.set(0, 0, 0), k); main.quaternion.slerp(q3, k); }
      else { main.position.lerp(repos, k); main.quaternion.slerp(qRepos, k); }
    },
  };
}
