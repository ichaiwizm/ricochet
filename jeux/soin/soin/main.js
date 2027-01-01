// Le soin du visage : on prend un outil sur le comptoir, on le passe sur la peau, rien n'est imposé.
import * as T from 'three';
import { Couches, pate, appui } from './matiere.js';
import { COMMUNES } from './passes.js';
import { installerProgression } from './progression.js';
import { geoVisage, surface, normaleFace, tetePlus, peau } from './visage.js';
import { cheveux } from './cheveux.js';
import { bandeau, pull } from './habits.js';
import { decor } from './decor.js';
import { creerChaton } from './chaton.js';
import { eclairer } from './lumiere.js';
import { creerSon } from './son.js';
import { creerRegard } from './regard.js';
import { creerAmbiance } from './ambiance.js';
import * as gMousse from './gestes/mousse.js'; import * as gEponge from './gestes/eponge.js'; import * as gMasque from './gestes/masque.js'; import * as gLevres from './gestes/levres.js'; import * as gDecolle from './gestes/decolle.js'; import * as gSerum from './gestes/serum.js'; import * as gRouleau from './gestes/rouleau.js'; import * as gConcombre from './gestes/concombre.js';

const GESTES = [gMousse, gEponge, gMasque, gSerum, gRouleau, gConcombre, gLevres, gDecolle];
const app = window.webkit?.messageHandlers?.ricochet, toile = document.getElementById('vue'), Q = new URLSearchParams(location.search), fige = Q.has('fige');
const dire = etat => app?.postMessage({ etat }), COMPTOIR = -1.8, ZC = 1.62;

