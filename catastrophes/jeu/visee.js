/* Le doigt sur la ville. Un cercle de papier découpé dit où ça frappera et sur quelle largeur.
   Trois gestes, selon `fleau.geste` : 'charge' (clic, ou tenir pour plus fort), 'guide' (part à l'appui, suit le doigt), 'trace' (d'un bout à l'autre).
   Force de 0 à 1. */
import * as THREE from 'three';
import { COULEURS, hasard } from '../socle/commun.js';
import { choix } from './choix.js';

const TEINTES = { meteore: COULEURS.orange, averse: COULEURS.corail, tornade: COULEURS.violet, seisme: COULEURS.rouge, foudre: COULEURS.jaune, vague: COULEURS.bleu };
const BREF = 0.18, PLEIN = 1.3, FAIBLE = 0.3, LOIN = 260;
export const force = tenu => tenu < BREF ? FAIBLE : Math.min(1, FAIBLE + (1 - FAIBLE) * (tenu - BREF) / PLEIN);
/** Rayon montré, en mètres. Au-delà de 14 il se resserre : la vague couvre toute la rive, son cercle doit rester dans l'image. L'averse, `large`, montre son vrai rayon. */
export const porteeDe = (f, x) => { const r = f?.portee?.(x) ?? 3 + 8 * x; return r > 14 && !f?.large ? 14 + (r - 14) * 0.3 : r; };

/** Contour rond taillé aux ciseaux : des facettes inégales, jamais un cercle parfait. */
function rond(r, n, ecart, h, S = THREE.Shape) {
  const pts = []; for (let i = 0; i < n; i++) { const a = (i + h.entre(-0.22, 0.22)) / n * Math.PI * 2, q = r * (1 + h.entre(-ecart, ecart)); pts.push(new THREE.Vector2(Math.cos(a) * q, Math.sin(a) * q)); }
  return new S(pts);
}
const feuille = (forme, e) => new THREE.ExtrudeGeometry(forme, { depth: e, bevelEnabled: false });
function anneau(dehors, dedans, n, h, e) { const f = rond(dehors, n, 0.022, h); f.holes.push(rond(dedans, n - 3, 0.025, h, THREE.Path)); return feuille(f, e); }

/** Une feuille visible, et la même en transparence là où un immeuble la cache. */
function papier(groupe, geometrie, couleur, ordre, opacite = 1) {
  const m = new THREE.MeshStandardMaterial({ color: couleur, roughness: 1, emissive: couleur, emissiveIntensity: 0.22, transparent: true, opacity: opacite, depthWrite: false, side: THREE.DoubleSide, polygonOffset: true, polygonOffsetFactor: -4, polygonOffsetUnits: -4 });
  const c = m.clone(); c.opacity = opacite * 0.28; c.depthFunc = THREE.GreaterDepth; c.polygonOffset = false;
  const a = new THREE.Mesh(geometrie, m), b = new THREE.Mesh(geometrie, c); a.renderOrder = ordre + 10; b.renderOrder = ordre;
  const g = new THREE.Group(); g.add(a, b); g.teindre = x => { for (const k of [m, c]) { k.color.set(x); k.emissive.set(x); } }; groupe.add(g); return g;
}

