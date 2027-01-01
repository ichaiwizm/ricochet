// Le baume à lèvres : un petit pot fuchsia, un pinceau mou, et la bouche devient rose, épaisse et brillante.
import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { pate } from '../matiere.js';
import { tourne, boudin, mets, FUCHSIA, CREME, ORANGE, ROSE } from '../formes.js';

const { sin, cos, PI, min, max, hypot, abs } = Math, REPOS = [-2.24, 0, .26], BOUCHE = { x: 0, y: -.41 }, ROSE_VIF = '#e3206f', PARTS = 5;

// Le pinceau écarte la mousse et laisse un voile brillant.
export const passes = { levres: /* glsl */`float s=1.-smoothstep(uR*.45,uR,d); t.r*=1.-s*uForce; t.b=max(t.b,s*.6*uForce);` };

export function creer(ctx) {
  const baume = new T.MeshPhysicalMaterial({ color: ROSE_VIF, roughness: .2, clearcoat: 1, clearcoatRoughness: .08, sheen: .3, sheenColor: new T.Color('#ff8fc0') });
  // --- le pot, ouvert, avec son baume tourné en vague
  const pot = new T.Group(); pot.position.set(REPOS[0], -1.8, 1.62 + REPOS[2]); ctx.scene.add(pot);
  const vague = tourne([[1e-5, .325], [.018, .318], [.045, .288], [.09, .27], [.14, .25], [.172, .222], [.18, .18]].reverse(), 56), p = vague.attributes.position;
  for (let i = 0; i < p.count; i++) { const x = p.getX(i), z = p.getZ(i), r = hypot(x, z), a = Math.atan2(z, x); p.setY(i, p.getY(i) + .011 * sin(a * 2 + r * 52) * min(1, r * 18) * (r < .165)); } vague.computeVertexNormals();
  pot.add(mets(tourne([[.001, 0], [.2, 0], [.232, .02], [.242, .075], [.236, .125], [.208, .148], [.203, .16], [.222, .172], [.226, .2], [.214, .222], [.194, .222], [.184, .205], [.182, .15], [.001, .14]], 64), pate(FUCHSIA, { roughness: .42, clearcoat: .5 })), mets(vague, baume));

  // --- le pinceau : une touffe en flamme qui plie, une bague orange, un manche crème
  const L = .25, courbe = { uCourbe: { value: new T.Vector3() } }, plie = m => { const avant = m.onBeforeCompile; m.onBeforeCompile = (h, r) => { avant(h, r); Object.assign(h.uniforms, courbe); h.vertexShader = h.vertexShader.replace('#include <common>', '#include <common>\nuniform vec3 uCourbe;').replace('#include <begin_vertex>', `#include <begin_vertex>\n{ float k=clamp(1.-position.y/${L},0.,1.); k*=k; transformed.xz+=uCourbe.xz*k; transformed.y+=length(uCourbe.xz)*k*.45; transformed.xz*=1.+uCourbe.y*k*(1.-k)*4.; }`); }; const cle = m.customProgramCacheKey(); m.customProgramCacheKey = () => cle + 'mou'; return m; };
  const meches = []; for (let r = 0; r < 3; r++) for (let i = 0, n = r ? r * 7 : 1; i < n; i++) { const a = i / n * 2 * PI + r * .4, q = r * .031, m = boudin([[q * .2 * cos(a), r * .012, q * .2 * sin(a)], [q * .95 * cos(a), .09, q * .95 * sin(a)], [q * 1.1 * cos(a), .16, q * 1.1 * sin(a)], [q * .8 * cos(a), L + .03, q * .8 * sin(a)]], t => .0125 + .011 * sin(PI * min(1, t * 1.15 + .1)), { n: 14, m: 8 }); m.deleteAttribute('uv'); meches.push(m); }
  const poils = plie(pate('#ffffff', { roughness: .5, grain: .3, clearcoat: .35 })), geo = mergeGeometries(meches);
  { const q = geo.attributes.position, c = new Float32Array(q.count * 3), a = new T.Color(ROSE_VIF), b = new T.Color('#f6e2c6'), m = new T.Color(); for (let i = 0; i < q.count; i++) { m.copy(a).lerp(b, T.MathUtils.smoothstep(q.getY(i) + .012 * sin(q.getX(i) * 160), .1, .15)); m.toArray(c, i * 3); } geo.setAttribute('color', new T.BufferAttribute(c, 3)); poils.vertexColors = true; }
  const g = new T.Group(), noix = mets(tourne([[.001, -.012], [.02, -.004], [.036, .022], [.041, .055], [.03, .09], [.001, .105]], 28), plie(pate(ROSE_VIF, { roughness: .16, clearcoat: 1, clearcoatRoughness: .08, grain: .2 })));
  g.add(mets(geo, poils), noix, mets(tourne([[.001, .225], [.05, .226], [.066, .24], [.068, .27], [.06, .33], [.045, .345], [.001, .35]], 36), pate(ORANGE, { roughness: .4, clearcoat: .5 })), mets(boudin([[0, .32, 0], [0, .52, .004], [.004, .76, 0], [0, 1, 0]], t => .036 + .026 * sin(PI * Math.pow(t, .75)), { n: 40, m: 26 }), pate(CREME)));

  const parts = new Float32Array(PARTS); let k = 0, vu = 0, fait = false, dans = false, ecrase = 0;
  const peindre = v => ctx.regard?.levres?.(v);
  const loin = q => hypot((q.x - BOUCHE.x) / .23, (q.y - BOUCHE.y) / .14);
  const total = () => { k = 0; for (const x of parts) k += x / PARTS; };
  return {
    id: 'levres', g, rayon: .1, incline: [.8, 0, -.62], repos: [REPOS[0] + .05, .235, REPOS[2] + .04], couche: [-.16, 0, .42], haut: 1, son: 'creme', appui: .028, recul: -.06,
    appuyer(e) { if (e.sur && loin(e.p) < 1) ctx.son.jouer('goutte', { x: e.p.x, force: .35, hauteur: 1.25 }); },
    glisser(e) {
      ctx.couches.passer('levres', e.avant, e.p, .085, min(1, e.dt * 12), e.dir); if (loin(e.p) >= 1) return; dans = true;
      const v = e.dt * (1.6 + min(2, e.vitesse) * 6);              // un appui suffit à commencer, le va-et-vient finit
      for (let i = 0; i < PARTS; i++) { const x = (i / (PARTS - 1) - .5) * .23, d = abs(e.p.x - x); parts[i] = min(1, parts[i] + v * max(0, 1 - d / .13)); } total();
    },
    lacher(e) { if (dans && k > .75) { for (let i = 0; i < PARTS; i++) parts[i] = 1; k = 1; if (!fait) { fait = true; ctx.ambiance?.eclats?.(new T.Vector3(0, -.41, ctx.surface(0, -.41) + .08), 6); } ctx.regard?.reagir?.('levres', e); ctx.son.jouer('eclat', { x: 0, force: .5, hauteur: 1.2 }); } dans = false; },
    vider() { parts.fill(0); k = 0; fait = false; },
    temps(dt, tenu, e) {
      if (e.contact && ctx.enMain === 'eponge' && k > 0 && loin(e.p) < 1.2) { for (let i = 0; i < PARTS; i++) parts[i] = max(0, parts[i] - dt * 2.5); total(); fait = false; }
      if (abs(k - vu) > .002) { vu += (k - vu) * min(1, dt * 9); if (abs(k - vu) <= .002) vu = k; peindre(vu); }
      // la touffe traîne derrière le geste et s'étale quand on appuie
      const c = courbe.uCourbe.value, touche = tenu && e.contact, a = touche ? min(1, e.vitesse * .9) * .09 : 0, f = min(1, dt * 13); ecrase += ((touche ? 1 : 0) - ecrase) * f;
      c.x += (-e.dir.x * a - c.x) * f; c.z += ((touche ? .045 : 0) + e.dir.y * a * .6 - c.z) * f; c.y = ecrase * .3;
    },
  };
}