function demarrer() {
  const rendu = new T.WebGLRenderer({ canvas: toile, antialias: false, powerPreference: 'high-performance', preserveDrawingBuffer: fige });
  const scene = new T.Scene(), cam = new T.PerspectiveCamera(20, 1, .5, 40), lumiere = eclairer(rendu, scene, cam), couches = new Couches(rendu, Object.assign({}, COMMUNES, ...GESTES.map(g => g.passes)), fige ? 512 : 1024);
  const progression = installerProgression(couches);
  const h = { tete: new T.Group(), buste: pull(), cheveux: cheveux(), bandeau: bandeau() }, corps = new T.Group(), groupe = x => x.isObject3D ? x : x.g; corps.add(groupe(h.buste), h.tete); h.tete.add(tetePlus(), groupe(h.cheveux), groupe(h.bandeau)); scene.add(corps);
  const visage = new T.Mesh(geoVisage(false), peau(couches)); visage.customDepthMaterial = gRouleau.ombrePeau(appui); visage.castShadow = visage.receiveShadow = true; h.tete.add(visage);
  const devant = geoVisage(true), ajouter = g => { if (!g.couche) return; const o = new T.Mesh(devant, g.couche(couches)); o.customDepthMaterial = g.couche(couches, true); o.castShadow = o.receiveShadow = true; o.frustumCulled = false; h.tete.add(o); return o; };
  const son = creerSon(), ctx = { scene, cam, rendu, corps, tete: h.tete, heroine: h, couches, surface, normaleFace, appui, son, lumiere, pate, fige };
  ctx.nappes = { mousse: ajouter(gMousse), masque: ajouter(gMasque) };
  const d = ctx.decor = decor(ctx); if (d.loin) scene.add(d.loin); scene.add(d.pres); ctx.chaton = creerChaton(ctx); if (ctx.chaton?.g && !ctx.chaton.g.parent) scene.add(ctx.chaton.g);
  ctx.ambiance = creerAmbiance(ctx); ctx.regard = creerRegard(ctx);
  const outils = GESTES.map(g => g.creer(ctx)).filter(Boolean); ctx.outils = Object.fromEntries(outils.map(o => [o.id, o]));
  const cibles = [];
  for (const o of outils) {
    o.boite = new T.Group(); o.boite.add(o.g); scene.add(o.boite); o.pos = new T.Vector3(...(o.repos ?? [0, 0, 0])).add(new T.Vector3(0, COMPTOIR, ZC)); o.rot = new T.Quaternion().setFromEuler(new T.Euler(...(o.couche ?? [0, 0, 0]))); o.tenu = new T.Quaternion().setFromEuler(new T.Euler(...o.incline));
    o.boite.position.copy(o.pos); o.boite.quaternion.copy(o.rot); o.boite.visible = !o.cachee;
    if (o.cachee) continue; const b = new T.Box3().setFromObject(o.boite), c = new T.Mesh(new T.BoxGeometry(...b.getSize(new T.Vector3()).addScalar(.12).toArray()), new T.MeshBasicMaterial()); b.getCenter(c.position); c.visible = false; c.userData.o = o; scene.add(c); c.updateMatrixWorld(); cibles.push(c);
  }
  const vivants = [h.cheveux, h.bandeau, h.buste, d, ctx.chaton].filter(x => typeof x?.temps === 'function');
  // --- viser : le rayon rencontre le relief du visage, sans parcourir le maillage
  const ray = new T.Raycaster(), souris = new T.Vector2(9, 9), O = new T.Vector3(), D = new T.Vector3(), inv = new T.Matrix4(), q = new T.Quaternion(), but = new T.Vector3(), N = new T.Vector3();
  const e = { p: new T.Vector2(), avant: new T.Vector2(), dir: new T.Vector2(1, 0), vitesse: 0, sur: false, contact: false, dt: 0, monde: new T.Vector3() };
  function viser() {
    ray.setFromCamera(souris, cam); inv.copy(h.tete.matrixWorld).invert(); O.copy(ray.ray.origin).applyMatrix4(inv); D.copy(ray.ray.direction).transformDirection(inv);
    let t = (1 - O.z) / D.z; for (let i = 0; i < 7; i++) { const x = O.x + D.x * t, y = O.y + D.y * t; t = (surface(x, y) - O.z) / D.z * .7 + t * .3; }
    const x = O.x + D.x * t, y = O.y + D.y * t; e.sur = surface(x, y) > .12; if (!e.sur) { t = (.75 - O.z) / D.z; e.p.set(O.x + D.x * t, O.y + D.y * t); } else e.p.set(x, y);
  }
  let main = null, bas = false, temps = 0, pause = false, dernier = 0;
  // Les zones larges se chevauchent : la forme réelle touchée gagne, sinon la zone dont le centre est le plus près du doigt.
  const survol = () => {
    ray.setFromCamera(souris, cam); const zones = ray.intersectObjects(cibles, false).map(t => t.object); if (!zones.length) return null; if (zones.length === 1) return zones[0].userData.o;
    let choix = null, d = Infinity; for (const z of zones) { const o = z.userData.o, t = o.g.parent && o !== main ? ray.intersectObject(o.g, true)[0] : null; if (t && t.distance < d) { d = t.distance; choix = o; } }
    return choix ?? zones.sort((a, b) => ray.ray.distanceSqToPoint(a.position) - ray.ray.distanceSqToPoint(b.position))[0].userData.o;
  };
  const prendre = o => { if (main === o) o = null; main = o ?? null; ctx.enMain = main?.id ?? null; progression.indiquer(ctx.enMain); son.jouer('pose', { x: souris.x }); };
  const viserSouris = ev => { const r = toile.getBoundingClientRect(); souris.set((ev.clientX - r.left) / r.width * 2 - 1, 1 - (ev.clientY - r.top) / r.height * 2); };
  const utile = () => main ?? ctx.outils.main;
  toile.addEventListener('pointerdown', ev => { viserSouris(ev); son.reveiller(); dire('geste'); toile.setPointerCapture(ev.pointerId); const o = survol(); cibles.forEach(c => c.visible = false); viser(); if (o && !e.sur) { if (o === main && o.tremper?.()) return; return prendre(o); } if (h.bandeau.vise?.(e.p)) { h.bandeau.toucher(e.p.x); son.jouer('pate', { x: souris.x, force: .5 }); return; } if (!main && (ctx.chaton?.toucher?.(ray) || ctx.outils.concombre?.retirer?.(e.p))) return; bas = true; e.avant.copy(e.p); if (e.sur) { e.contact = true; utile().appuyer?.(e); ctx.regard.reagir(utile().id, e); } });
  toile.addEventListener('pointermove', viserSouris);
  const lacher = () => {
    if (bas) {
      utile().lacher?.(e);
      if (!main || ['mousse', 'eponge', 'masque'].includes(main.id)) progression.mesurer();
    }
    bas = false;
    e.contact = false;
  }; toile.addEventListener('pointerup', lacher); toile.addEventListener('pointercancel', lacher);
  const cadrer = () => { const w = innerWidth, hh = innerHeight; rendu.setPixelRatio(Math.min(devicePixelRatio, 2)); rendu.setSize(w, hh, false); cam.aspect = w / hh; const besoin = 4.0, larg = 4.3; cam.position.set(0, -.12, Math.max(besoin, larg / cam.aspect) / 2 / Math.tan(cam.fov * Math.PI / 360) + 1); cam.lookAt(0, -.27, 0); cam.updateProjectionMatrix(); }; addEventListener('resize', cadrer); cadrer();

  // La vue s'approche quand on va vers le visage, recule quand on retourne au comptoir, et ne bouge jamais sous un geste en cours.
  const PRES = 1.42, HAUSSE = .085; let vers = 0, pres = 0;
  const approcher = () => { const k = pres * pres * (3 - 2 * pres); cam.zoom = 1 + (PRES - 1) * k; if (k > 0) cam.setViewOffset(innerWidth, innerHeight, 0, -HAUSSE * k * innerHeight, innerWidth, innerHeight); else cam.clearViewOffset(); cam.updateProjectionMatrix(); };
  addEventListener('resize', approcher);
  const suivreVue = dt => { if (bas || fige) return; if (vers ? souris.y < -.74 : e.sur) vers = vers ? 0 : 1; if (pres === vers) return; pres = vers ? Math.min(1, pres + dt / 1.1) : Math.max(0, pres - dt / .8); approcher(); };

  function avancer(dt) {
    temps += dt; e.dt = dt; corps.position.y = .016 * (ctx.regard.respiration?.() ?? 0); const I = ctx.regard.inclinaison?.() ?? { x: 0, y: 0, z: 0 }; h.tete.rotation.set(I.x + .012 * Math.sin(temps * 1.1), I.y + .02 * Math.sin(temps * .7), I.z + .012 * Math.sin(temps * .9)); scene.updateMatrixWorld();
    suivreVue(dt); e.avant.copy(e.p); viser(); const v = e.p.clone().sub(e.avant), l = v.length(); e.vitesse += (l / Math.max(dt, 1e-3) - e.vitesse) * Math.min(1, dt * 14); if (l > .002) e.dir.lerp(v.divideScalar(l), .4).normalize();
    const u = utile(); e.contact = bas && e.sur; if (e.contact) u.glisser?.(e); else if (bas) u.glisserDehors?.(e);
    const a = appui.uAppui.value; if (e.contact) { a.x += (e.p.x - a.x) * Math.min(1, dt * 30); a.y += (e.p.y - a.y) * Math.min(1, dt * 30); a.z = u.rayon * 1.1; } a.w += ((e.contact ? u.appui ?? .05 : 0) - a.w) * Math.min(1, dt * 16);
    if (e.contact && ctx.nappes[main?.id]) ctx.nappes[main.id].visible = true;   // une nappe vide coûte autant qu'une pleine
    son.tenir(e.contact || (bas && u.tient) ? u.son : null, { vitesse: e.vitesse, x: e.p.x });
    for (const o of outils) {
      const tenu = o === u && (main || e.contact);
      if (tenu) { N.copy(normaleFace(e.p.x, e.p.y)); but.set(e.p.x, e.p.y, e.sur ? surface(e.p.x, e.p.y) - a.w * .8 : 1.1).addScaledVector(N, e.contact ? .02 : .22 + (o.recul ?? 0)); h.tete.localToWorld(but); q.copy(o.tenu); } else { but.copy(o.pos); q.copy(o.rot); }
      const k = Math.min(1, dt * (tenu ? 24 : 9)); o.boite.position.lerp(but, k); o.boite.quaternion.slerp(q, k); if (o.cachee) o.boite.visible = tenu; o.temps?.(dt, tenu, e);
    }
    ctx.regard.temps(temps, dt, e); ctx.ambiance.temps(temps, dt, e); lumiere.temps(temps, dt); son.temps(dt); for (const x of vivants) x.temps(temps, dt, e);
  }
  const image = () => lumiere.rendre ? lumiere.rendre(rendu, scene, cam) : rendu.render(scene, cam);
  const boucle = t => { requestAnimationFrame(boucle); if (pause) { dernier = t; return; } avancer(Math.min(.05, (t - dernier) / 1000 || .016)); dernier = t; image(); };
  const cacher = () => Object.values(ctx.nappes).forEach(n => { if (n) n.visible = false; });
  window.__scene = { nuit: b => { lumiere.nuit(b); ctx.ambiance.nuit(b); d.nuit?.(b); son.nuit?.(b); }, recentrer: () => { progression.reinitialiser(); couches.passer('debut', { x: 9, y: 9 }, { x: 9, y: 9 }, .1, 1); outils.forEach(o => o.vider?.()); cacher(); }, pause: b => { pause = b; son.pause(b); },
    // Photos d'établi : jouer('masque', [[x,y],...], lever) dans le repère du visage, puis image().
    jouer(id, pts, lever = true) { main = id === 'main' ? null : ctx.outils[id]; ctx.enMain = main?.id ?? null; progression.indiquer(ctx.enMain); const P = new T.Vector3(), va = p => { P.set(p[0], p[1], surface(p[0], p[1]) || .75); h.tete.localToWorld(P).project(cam); souris.set(P.x, P.y); }; va(pts[0]); viser(); e.avant.copy(e.p); bas = true; e.contact = e.sur; utile().appuyer?.(e); for (let i = 1; i < pts.length; i++) for (let k = 1; k <= 8; k++) { va([0, 1].map(j => pts[i - 1][j] + (pts[i][j] - pts[i - 1][j]) * k / 8)); avancer(.03); } if (lever) lacher(); }, passer(s) { for (let i = 0; i < s * 20; i++) avancer(.05); }, image, pres(k) { pres = k; approcher(); }, ranger() { main = null; souris.set(9, 9); }, ctx };
  avancer(.016); image(); cacher(); if (!fige) requestAnimationFrame(boucle); dire('pret'); window.__pret = true;
}
try { demarrer(); } catch (x) { console.error(x); window.__pret = 'erreur ' + x.stack; dire('erreur'); }