export function visee({ scene, camera, bus, monde, ville = {}, dom, fleaux: presents = [], regles, viser }) {
  const fleaux = choix(presents);
  const h = hasard(77), cible = new THREE.Group(), dessin = new THREE.Group(); cible.add(dessin); cible.visible = false; scene.add(cible);
  // Cercle crème à l'extérieur, filet de couleur, quatre languettes vers le centre, pastille au milieu.
  papier(dessin, anneau(1, 0.86, 30, h, 0.018), COULEURS.blanc, 900).position.z = 0.01;
  const filet = papier(dessin, anneau(0.93, 0.81, 26, h, 0.018), COULEURS.orange, 901); filet.position.z = 0.028;
  const languette = feuille(new THREE.Shape([[-0.075, 0], [0.085, 0.01], [0.015, -0.24]].map(p => new THREE.Vector2(...p))), 0.018), languettes = [];
  for (let i = 0; i < 4; i++) { const a = i * Math.PI / 2 + h.entre(-0.06, 0.06), l = papier(dessin, languette, COULEURS.blanc, 902); l.rotation.z = a - Math.PI / 2; l.position.set(Math.cos(a) * 0.83, Math.sin(a) * 0.83, 0.03); languettes.push(l); }
  const charge = papier(dessin, feuille(rond(0.8, 22, 0.03, h), 0.01), COULEURS.orange, 898, 0.5);
  const pastille = papier(dessin, feuille(rond(0.07, 9, 0.08, h), 0.02), COULEURS.blanc, 903); pastille.position.z = 0.03;
  // La faille : un zigzag long d'un mètre, étiré entre les deux bouts.
  const haut = [], bas = []; for (let i = 0; i <= 14; i++) { const y = i % 2 ? 0.5 : -0.5, l = i && i < 14 ? 0.55 : 0.06; haut.push([i / 14, y * h.entre(0.5, 1) + l]); bas.unshift([i / 14, y * h.entre(0.5, 1) - l]); }
  const ligne = new THREE.Group(); ligne.visible = false; scene.add(ligne);
  papier(ligne, feuille(new THREE.Shape([...haut, ...bas].map(p => new THREE.Vector2(...p))), 0.05), COULEURS.rouge, 904);
  // Repères laissés au sol jusqu'à l'impact : on voit où ça va tomber pendant que ça tombe.
  const reperes = Array.from({ length: 5 }, () => { const g = new THREE.Group(); papier(g, anneau(1, 0.9, 28, h, 0.018), COULEURS.blanc, 890); papier(g, feuille(rond(0.1, 9, 0.08, h), 0.02), COULEURS.rouge, 891); g.visible = false; g.reste = 0; scene.add(g); return g; });
  let tour = 0;

  const o = new THREE.Vector3(), d = new THREE.Vector3(), point = new THREE.Vector3(), normale = new THREE.Vector3(0, 1, 0), lisse = new THREE.Vector3(0, 1, 0), Z = new THREE.Vector3(0, 0, 1);
  const p = [0, 0, 0], depart = new THREE.Vector3(), q = new THREE.Quaternion();
  let rayon = null, choisi = fleaux[0], present = false, tient = false, tenu = 0, actif = true, rappel = 0, horloge = 0, retenus = 0;
  const souris = { x: 0, y: 0 }, sol = (x, z) => ville.hauteur?.(x, z) ?? 0;

  /** Ce que touche le regard : la vraie matière d'abord, puis le terrain. Vers le ciel, on retombe sur la ville. */
  function chercher() {
    o.setFromMatrixPosition(camera.matrixWorld); d.set(souris.x, souris.y, 0.5).unproject(camera).sub(o).normalize();
    normale.set(0, 1, 0);
    let t = LOIN;
    if (viser) { const r = viser(o, d, LOIN); if (r) { t = r.t; if (r.n) normale.fromArray(r.n); } }
    else if (monde?.w) {
      rayon ??= new monde.RAPIER.Ray({ x: 0, y: 0, z: 0 }, { x: 0, y: 0, z: 1 });
      rayon.origin.x = o.x; rayon.origin.y = o.y; rayon.origin.z = o.z; rayon.dir.x = d.x; rayon.dir.y = d.y; rayon.dir.z = d.z;
      const r = monde.w.castRayAndGetNormal(rayon, LOIN, true); if (r) { t = r.timeOfImpact; normale.set(r.normal.x, r.normal.y, r.normal.z); }
    }
    let avant = 0;
    for (let s = 1; s < t; s += Math.max(0.8, s * 0.03)) { const y = o.y + d.y * s; if (y < sol(o.x + d.x * s, o.z + d.z * s)) { let a = avant, b = s; for (let i = 0; i < 7; i++) { const m = (a + b) / 2; if (o.y + d.y * m < sol(o.x + d.x * m, o.z + d.z * m)) b = m; else a = m; } t = b; normale.set(0, 1, 0); break; } avant = s; }
    if (t >= LOIN) { const plat = Math.hypot(d.x, d.z) || 1; point.set(o.x + d.x / plat * 46, 0, o.z + d.z / plat * 46); point.y = NaN; } else point.copy(o).addScaledVector(d, t);
    if (point.x < -62 || point.x > 62 || point.z < -76 || point.z > 52) { point.x = Math.min(62, Math.max(-62, point.x)); point.z = Math.min(52, Math.max(-76, point.z)); point.y = NaN; }
    if (Number.isNaN(point.y)) { point.y = sol(point.x, point.z); normale.set(0, 1, 0); }
    p[0] = point.x; p[1] = point.y; p[2] = point.z;
  }
  function repere(rayonCercle, large) { const g = reperes[tour++ % reperes.length]; g.position.copy(cible.position); g.quaternion.copy(cible.quaternion); g.scale.setScalar(rayonCercle); g.rayon = rayonCercle; g.visible = true; g.large = !!large; g.reste = large ? 12 : 3.5; }
  function partir(vers, f = force(tenu)) {
    if (regles && !regles.peutLancer(choisi.id)) { bus?.dire('refus', { id: choisi.id }); return false; }
    const ou = choisi.geste === 'trace' ? depart.toArray() : [...p];
    regles?.lance(choisi.id); if (tenu > 0.5) retenus++;
    if (choisi.geste !== 'guide') repere(porteeDe(choisi, f), choisi.large);
    choisi.lancer(vers ? { p: ou, force: f, vers } : { p: ou, force: f }); rappel = 1; return true;
  }
  function appuyer(e) {
    if (e.button || !actif || !choisi) return;
    if (regles && !regles.peutLancer(choisi.id)) { bus?.dire('refus', { id: choisi.id }); return; }
    lire(e); chercher(); dom.setPointerCapture?.(e.pointerId); tient = true; tenu = 0; depart.copy(point);
    if (choisi.geste === 'guide') tient = partir(undefined, 0.6);
  }
  function lacher(e) {
    if (e.button !== 0) return;
    if (!tient) return; tient = false; ligne.visible = false;
    if (choisi.geste === 'guide') return;
    chercher(); partir(choisi.geste === 'trace' && depart.distanceTo(point) > 3 ? [...p] : undefined);
  }
  const annuler = () => { tient = false; tenu = 0; ligne.visible = false; };
  const lire = e => { const r = dom.getBoundingClientRect(); souris.x = (e.clientX - r.left) / r.width * 2 - 1; souris.y = 1 - (e.clientY - r.top) / r.height * 2; present = true; };
  const ferme = [], sur = (c, n, f) => { c.addEventListener(n, f); ferme.push(() => c.removeEventListener(n, f)); };
  sur(dom, 'pointermove', lire); sur(dom, 'pointerdown', appuyer); sur(dom, 'pointerup', lacher); sur(dom, 'pointercancel', annuler); sur(dom, 'contextmenu', e => e.preventDefault());
  sur(dom, 'pointerleave', () => { if (!tient) present = false; }); sur(window, 'blur', annuler);
  if (bus) ferme.push(bus.sur('impact', ({ p: i }) => { if (i) for (const g of reperes) if (g.visible && !g.large && Math.hypot(g.position.x - i[0], g.position.z - i[2]) < g.rayon + 2) g.reste = Math.min(g.reste, 0.15); }), bus.sur('fleau', ({ id, phase }) => { if (id === 'meteore' && phase === 'fin') for (const g of reperes) if (g.large) g.reste = Math.min(g.reste, 0.15); }), bus.sur('remise', () => { annuler(); for (const g of reperes) g.visible = false; }));

  function choisir(id) { const f = fleaux.find(x => x.id === id); if (!f || f === choisi) return; annuler(); choisi = f; filet.teindre(TEINTES[id] ?? COULEURS.orange); charge.teindre(TEINTES[id] ?? COULEURS.orange); }
  if (choisi) { const c = choisi; choisi = null; choisir(c.id); }

  function avancer(dt) {
    for (const g of reperes) if (g.visible && (g.reste -= dt) <= 0) g.visible = false; else if (g.visible && g.reste < 0.15) g.scale.setScalar(g.rayon * (0.4 + g.reste * 4));
    const montre = actif && choisi && (present || tient); cible.visible = montre; dom.style.cursor = montre ? 'none' : '';
    if (!montre) return;
    if (tient) tenu += dt;
    chercher();
    if (tient && choisi.geste === 'guide') choisi.diriger?.({ p });
    const f = tient && choisi.geste !== 'guide' ? force(tenu) : FAIBLE, r = porteeDe(choisi, f);
    lisse.lerp(normale, 1 - Math.exp(-dt * 22)).normalize();
    cible.quaternion.setFromUnitVectors(Z, lisse); cible.position.copy(point).addScaledVector(lisse, 0.1);
    rappel *= Math.exp(-dt * 9); cible.scale.setScalar(r * (1 + 0.25 * rappel));
    // Papier animé image par image : il change de pose huit fois par seconde, et frémit quand on le tient.
    horloge += dt; if (horloge > 0.125) { horloge %= 0.125; dessin.rotation.z = h.entre(-0.03, 0.03) * (tient ? 2 + f * 2 : 1); for (const l of languettes) l.scale.setScalar(h.entre(0.94, 1.06)); }
    charge.visible = tient && choisi.geste !== 'guide' && tenu > BREF; if (charge.visible) charge.scale.set((f - FAIBLE) / (1 - FAIBLE) || 0.01, (f - FAIBLE) / (1 - FAIBLE) || 0.01, 1);
    if (tient && choisi.geste === 'trace') {
      const l = depart.distanceTo(point); ligne.visible = l > 3;
      if (ligne.visible) { d.copy(point).sub(depart); ligne.position.copy(depart); ligne.position.y += 0.25; ligne.quaternion.setFromAxisAngle(Z.set(0, 1, 0), Math.atan2(-d.z, d.x)).multiply(q.setFromAxisAngle(Z.set(1, 0, 0), -Math.PI / 2)); Z.set(0, 0, 1); ligne.scale.set(l, 1.1 + f, 1); }
    }
  }
  return {
    avancer, choisir, annuler, p, souris, choix: fleaux,
    actif(x) { actif = x; if (!x) { annuler(); cible.visible = false; dom.style.cursor = ''; } },
    get choisi() { return choisi?.id; }, get force() { return tient && choisi?.geste !== 'guide' ? force(tenu) : 0; }, get tient() { return tient; }, get retenus() { return retenus; },
    fermer() { for (const f of ferme) f(); scene.remove(cible, ligne, ...reperes); },
  };
}
