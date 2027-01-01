import * as THREE from 'three';
import { commandes } from './commandes.js';

// Même rayon et même hauteur de marche maximale que Promenade.hpp.
// Le visiteur se déplace en mètres dans le plan XZ. Son cap va de +Z vers +X.
// La caméra de Three regarde selon son axe local -Z, sa droite initiale est donc -X.
const RAYON = 0.28, MARCHE = 0.36, YEUX = 1.53;
const ALLURE = 1.65, COURSE = 4.85;
const LIMITE = 1.4, DOUCEUR = Math.PI / 18;
const borne = (x, a, b) => Math.min(b, Math.max(a, x));

/**
 * Caméra sans parent transformé. En secondes réelles, même si les gestes ralentissent.
 * sol(x,z) donne la hauteur du sol ou une valeur non finie pour le vide.
 * bloque(x,z,rayon) inclut la largeur du marcheur lors du contact avec un mur.
 * Les appels de placement et de visée sont explicites, sans suivi automatique.
 */
export function piloter({
  camera, toile, position, cap = 0, site = 0,
  sol, bloque = () => false, action = () => {},
}) {
  const pieds = new THREE.Vector3();
  let vx = 0, vz = 0, vitesse = 0, distance = 0, yeux = 0;
  function arreter() { vx = vz = vitesse = 0; }

  function appliquerVue() {
    camera.position.set(pieds.x, yeux, pieds.z);
    camera.rotation.set(site, Math.PI + cap, 0, 'YXZ');
    camera.updateMatrixWorld();
  }
  function viser(direction, elevation = 0) {
    cap = direction;
    site = borne(elevation, -LIMITE, LIMITE);
    appliquerVue();
  }
  function regarder([x, y, z]) {
    const dx = x - pieds.x, dz = z - pieds.z, dy = y - yeux;
    const plat = Math.hypot(dx, dz);
    if (plat || dy) viser(plat ? Math.atan2(dx, dz) : cap, Math.atan2(dy, plat));
  }
  function tourner(horizontal, vertical) {
    // Une butée progressive dans le seul sens qui rapproche de la limite.
    const reste = LIMITE - Math.sign(vertical) * site;
    viser(cap - horizontal, site + vertical * borne(reste / DOUCEUR, 0.14, 1));
  }

  const entrees = commandes({ toile, action, tourner, arreter });
  function placer([x, y, z], direction = 0, elevation = 0) {
    entrees.relacher();
    pieds.set(x, y, z);
    yeux = y + YEUX;
    distance = 0;
    viser(direction, elevation);
  }
  function franchir(dx, dz) {
    const x = pieds.x + dx, z = pieds.z + dz;
    if (bloque(x, z, RAYON)) return false;
    const y = sol ? sol(x, z) : pieds.y;
    if (!Number.isFinite(y) || Math.abs(y - pieds.y) > MARCHE) return false;
    pieds.set(x, y, z);
    distance += Math.hypot(dx, dz);
    return true;
  }
  // Un pas demandé par une interaction garde les mêmes collisions et la
  // même longueur de foulée que la marche libre. Aucun saut par-dessus un mur.
  function rejoindre(x,z,dt) {
    const dx = x-pieds.x, dz = z-pieds.z, avant = distance;
    const n = Math.max(1,Math.ceil(Math.hypot(dx,dz)/0.042));
    for (let i=0;i<n;++i) {
      if (!franchir(dx/n,dz/n)) { arreter(); appliquerVue(); return false; }
    }
    vitesse = dt > 0 ? (distance-avant)/dt : 0;
    yeux = pieds.y+YEUX;
    appliquerVue();
    return true;
  }
  function pas(dt, avant, droite, allure) {
    // Garder les deux axes en diagonale sans multiplier la vitesse.
    const s = Math.sin(cap), c = Math.cos(cap);
    const v = allure / Math.max(1, Math.hypot(avant, droite));
    const cibleX = (s * avant - c * droite) * v, cibleZ = (c * avant + s * droite) * v;
    // Intégrer la montée en vitesse sur le pas entier, y compris au freinage.
    const reponse = avant || droite ? 13 : 23, a = 1 - Math.exp(-dt * reponse);
    const dx = cibleX * dt + (vx - cibleX) * a / reponse;
    const dz = cibleZ * dt + (vz - cibleZ) * a / reponse;
    vx += (cibleX - vx) * a;
    vz += (cibleZ - vz) * a;
    if (Math.abs(vx) < 1e-5) vx = 0;
    if (Math.abs(vz) < 1e-5) vz = 0;
    if (Math.abs(dx) + Math.abs(dz) < 1e-9) return;
    if (franchir(dx, dz)) return;
    // Au contact, conserver la composante tangentielle et annuler l'élan vers le mur.
    if (Math.abs(dx) > 1e-9 && franchir(dx, 0)) vz = 0;
    else if (Math.abs(dz) > 1e-9 && franchir(0, dz)) vx = 0;
    else arreter();
  }
  function avancer(dt) {
    if (!entrees.actif || !Number.isFinite(dt) || dt <= 0) return;
    dt = Math.min(dt, 0.1);
    const appui = entrees.appui;
    const lacet = appui('ArrowRight') - appui('ArrowLeft');
    const elevation = appui('ArrowUp') - appui('ArrowDown');
    if (lacet || elevation) tourner(lacet * dt * 2.45, elevation * dt * 1.8);
    const avant = appui('KeyW') - appui('KeyS');
    const droite = appui('KeyD') - appui('KeyA');
    const allure = appui('ShiftLeft') || appui('ShiftRight') ? COURSE : ALLURE;
    const debut = distance;
    // Pas de moins de 5 cm même en course, y compris si une image arrive en retard.
    const n = Math.ceil(dt * 120);
    const h = dt / n;
    for (let i = 0; i < n; ++i) {
      pas(h, avant, droite, allure);
      // Seuls les yeux amortissent les marches. Le contact suit leur hauteur exacte.
      yeux += (pieds.y + YEUX - yeux) * (1 - Math.exp(-h * 16));
    }
    vitesse = (distance - debut) / dt;
    appliquerVue();
  }
  placer(position, cap, site);
  return {
    avancer, placer, viser, regarder, rejoindre, suspendre: entrees.suspendre, detruire: entrees.detruire,
    position: pieds,
    get cap() { return cap; },
    get site() { return site; },
    get vitesse() { return vitesse; },
    get distance() { return distance; },
  };
}
