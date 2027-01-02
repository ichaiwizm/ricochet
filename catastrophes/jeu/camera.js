/* Le regard se déplace dans le plan de la ville, à hauteur des toits ou depuis le ciel.
   Deux doigts ou le bouton droit tournent, pincer ou la molette rapproche de ce qu'on pointe.
   La main passe toujours devant : un geste coupe tout mouvement qui va seul. */
import * as THREE from 'three';
import { cranDeZoom } from './choix.js';

const borne = (x, a, b) => Math.min(b, Math.max(a, x));
const doux = t => t * t * t * (t * (t * 6 - 15) + 10);
const RAD = Math.PI / 180;
export const REGLAGES = {
  champ: [16, 70], haut: [14, 105], hautDepart: 66,
  tangage: [-60 * RAD, 40 * RAD], plongee: [-84 * RAD, -14 * RAD], plongeeDepart: -40 * RAD,
  vol: 1.5, tourner: 0.0026, recul: 0.6, centre: [2, 0, -8], bords: [-60, 60, -75, 45],
};

export function camera({ camera: oeil, dom, bus, monde, ville = {}, reglages = {} }) {
  const R = { ...REGLAGES, ...reglages }, { oeil: debout, regard, champ: champDepart } = ville.toit, toit = new THREE.Vector3(...debout);   // le cadrage de départ ne vit que dans ville/plan.js
  const sol = (x, z) => ville.hauteur?.(x, z) ?? 0;
  const versRegard = p => { const x = p[0] - toit.x, y = p[1] - toit.y, z = p[2] - toit.z; return [Math.atan2(x, -z), Math.atan2(y, Math.hypot(x, z))]; };
  let [cap, tangage] = versRegard(regard), plongee = R.plongeeDepart, champ = champDepart, distance = R.hautDepart;
  const centre = new THREE.Vector3(...R.centre), ecran = new THREE.Vector3();
  let vol = 0, volVers = 0, trop = 0, recul = matchMedia('(prefers-reduced-motion: reduce)').matches ? 0 : R.recul, gestes = 0;
  let suit = null;                                                    // regard amené vers un point, coupé par le premier geste
  const choc = { x: 0, v: 0, a: 0, va: 0 }, tremble = { force: 0, vers: 0 };
  const pointeur = { x: 0, y: 0 }, touches = new Set();
  const rapprocher = new Set(), eloigner = new Set();
  const devant = new THREE.Vector3(), ici = new THREE.Vector3(), enHaut = new THREE.Vector3(), vise = new THREE.Vector3(), rayon = new THREE.Vector3();
  const direction = (s, c, p) => s.set(Math.sin(c) * Math.cos(p), Math.sin(p), -Math.cos(c) * Math.cos(p));

  const geste = () => { suit = null; gestes++; };
  let survol = false, sonde, depart = null;
  function deplacer(dt) {
    const appui = (...codes) => Number(codes.some(c => touches.has(c)));
    const avant = appui('KeyW') - appui('KeyS');
    const droite = appui('KeyD') - appui('KeyA');
    const norme = Math.hypot(avant, droite);
    if (!norme) return;
    geste();
    const vitesse = volVers ? Math.max(12, distance * 0.62) : 14;
    const pas = dt * vitesse * (appui('ShiftLeft', 'ShiftRight') ? 2 : 1) / norme;
    const dx = (Math.sin(cap) * avant + Math.cos(cap) * droite) * pas;
    const dz = (Math.sin(cap) * droite - Math.cos(cap) * avant) * pas;
    const p = volVers ? centre : toit;
    p.x = borne(p.x + dx, R.bords[0], R.bords[1]);
    p.z = borne(p.z + dz, R.bords[2], R.bords[3]);
    if (!volVers) survol = true;
  }
  // Monter au-dessus des bâtiments encore debout, puis redescendre en douceur.
  function hauteurLibre(dt) {
    if (!survol || volVers) return;
    let h = Math.max(debout[1], sol(toit.x, toit.z) + 6);
    if (monde?.w) {
      sonde ??= new monde.RAPIER.Ray({ x: 0, y: 54, z: 0 }, { x: 0, y: -1, z: 0 });
      sonde.origin.x = toit.x; sonde.origin.z = toit.z;
      const r = monde.w.castRay(sonde, 56, true);
      if (r) h = Math.max(h, sonde.origin.y - r.timeOfImpact + 2.4);
    }
    toit.y = Math.max(h - 1.8, toit.y + (h - toit.y) * (1 - Math.exp(-dt * (h > toit.y ? 12 : 4))));
  }
  function tourner(dx, dy) {
    geste();
    const k = R.tourner * (volVers ? 1 : champ / champDepart);        // de près, la main devient plus fine
    cap += dx * k;
    if (volVers) plongee = borne(plongee - dy * k, ...R.plongee); else tangage = borne(tangage - dy * k, ...R.tangage);
  }
  function zoomer(f) {                                                // f > 1 rapproche
    geste();
    if (volVers) {
      const d = borne(distance / f, ...R.haut), g = 1 - d / distance;
      if (g > 0) {                                                    // vers ce qu'on pointe
        rayon.set(pointeur.x, pointeur.y, 0.5).unproject(oeil).sub(oeil.position).normalize();
        if (rayon.y < -0.05) { const t = (oeil.position.y - centre.y) / -rayon.y; centre.x += (oeil.position.x + rayon.x * t - centre.x) * g; centre.z += (oeil.position.z + rayon.z * t - centre.z) * g; }
      } else { const r = Math.min(1, -g * 0.7); centre.x += (R.centre[0] - centre.x) * r; centre.z += (R.centre[2] - centre.z) * r; }
      centre.x = borne(centre.x, R.bords[0], R.bords[1]); centre.z = borne(centre.z, R.bords[2], R.bords[3]);
      distance = d; return;
    }
    const c = borne(champ / f, ...R.champ), t = a => Math.tan(a * RAD / 2), ecart = (n, k) => Math.atan(n * k * t(champ)) - Math.atan(n * k * t(c));
    cap += ecart(pointeur.x, oeil.aspect); tangage = borne(tangage + ecart(pointeur.y, 1), ...R.tangage);
    trop = f < 1 && c >= R.champ[1] - 0.01 ? trop - Math.log(f) : 0;   // on pousse encore contre la butée : on s'envole
    champ = c; if (trop > 0.22) monter();
  }
  function monter() { if (volVers) return; volVers = 1; trop = 0; distance = R.hautDepart; plongee = R.plongeeDepart; centre.set(...R.centre); bus?.dire('camera', { place: 'ciel' }); }
  function descendre() { if (!volVers) return; volVers = 0; champ = champDepart; tangage = versRegard(depart?.vers ?? regard)[1]; bus?.dire('camera', { place: 'toit' }); }
  const changer = () => volVers ? descendre() : monter();

  const ferme = [], sur = (c, n, f, o) => { c.addEventListener(n, f, o); ferme.push(() => c.removeEventListener(n, f, o)); };
  let actif = true, echelle = 1, rotation = null;
  function relacher() {
    touches.clear(); rapprocher.clear(); eloigner.clear();
    if (rotation && dom.hasPointerCapture?.(rotation.id)) dom.releasePointerCapture(rotation.id);
    rotation = null;
  }
  sur(dom, 'pointerdown', e => {
    if (!actif || e.button !== 2) return;
    e.preventDefault();
    rotation = { id: e.pointerId, x: e.clientX, y: e.clientY };
    dom.setPointerCapture?.(e.pointerId);
  });
  sur(dom, 'pointermove', e => {
    if (!actif || e.pointerId !== rotation?.id) return;
    tourner(e.clientX - rotation.x, e.clientY - rotation.y);
    rotation.x = e.clientX; rotation.y = e.clientY;
  });
  for (const nom of ['pointerup', 'pointercancel', 'lostpointercapture'])
    sur(dom, nom, e => { if (e.pointerId === rotation?.id) rotation = null; });
  sur(dom, 'pointermove', e => { const r = dom.getBoundingClientRect(); pointeur.x = (e.clientX - r.left) / r.width * 2 - 1; pointeur.y = 1 - (e.clientY - r.top) / r.height * 2; });
  sur(window, 'wheel', e => {
    e.preventDefault(); if (!actif) return;
    const k = e.deltaMode === 1 ? 16 : e.deltaMode === 2 ? 120 : 1;
    const molette = window.ricochetEntrees?.molette(e) ?? (e.deltaMode !== 0 || !e.deltaX && Math.abs(e.deltaY) >= 80);
    if (e.ctrlKey) zoomer(Math.exp(-borne(e.deltaY * k, -40, 40) * 0.012));
    else if (molette) zoomer(Math.exp(-borne(e.deltaY * k, -160, 160) * 0.0025));
    else tourner(borne(e.deltaX * k, -160, 160), borne(e.deltaY * k, -160, 160));
  }, { passive: false });
  // Pincer, dans WebKit, arrive par ses propres événements.
  sur(window, 'gesturestart', e => { e.preventDefault(); echelle = e.scale || 1; }, { passive: false });
  sur(window, 'gesturechange', e => { e.preventDefault(); if (actif && e.scale > 0) { zoomer(e.scale / echelle); echelle = e.scale; } }, { passive: false });
  sur(window, 'gestureend', e => e.preventDefault(), { passive: false });
  function code(e) {
    // Une lettre ne remplace la position physique que si celle-ci manque.
    if (e.code && e.code !== 'Unidentified') return e.code;
    if (!/^[a-z]$/i.test(e.key)) return e.key;
    const lettre = e.key.toUpperCase();
    return 'Key' + (lettre === 'Z' ? 'W' : lettre === 'Q' ? 'A' : lettre);
  }
  sur(window, 'keydown', e => {
    if (!actif || e.metaKey || e.ctrlKey || e.altKey || e.isComposing || e.target?.closest?.('input, textarea, select, [contenteditable]')) return;
    const c = code(e), cran = cranDeZoom(e);
    if (cran) {
      if (!e.repeat) (cran > 0 ? rapprocher : eloigner).add(e.code);
      e.preventDefault();
    } else if (/^(Arrow(Up|Down|Left|Right)|Key[WASD]|Shift(Left|Right))$/.test(c)) {
      if (!e.repeat) touches.add(c);
      if (!c.startsWith('Shift')) e.preventDefault();
    } else if (!e.repeat && c === 'KeyT') changer();
    else if (!e.repeat && c === 'KeyC') revenir();
  });
  sur(window, 'keyup', e => {
    // Maj peut avoir changé la lettre ou le signe depuis l’appui.
    touches.delete(code(e)); rapprocher.delete(e.code); eloigner.delete(e.code);
  });
  for (const nom of ['blur', 'ricochet-pause', 'ricochet-clavier']) sur(window, nom, relacher);
  function revenir() {
    relacher(); survol = !!depart; toit.set(...debout);
    if (depart) { toit.x = depart.x; toit.z = depart.z; }
    descendre();
    champ = champDepart; [cap, tangage] = versRegard(depart?.vers ?? regard); geste();
  }

  if (bus) ferme.push(
    bus.sur('impact', ({ p, energie = 10 }) => {
      if (!p || !recul) return;
      const d2 = (p[0] - ici.x) ** 2 + (p[1] - ici.y) ** 2 + (p[2] - ici.z) ** 2, f = recul * Math.min(1, energie / 70) / (1 + d2 / 1600);
      choc.v = Math.min(18, choc.v + 18 * f); choc.va = Math.min(0.75, choc.va + 1.3 * f);          // au plus un degré environ
    }),
    bus.sur('fleau', ({ id, phase }) => { if (id === 'seisme') tremble.vers = phase === 'debut' ? 1 : 0; }),
    bus.sur('remise', () => { tremble.vers = 0; }));

  function avancer(dt, t = 0) {
    dt = Math.min(dt, 0.05);
    if (actif && (touches.size || rapprocher.size || eloigner.size)) {
      const x = Number(touches.has('ArrowRight')) - Number(touches.has('ArrowLeft'));
      const y = Number(touches.has('ArrowDown')) - Number(touches.has('ArrowUp'));
      if (x || y) tourner(x * 620 * dt, y * 620 * dt);
      const zoom = Number(rapprocher.size > 0) - Number(eloigner.size > 0);
      if (zoom) zoomer(Math.exp(zoom * dt * 1.65));
      deplacer(dt);
    }
    hauteurLibre(dt);
    if (suit) { const k = 1 - Math.exp(-dt * 4); cap += suit[0] * k; tangage += suit[1] * k; suit[0] *= 1 - k; suit[1] *= 1 - k; if (Math.abs(suit[0]) + Math.abs(suit[1]) < 0.002) suit = null; }
    vol = borne(vol + Math.sign(volVers - vol) * dt / R.vol, 0, 1);
    const e = doux(vol), penche = tangage + (plongee - tangage) * e;
    centre.y += (sol(centre.x, centre.z) - centre.y) * Math.min(1, dt * 6);
    direction(devant, cap, plongee); enHaut.copy(centre).addScaledVector(devant, -distance);
    enHaut.y = Math.max(enHaut.y, sol(enHaut.x, enHaut.z) + 4);
    ici.lerpVectors(toit, enHaut, e);
    for (let n = 0, h = dt / 3; n < 3; n++) { choc.v += (-260 * choc.x - 26 * choc.v) * h; choc.x += choc.v * h; choc.va += (-260 * choc.a - 26 * choc.va) * h; choc.a += choc.va * h; }
    tremble.force += (tremble.vers - tremble.force) * Math.min(1, dt * 3);
    const s = tremble.force * recul * 0.011;
    direction(devant, cap + s * Math.sin(t * 23.1) * 0.7, penche + choc.a + s * Math.sin(t * 29.7 + 1) * Math.cos(t * 7.3));
    oeil.position.copy(ici).addScaledVector(devant, -choc.x);
    oeil.up.set(0, 1, 0); oeil.lookAt(vise.copy(oeil.position).add(devant)); if (s > 1e-5) oeil.rotateZ(s * Math.sin(t * 17.3));
    const f = champ + (44 - champ) * e; if (Math.abs(f - oeil.fov) > 1e-3) { oeil.fov = f; oeil.updateProjectionMatrix(); }
    oeil.updateMatrixWorld();
  }
  avancer(0);
  return {
    avancer, monter, descendre, changer, tourner, zoomer, pointeur,
    /** Coordonnées dans le cadre visible, indépendantes de la densité de dessin. */
    projeter(x, y, z) {
      ecran.set(x, y, z).project(oeil);
      if (!(Math.abs(ecran.x) <= 1 && Math.abs(ecran.y) <= 1 && Math.abs(ecran.z) <= 1)) return null;
      return [(1 + ecran.x) / 2, (1 - ecran.y) / 2];
    },
    /** Tourne doucement la tête vers un point, depuis le toit. */
    regarder(p) { if (volVers) return; const [c, a] = versRegard(p), d = ((c - cap + Math.PI) % (2 * Math.PI) + 2 * Math.PI) % (2 * Math.PI) - Math.PI; suit = [d, borne(a, ...R.tangage) - tangage]; champ = champDepart; },
    revenir,
    /** Change le point de départ : [x, z] et ce qu'on y regarde. Sans argument, c'est le toit. `revenir` y ramène. Dit si on quitte un départ propre à un défi. */
    partir(ou, vers) {
      const avant = depart;
      depart = ou ? { x: borne(ou[0], R.bords[0], R.bords[1]), z: borne(ou[1], R.bords[2], R.bords[3]), vers: vers ?? regard } : null;
      return !!avant;
    },
    recul(x) { if (x !== undefined) recul = borne(x, 0, 1); return recul; },
    actif(x) { actif = x; if (!x) relacher(); },
    get surLeToit() { return !volVers; }, get gestes() { return gestes; },
    fermer() { relacher(); for (const f of ferme) f(); },
  };
}
