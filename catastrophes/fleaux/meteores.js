/* Les météores : une boule de papier de soie froissée tombe du ciel, traîne de longues bandes déchirées, perce ce
   qu'elle rencontre tant qu'il lui reste de l'élan, puis reste là, plantée dans son trou ou roulée au pied du mur,
   à sa vraie taille. Sa traîne, lâchée au premier choc, ondule dans le ciel et retombe.

   fleau(contexte) → { id: 'meteore', nom, touche, portee(force), lancer({ p, force, dir?, pluie? }), pluie({ p, force }), avancer(dt, t), arreter(), actif, vider() }
   force 0 à 1 : caillou sous 0,45 (un clic), gros jusqu'à 0,85, géant au-delà (clic tenu).
   dir : sens de la chute voulu ; sinon le côté du ciel d'où le point visé est à découvert.
   Chaque boule annonce `sifflement { p, depart, duree, rayon, energie, tete }` ; `tete` est un Vector3 vivant, à suivre pour placer le son.
   L'énergie se dépense mur après mur : chaque `impact` porte ce qui a été laissé là, la somme fait l'énergie de départ. */
import * as THREE from 'three';
import { GRAVITE, hasard } from '../socle/commun.js';
import { dessin, points, BANDES, FACES, MORCEAUX } from './meteores-dessin.js';

const N = 30, NB = 300, NO = 12, NM = 36;
const GRANDES = 3, PETITES = 6, SUSPENS = 6, FONTE = 0.5;   // boules détaillées et cailloux gardés au plus ; secondes de traîne suspendue ; secondes pour céder la place
const HAUT = 72, MER = -1.3, ECRASE = 0.07, TASSE = 0.24, DISSIPE = 0.45, VIE = 0.75, GROUPES = (0xffff << 16) | 3;   // ne voit que le sol et les grandes pièces, pas les miettes
const TAILLES = [   // jusqu'à cette force : rayon vu, rayon qui heurte, rayon du coup (ce que la boule perce), énergie, bandes, longueur de traîne en rayons, lambeaux
  { max: 0.45, r: [0.55, 0.8], b: [0.55, 0.8], c: [0.62, 0.9], e: [8, 18], bandes: 10, traine: 10, lambeaux: 3 },
  { max: 0.85, r: [1.4, 1.9], b: [1.1, 1.5], c: [1.35, 1.8], e: [32, 58], bandes: 18, traine: 7.6, lambeaux: 5 },
  { max: 1.01, r: [2.3, 2.6], b: [1.6, 1.9], c: [2.7, 3.1], e: [85, 100], bandes: 26, traine: 6.8, lambeaux: 8 },
];
const mele = (a, b, t) => a + (b - a) * t, borner = (x, a, b) => Math.min(b, Math.max(a, x)), serre = (x, a, b) => { const t = borner((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
function taille(force) { const i = force < TAILLES[0].max ? 0 : force < TAILLES[1].max ? 1 : 2, T = TAILLES[i], a = i ? TAILLES[i - 1].max : 0, k = borner((force - a) / (Math.min(1, T.max) - a), 0, 1); return { i, T, rayon: mele(T.r[0], T.r[1], k), heurte: mele(T.b[0], T.b[1], k), coup: mele(T.c[0], T.c[1], k), energie: mele(T.e[0], T.e[1], k) }; }
/** Ce que coûte un mur à une boule de ce rayon. */
const cout = rayon => 5 + 4.5 * rayon;

export function fleau(contexte) {
  const { scene, bus, monde, structure, ville } = contexte, r = hasard('meteores'), D = dessin(scene, { boules: N, morceaux: NM, bandes: NB, ombres: NO }), B = D.bandes;
  const V = () => new THREE.Vector3(), a = V(), b = V(), c = V(), M = new THREE.Matrix4(), S = new THREE.Matrix4(), q = new THREE.Quaternion(), HAUTV = new THREE.Vector3(0, 1, 0), acc = V();
  const libres = { boule0: [4, 3, 2, 1, 0], boule1: [4, 3, 2, 1, 0], casse0: [4, 3, 2, 1, 0], casse1: [4, 3, 2, 1, 0], petite: Array.from({ length: N }, (_, i) => N - 1 - i) };   // le plus petit rang part d'abord : on ne dessine que jusqu'au dernier occupé
  const boules = Array.from({ length: N }, () => ({ etat: 0, lot: null, k: -1, corps: null, p: V(), v: V(), dir: V(), pose: V(), cible: V(), axe: V(), q: new THREE.Quaternion(), vers: new THREE.Quaternion(), rang: [], seme: 0 }));
  const bandes = Array.from({ length: NB }, (_, k) => { B.cacher(k); return { k, etat: 0, p: V(), v: V(), axe: V(), h: 0, vie: 0, sol: 0, w: 0, L: 0, l0: 0, an: 0, tour: 0, age: 0, l: 0, feu: 0, mou: 0 }; });   // etat : 0 libre, 1 en vol, 2 détachée, 3 suspendue
  const morceaux = MORCEAUX.map(() => Array.from({ length: NM }, () => ({ corps: null, r: 1, feu: 0 })));
  const coques = { petite: points('petite'), boule0: points('boule0', 24), boule1: points('boule1', 24), casse0: points('boule0', 24), casse1: points('boule1', 24), ...Object.fromEntries(MORCEAUX.map(k => [k, points(k)])) };
  const attente = [], aNaitre = [], fosses = []; let repos = 0;   // boules d'une averse à venir ; morceaux à créer, quelques-uns par image
  let T = 0, vives = 0, tourR = 0, tourO = 0, lueur = 0, enCours = false, rayonR = null, boule = null; const ici = { x: 0, y: 0, z: 0 }, vers = { x: 0, y: 0, z: 0 }, droit = { x: 0, y: 0, z: 0, w: 1 }; const tourM = MORCEAUX.map(() => 0);

  /* ---------- Sondes ---------- */
  function rayon(o, dx, dy, dz, loin) {
    if (!monde?.w) return null; rayonR ??= new monde.RAPIER.Ray({ x: 0, y: 0, z: 0 }, { x: 0, y: -1, z: 0 });
    const A = rayonR.origin, E = rayonR.dir; A.x = o.x; A.y = o.y; A.z = o.z; E.x = dx; E.y = dy; E.z = dz; return monde.w.castRay(rayonR, loin, true, undefined, GROUPES);
  }
  /** La boule balayée, un peu plus petite que son papier : ce qu'elle frôle ne l'arrête pas. */
  function balayer(m, loin) {
    if (!monde?.w) return null; boule ??= new monde.RAPIER.Ball(1); boule.radius = m.b * 0.6; ici.x = m.p.x; ici.y = m.p.y; ici.z = m.p.z; vers.x = m.dir.x; vers.y = m.dir.y; vers.z = m.dir.z;
    return monde.w.castShape(ici, droit, vers, boule, 0, loin, true, undefined, GROUPES);
  }
  const terrain = (x, z) => ville?.hauteur?.(x, z) ?? 0;
  function dessous(x, y, z) { c.set(x, y, z); const h = rayon(c, 0, -1, 0, 120), s = Math.max(terrain(x, z), MER); return h ? Math.max(s, y - h.timeOfImpact) : s; }

  /* ---------- Départ ---------- */
  /** Direction de chute : on essaie le ciel au-dessus de la mer, puis les côtés, puis par-dessus le joueur. */
  function choisir(p, pente) {
    const sens = r() < 0.5 ? -1 : 1; let bon = null;
    for (const x of [0.75, 1.15, 0.35, -0.75, -1.15, 1.6, -1.6, 2.1, -2.1]) {
      const an = x * sens + r.entre(-0.14, 0.14); a.set(Math.sin(an) * Math.cos(pente), Math.sin(pente), -Math.cos(an) * Math.cos(pente)); bon ??= b.copy(a);
      c.copy(p).addScaledVector(a, 1.2); if (!rayon(c, a.x, a.y, a.z, 90)) return b.copy(a);
    }
    return bon;
  }
  function partir({ p, force, dir, pluie }) {
    const m = boules.find(x => !x.etat), t = taille(force); if (!m) return null;
    const noms = t.i ? [r() < 0.5 ? 'boule0' : 'boule1', 'boule0', 'boule1', 'petite'] : ['petite'], nom = noms.find(n => libres[n].length); if (!nom) return null;
    m.lot = nom; m.k = libres[nom].pop(); m.T = t.T; m.i = t.i; m.r = t.rayon; m.b = t.heurte; m.c = t.coup; m.ouvert = m.lache = m.creuse = m.sort = m.noye = m.tourne = false; m.epaule = tourO % 2 ? 1 : -1; m.fond = 0; m.e = m.e0 = t.energie; m.cible.set(p[0], p[1], p[2]); m.q.set(r() - 0.5, r() - 0.5, r() - 0.5, r() - 0.5).normalize(); m.axe.set(r() - 0.5, r() - 0.5, r() - 0.5).normalize(); m.tour = r.entre(2.4, 4.2) / Math.sqrt(m.r);
    if (dir) a.set(-dir[0], -dir[1], -dir[2]).normalize(); else a.copy(choisir(m.cible, r.entre(0.5, 0.95)));
    a.y = Math.max(a.y, 0.35); a.normalize(); m.duree = pluie ? r.entre(1.6, 2.1) : mele(1.85, 2.45, t.i / 2) + r.entre(-0.05, 0.05);
    const loin = Math.min(135, HAUT / a.y), g = GRAVITE; m.p.copy(m.cible).addScaledVector(a, loin);
    // La vitesse qui amène au point visé à l'heure dite, pesanteur comprise.
    m.v.copy(m.cible).sub(m.p).divideScalar(m.duree); m.v.y += 0.5 * g * m.duree; m.v0 = Math.hypot(m.v.x, m.v.y - g * m.duree, m.v.z); m.etat = 1; m.pluie = !!pluie; m.age = 0; m.garde = 0; m.seme = 0.3; m.rang.length = 0;
    for (let i = 0; i < t.T.bandes; i++) {
      const x = prendre(); if (!x) break; x.etat = 1; x.l0 = m.r * t.T.traine * (i % 3 === 0 ? r.entre(0.8, 1.15) : i % 3 === 1 ? r.entre(0.42, 0.75) : r.entre(0.24, 0.4)); x.L = x.l0; x.an = (i + r.entre(-0.3, 0.3)) / t.T.bandes * 6.283 * 2.0; x.feu = 1; m.rang.push(x);
      const k = 4 * x.k; B.forme[k] = x.L; B.forme[k + 1] = m.r * (i % 3 === 2 ? r.entre(0.26, 0.4) : r.entre(0.36, 0.66)); B.forme[k + 2] = m.r; B.forme[k + 3] = x.an; B.etat[k] = r.entre(0, 60); B.etat[k + 1] = r.entre(0.3, 0.55); B.etat[k + 2] = 1; B.etat[k + 3] = 0; B.teindre(x.k, r.parmi(BANDES));
    }
    m.ombre = null; if (t.i || !pluie || tourO % 2 === 0) { const o = D.ombres[tourO % NO]; if (o.libre) { o.libre = false; o.regler(0); o.pas = 0; o.r = m.r * 1.5; m.ombre = o; } } tourO++;
    bus.dire('sifflement', { p: m.cible.toArray(), depart: m.p.toArray(), duree: m.duree, rayon: m.b, energie: m.e, tete: m.p }); return m;
  }
  function prendre() { for (const x of bandes) if (!x.etat) return x; return null; }

  function lancer({ p, force = 0.3, dir, pluie: averse }) {
    if (averse) return pluie({ p, force, dir });
    bus.dire('fleau', { id: 'meteore', phase: 'debut', p: [...p] }); enCours = true; partir({ p, force, dir });
  }
  /** Averse sur un quartier : une même direction, des cailloux surtout, quelques gros, un géant pour finir si la force le permet. */
  function pluie({ p, force = 0.6, dir, rayon: large = 12 + 10 * force }) {
    bus.dire('fleau', { id: 'meteore', phase: 'debut', p: [...p], pluie: true }); enCours = true; const n = Math.round(9 + 13 * force);
    a.copy(dir ? b.set(-dir[0], -dir[1], -dir[2]).normalize() : choisir(c.set(p[0], p[1], p[2]).clone(), 0.85)); let quand = 0; const sens = [-a.x, -a.y, -a.z];
    for (let i = 0; i < n; i++) {
      const an = i * 2.4 + r.entre(-0.4, 0.4), d = large * Math.sqrt((i + 0.5) / n), x = borner(p[0] + Math.cos(an) * d, -60, 60), z = borner(p[2] + Math.sin(an) * d, -70, 24), f = i === n - 1 && force > 0.8 ? 1 : i % 5 === 3 ? r.entre(0.5, 0.75) : r.entre(0.05, 0.42);
      attente.push({ quand: T + quand, p: [x, terrain(x, z), z], force: f, dir: sens.map(k => k + r.entre(-0.06, 0.06)), pluie: true }); quand += r.entre(0.1, 0.42);
    }
  }

  /* ---------- Contact ---------- */
  function toucher(m, d, fin) {   // d : sens de la course ; fin : elle s'arrête là
    const p = m.p.toArray(), dir = d.toArray(), mouille = fin && m.p.y <= MER + 0.4 && terrain(m.p.x, m.p.z) <= MER + 0.3;
    const pris = mouille ? 0 : structure?.frapper?.({ p, dir, rayon: m.c * 1.15, energie: m.e }) ?? 0, laisse = fin ? m.e : Math.min(m.e, cout(m.c)); m.e -= laisse;
    m.noye = mouille; if (mouille) bus.dire('eau', { p, vitesse: m.v.length() });
    else monde?.pousser?.({ p, rayon: 2.5 + m.c * 3.2, impulsion: 14 + laisse * 0.9, montee: 0.2 - 0.25 * Math.min(0, dir[1]) });
    bus.dire('impact', { p, dir, rayon: m.c * 1.15, energie: laisse, source: 'meteore' });
    if (fin && !mouille && m.p.y < terrain(m.p.x, m.p.z) + 0.8) trouer(m, m.c * 1.5 + 0.3, 0.12 + m.c * 0.38, dir);
    lueur = Math.max(lueur, Math.sqrt(laisse) * 0.1); D.lampe.position.copy(m.p).addScaledVector(d, -m.r * 1.5); return pris > 0;
  }
  /** Percer le sol coûte cher : les trous d'une averse passent un par un, trois images entre deux. */
  function trouer(m, rayon, profondeur, dir) { m.creuse = true; fosses.push({ m, p: m.p.toArray(), rayon, profondeur, dir }); }
  function percer() {
    if (repos-- > 0 || !fosses.length) return; const { m, ...trou } = fosses.shift(); repos = 2; if (!ville?.sol?.creuser?.(trou)) return;
    m.fond = borner(trou.profondeur, 0.25, 1.6); if (m.etat === 2) poser(m);
  }
  function viser(m) { const f = FACES[m.lot]; if (!f) return; a.copy(contexte.camera?.position ?? HAUTV).sub(m.p).setY(0).normalize().applyAxisAngle(HAUTV, m.epaule * 1.15); a.y = 0.75; a.normalize();   // de trois quarts : les pans froissés restent devant, la déchirure se voit sur l'épaule
    b.copy(f).applyQuaternion(m.q); m.vers.setFromUnitVectors(b, a).multiply(m.q); m.tourne = true; }
  const poser = m => { m.pose.y = terrain(m.pose.x, m.pose.z) - m.fond * 0.9 + m.r * 0.92; };
  /** Quelques lambeaux seulement, lourds et bas : c'est le carton déchiré qu'on doit voir. */
  function eclater(m) {
    const d = m.dir;
    for (let i = 0; i < m.T.lambeaux; i++) {
      const an = i * 2.4 + r(), v = r.entre(1.5, 4); aNaitre.push({ genre: i % 4 === 2 ? 0 : i & 1 ? 3 : 1, r: m.b * r.entre(0.13, 0.26), p: [m.p.x + Math.cos(an) * m.r * 0.5 - d.x * 0.3, m.p.y + r.entre(-0.2, 0.3) * m.r, m.p.z + Math.sin(an) * m.r * 0.5 - d.z * 0.3], v: [Math.cos(an) * v - d.x * 2, r.entre(-1, 1.5), Math.sin(an) * v - d.z * 2], feu: r.entre(0.4, 0.8) });
    }
  }
  /** La boule entière cède la place à la même, deux pans arrachés et trois ouverts. */
  function abimer(m) { const nom = m.lot.replace('boule', 'casse'), L = libres[nom]; if (nom === m.lot || !L.length) return; D.boules[m.lot].cacher(m.k); libres[m.lot].push(m.k); m.lot = nom; m.k = L.pop(); }
  /** La boule devient un corps, à sa vraie taille, avec des braises de papier autour. Trois grosses et six cailloux restent, les plus anciens cèdent la place. */
  function rester(m) {
    const n = m.i ? GRANDES : PETITES; let vus = 0, vieux = null; for (const x of boules) if (x.etat === 3 && !x.fonte && !x.i === !m.i) { vus++; if (!vieux || x.ordre < vieux.ordre) vieux = x; } if (vus >= n) vieux.fonte = 1e-6;
    abimer(m); m.etat = 3; m.fonte = 0; m.ordre = tourR++; m.feu = 1.2; m.r2 = m.r * 0.94; const v = m.fond ? 0 : Math.min(3, m.vf * 0.12);
    m.corps = monde?.corps?.({ points: coques[m.lot].map(q => q.map(c => c * m.r2 * 0.96)), p: m.p.toArray(), q: m.q.toArray(), matiere: 'papier', masse: 40 * m.b * m.b, vitesse: [m.dir.x * v, 0, m.dir.z * v], rotation: [m.dir.z * v, 0, -m.dir.x * v], miette: false, donnee: { meteore: true } }) ?? null;
    for (let i = 0; i < 2 + 2 * m.i; i++) { const an = i * 2.4 + r(), d = m.r * r.entre(1.05, 1.5), w = r.entre(1, 2.5); aNaitre.push({ genre: i & 1 ? 0 : 2, r: m.b * r.entre(0.09, 0.19), p: [m.p.x + Math.cos(an) * d, m.p.y + m.r * 0.5, m.p.z + Math.sin(an) * d], v: [Math.cos(an) * w, r.entre(0.5, 2), Math.sin(an) * w], feu: 1.2 }); }
  }
  function naitre(x) {   // plus lourd que de la soie : il retombe au lieu de planer
    const L = morceaux[x.genre], k = tourM[x.genre]++ % NM, s = L[k]; if (s.corps) monde.retirer(s.corps);
    s.r = x.r; s.feu = x.feu; s.corps = monde?.corps?.({ points: coques[MORCEAUX[x.genre]].map(q => q.map(c => c * x.r)), p: x.p, q: [0, Math.sin(k), 0, Math.cos(k)], matiere: 'papier', masse: 70 * x.r * x.r, vitesse: x.v, rotation: [r.entre(-12, 12), r.entre(-8, 8), r.entre(-12, 12)], miette: true, donnee: { meteore: true } }) ?? null;
    D.morceaux[x.genre].teindre(k, r.parmi(BANDES)); s.neuf = true;
  }
  function partie(m) { for (const x of m.rang) rendre(x); m.rang.length = 0; if (m.corps) { monde?.retirer?.(m.corps); m.corps = null; } if (m.k >= 0) { D.boules[m.lot].cacher(m.k); libres[m.lot].push(m.k); m.k = -1; } m.etat = 0; }
  const rendre = x => { x.etat = 0; B.cacher(x.k); };
  /** La bande quitte le faisceau : elle part avec ce qui lui reste d'élan, puis l'air la prend. */
  function detacher(x, m, k = 1) {
    const an = x.an + 0.6, v = (3 + 3.5 * r()) * (0.8 + 0.25 * m.r) * k; x.etat = 2; x.age = 0; x.l = B.forme[4 * x.k + 1]; x.mou = 0.25; x.tour = r.entre(-1.6, 1.6);
    x.p.set(m.p.x + Math.cos(an) * m.r * 1.2, Math.max(m.p.y, x.p.y) + m.r * r.entre(0.3, 1.1), m.p.z + Math.sin(an) * m.r * 1.2); x.v.set(Math.cos(an) * v - m.dir.x * 2, r.entre(3, 7), Math.sin(an) * v - m.dir.z * 2); x.axe.set(Math.cos(an), r.entre(0.3, 0.9), Math.sin(an)).normalize();
    B.forme[4 * x.k] = x.L; B.etat[4 * x.k + 3] = 2;
  }

  /** Au premier choc, les longues bandes restent dans le ciel ; les courtes suivent la boule. Une averse en garde peu. */
  function lacher(m) {
    if (m.lache) return; m.lache = true; let garde = m.pluie ? 3 + 2 * m.i : 99;
    for (let i = m.rang.length - 1; i >= 0; i--) { const x = m.rang[i]; if (x.l0 < m.b * 3.6 || garde-- <= 0) continue;
      const k = 4 * x.k; m.rang.splice(i, 1); x.etat = 3; x.age = 0; x.vie = SUSPENS * r.entre(0.85, 1.15) * (m.pluie && !m.i ? 0.6 : 1); x.h = T; x.p.copy(m.p); x.sol = terrain(m.p.x, m.p.z) + 0.3 + 0.2 * r(); x.v.copy(m.v).multiplyScalar(0.05); x.v.x += r.entre(-0.5, 0.5); x.v.z += r.entre(-0.5, 0.5);
      x.axe.copy(m.v); x.w = B.vit[k + 3]; x.l = B.forme[k + 1]; x.mou = B.etat[k + 1]; x.tour = r.entre(-0.12, 0.12); x.feu = 1; }
  }
  /** Suspendue : le fouet s'apaise en longues ondes, le bout s'affaisse, l'ensemble descend, puis s'effile. */
  function onduler(x, dt) {
    const k = 4 * x.k, t = x.age += dt; if (t >= x.vie) return rendre(x);
    const fin = serre(t, x.vie - 1.6, x.vie), calme = Math.exp(-t * 4); x.h += dt * (0.05 + 0.5 * calme);
    acc.set(0, 0, 0); monde?.acceleration?.(x.p, x.v, acc, dt); x.v.multiplyScalar(Math.exp(-dt * 0.9)); x.v.y -= (0.35 + 0.3 * t) * dt; x.v.addScaledVector(acc, dt); x.p.addScaledVector(x.v, dt); if (x.p.y < x.sol) { x.p.y = x.sol; x.v.y = 0; }
    const v = x.axe.length(); x.axe.applyAxisAngle(HAUTV, x.tour * dt); x.axe.y *= Math.exp(-dt * 0.04); x.axe.setLength(v); x.w += (v * v * 0.016 - x.w) * Math.min(1, dt * 0.3);
    x.mou += (0.6 - x.mou) * Math.min(1, dt * 0.8); x.feu = mele(0.4, 1, Math.exp(-t * 0.7));
    B.tete[k] = x.p.x; B.tete[k + 1] = x.p.y; B.tete[k + 2] = x.p.z; B.tete[k + 3] = x.h; B.vit[k] = x.axe.x; B.vit[k + 1] = x.axe.y; B.vit[k + 2] = x.axe.z; B.vit[k + 3] = x.w;
    B.forme[k] = x.L * (1 + 0.5 * serre(t, 0, 1.2)) * (1 - 0.6 * fin); B.forme[k + 1] = x.l * (1 - fin); B.etat[k + 1] = x.mou; B.etat[k + 2] = x.feu; B.etat[k + 3] = 0.12 * serre(t, 0, 3);
  }

  /* ---------- Chaque image ---------- */
  function voler(m, dt) {
    m.age += dt; m.v.y -= GRAVITE * dt; const v = m.v.length(), pas = v * dt; m.dir.copy(m.v).divideScalar(v || 1);
    m.garde -= pas;
    if (!m.sort && m.p.y < 36 + m.b && m.garde <= 0) {
      const h = balayer(m, pas); if (h) {
        const loin = h.time_of_impact ?? h.timeOfImpact, n = h.normal1; m.p.addScaledVector(m.dir, loin);
        const sol = h.collider.parent()?.isFixed() && Math.abs(n.y) > 0.7 && m.p.y - m.b * 0.6 < terrain(m.p.x, m.p.z) + 0.6, fin = sol || m.e <= cout(m.c) * 1.15;
        if (sol) m.p.y -= m.b * 0.3;
        if (toucher(m, m.dir, fin) && !fin) { m.v.multiplyScalar(Math.sqrt(m.e / (m.e + cout(m.c)))); m.garde = Math.max(1.5, m.c * 0.9); arracher(m); } else if (sol || m.creuse || m.noye || !ressortir(m)) ecraser(m);
        return;
      }
    }
    m.p.addScaledVector(m.v, dt); const bas = Math.max(terrain(m.p.x, m.p.z), MER);
    if (m.p.y - m.b * 0.3 < bas) { m.p.y = bas + 0.05; if (m.sort) tomber(m); else toucher(m, m.dir, true); ecraser(m); }
  }
  /** Épuisée au milieu d'un immeuble, la boule en ressort et retombe à son pied : plus aucun coup, seulement une chute jusqu'au premier sol dégagé. */
  function ressortir(m) {
    const n = Math.hypot(m.dir.x, m.dir.z) || 1, an0 = Math.atan2(m.dir.z / n, m.dir.x / n), haut = m.p.y + 12;
    const libre = (x, z) => dessous(x, haut, z) < Math.max(terrain(x, z), MER) + 0.7;
    for (let d = m.c + m.b; d < 20; d += 1.2) for (const e of [0, 0.35, -0.35, 0.7, -0.7]) {
      const ux = Math.cos(an0 + e), uz = Math.sin(an0 + e), x = m.p.x + ux * d, z = m.p.z + uz * d, g = m.r * 0.9;
      if (Math.abs(x) > 75 || z > 28 || !libre(x, z) || !libre(x - ux * g, z - uz * g) || !libre(x - uz * g, z + ux * g) || !libre(x + uz * g, z - ux * g)) continue;
      const chute = Math.max(0.2, m.p.y - Math.max(terrain(x, z), MER)), t = Math.max(0.45, Math.sqrt(2 * chute / GRAVITE) * 0.9);
      lacher(m); m.v.set(ux * d / t, 0.5 * GRAVITE * t - chute / t, uz * d / t); m.v0 = m.v.length() || 1; m.sort = true; return true;
    }
    return false;
  }
  /** Fin de cette chute : elle perce le papier du sol, ou l'eau, sans nouvel impact. */
  function tomber(m) { if (terrain(m.p.x, m.p.z) <= MER + 0.3) { m.noye = true; bus.dire('eau', { p: m.p.toArray(), vitesse: m.v.length() }); } else trouer(m, m.c * 1.1 + 0.3, 0.12 + m.c * 0.3, m.dir.toArray()); }
  const ecraser = m => { lacher(m); m.etat = 2; m.age = 0; m.vf = m.v.length(); m.pose.copy(m.p); viser(m); if (m.creuse) poser(m); else m.pose.addScaledVector(m.dir, m.r * 0.15); if (m.ombre) { m.ombre.regler(0); m.ombre.libre = true; m.ombre = null; } };
  function arracher(m) { lacher(m); if (m.rang.length > 5) { const x = m.rang.pop(); x.L *= 0.3; detacher(x, m, 1); } aNaitre.push({ genre: 1, r: m.b * r.entre(0.14, 0.22), p: m.p.toArray(), v: [-m.dir.x * 3, 0.5, -m.dir.z * 3], feu: 0.7 }); }

  function montrer(m, dt) {
    const choc = m.etat === 2 ? serre(m.age, 0, ECRASE) * (1 - serre(m.age, ECRASE, TASSE)) : 0, lot = D.boules[m.lot];
    q.setFromAxisAngle(m.axe, m.etat === 1 ? m.tour * dt : 0); m.q.premultiply(q); if (m.etat === 2 && m.tourne) m.q.slerp(m.vers, 1 - Math.exp(-dt * 25)); M.makeRotationFromQuaternion(m.q);
    if (choc) { const k = -0.5 * choc, g = 1 + 0.22 * choc, d = m.dir, f = k - (g - 1); S.set(g + f * d.x * d.x, f * d.x * d.y, f * d.x * d.z, 0, f * d.x * d.y, g + f * d.y * d.y, f * d.y * d.z, 0, f * d.x * d.z, f * d.y * d.z, g + f * d.z * d.z, 0, 0, 0, 0, 1); M.premultiply(S); }
    const e = m.r * (m.etat === 2 ? 1 - 0.06 * serre(m.age, 0, TASSE) : 1); S.makeScale(e, e, e); M.multiply(S); M.setPosition(m.p); lot.poser(m.k, M, m.etat === 1 ? 1 : 1.2 + 0.7 * choc);
    const gros = m.r * (m.etat === 1 ? 1 : 1.3); if (m.etat === 1 && gros * 9 > D.lampe.portee) { D.lampe.portee = gros * 9; D.lampe.position.copy(m.p).addScaledVector(m.dir, -m.r * 0.2); }
  }
  /** Ce qui reste d'une boule : elle suit son corps, garde sa couleur, et creuse si elle n'a touché terre qu'après coup. */
  function veiller(m, dt) {
    if (m.fonte && (m.fonte += dt) >= FONTE) return partie(m);
    if (!m.creuse && m.corps?.pose) { const P = m.corps.pose.p, h = terrain(P[0], P[2]); if (h <= MER) m.creuse = true; else if (P[1] - m.r2 < h + 0.35) { m.p.fromArray(P); trouer(m, m.r * 1.35, m.r * 0.4); } }
    const change = m.feu > 0.47 || m.fonte; if (!change && m.corps?.isSleeping()) return;
    m.feu = mele(0.45, m.feu, Math.exp(-dt * 0.5)); if (m.corps?.pose) { m.p.fromArray(m.corps.pose.p); m.q.fromArray(m.corps.pose.q); }
    b.setScalar(m.r2 * (1 - m.fonte / FONTE)); M.compose(m.p, m.q, b); D.boules[m.lot].poser(m.k, M, m.feu);
  }
  /** Ombre : le disque est drapé au départ, une couronne par image, puis il se resserre en approchant. */
  function ombrer(m) {
    const o = m.ombre; if (!o || m.etat !== 1) return; if (m.sort) { o.regler(0); o.libre = true; m.ombre = null; return; } const t = o.m.geometry.attributes.position, n = o.ro.length, h = m.cible.y + 6 + m.r;
    for (let i = 0; i < 12 && o.pas < n; i++, o.pas++) { const k = o.pas, x = m.cible.x + Math.cos(o.an[k]) * o.ro[k] * o.r, z = m.cible.z + Math.sin(o.an[k]) * o.ro[k] * o.r; t.setXYZ(k, x, dessous(x, h, z) + 0.05, z); t.needsUpdate = true; }
    if (o.pas >= n) o.regler(borner(m.age / m.duree, 0.02, 1));
  }
  function trainer(m, dt) {
    const g = GRAVITE * (m.v.lengthSq() / (m.v0 * m.v0));
    for (let i = m.rang.length - 1; i >= 0; i--) {
      const x = m.rang[i], k = 4 * x.k;
      if (m.sort && m.etat === 1) x.l0 = x.L = Math.max(m.r, x.l0 * Math.exp(-dt * 1.5)), B.forme[k] = x.L;
      if (m.etat > 1) {   // la queue arrive encore : elle s'engouffre à son tour et s'épuise
        x.L = x.l0 * (1 - m.age / DISSIPE); if (x.L <= 0.05) { rendre(x); m.rang.splice(i, 1); continue; }
        B.forme[k] = x.L; B.etat[k + 3] = Math.min(0.3, m.age);
      }
      B.tete[k] = m.p.x; B.tete[k + 1] = m.p.y; B.tete[k + 2] = m.p.z; B.tete[k + 3] = m.etat === 1 ? T : m.figee;
      B.vit[k] = m.v.x; B.vit[k + 1] = m.v.y; B.vit[k + 2] = m.v.z; B.vit[k + 3] = g;
    }
  }
  function semer(m, dt) {   // un lambeau lâché de temps en temps, qui reste en l'air derrière
    if (!m.i || (m.seme -= dt) > 0) return; m.seme = r.entre(0.05, 0.4); const x = prendre(); if (!x) return;
    const k = 4 * x.k; x.L = m.r * r.entre(0.5, 0.9); x.an = r() * 6.283; x.feu = 0.8; B.forme[k + 1] = m.r * 0.16; B.etat[k] = r() * 60; B.teindre(x.k, r.parmi(BANDES)); detacher(x, m, 0.3);
    x.p.copy(m.p).addScaledVector(m.dir, -m.r * r.entre(2, 6)); x.p.x += m.r * r.entre(-1, 1); x.p.y += m.r * r.entre(-1, 1); x.p.z += m.r * r.entre(-1, 1); x.v.copy(m.v).multiplyScalar(0.35);
  }
  function flotter(x, dt) {   // s'amenuise en tombant, puis plus rien
    const k = 4 * x.k, reste = 1 - (x.age += dt) / VIE; if (reste <= 0) return rendre(x);
    acc.set(0, 0, 0); monde?.acceleration?.(x.p, x.v, acc, dt); x.v.multiplyScalar(Math.exp(-dt * 2.4)); x.v.y -= 7 * dt; x.v.addScaledVector(acc, dt); x.p.addScaledVector(x.v, dt);
    x.axe.applyAxisAngle(HAUTV, x.tour * dt); x.mou = Math.min(1, x.mou + dt * 2);
    B.forme[k] = x.L * Math.sqrt(reste); B.forme[k + 1] = x.l * reste; B.tete[k] = x.p.x; B.tete[k + 1] = x.p.y; B.tete[k + 2] = x.p.z; B.tete[k + 3] = T; B.vit[k] = x.axe.x; B.vit[k + 1] = x.axe.y; B.vit[k + 2] = x.axe.z; B.etat[k + 1] = x.mou; B.etat[k + 2] = x.feu * reste;
  }
  function suivre(L, lot, dt, froid) {
    let haut = 0;
    for (let k = 0; k < L.length; k++) {
      const s = L[k]; if (!s.corps) continue; haut = k + 1; if (s.feu < 0.02 && s.corps.isSleeping() && !s.neuf) continue; s.neuf = false; s.feu *= Math.exp(-dt * froid);
      const P = s.corps.pose; if (!P) continue; q.fromArray(P.q); a.fromArray(P.p); b.setScalar(s.r); M.compose(a, q, b); lot.poser(k, M, s.feu);
    }
    lot.envoyer(haut);
  }

  function avancer(dt) {
    if (!(dt > 0)) return; T += dt; while (attente.length && attente[0].quand <= T) partir(attente.shift());
    vives = 0; D.lampe.portee = 0;
    for (const m of boules) {
      if (!m.etat) continue; if (m.etat === 3) { if (!m.rang.length) veiller(m, dt); else { m.age += dt; m.figee += dt * 0.6; trainer(m, dt); veiller(m, dt); } continue; } vives++;
      if (m.etat === 1) { voler(m, dt); m.figee = T; if (m.etat === 1 && !m.sort) semer(m, dt); }
      else { m.age += dt; m.p.lerp(m.pose, Math.min(1, dt * 22)); if (!m.ouvert && m.age >= ECRASE) { m.ouvert = true; eclater(m); abimer(m); } m.figee += dt * 0.6; }
      montrer(m, dt); ombrer(m); trainer(m, dt); if (m.etat === 2 && m.age >= TASSE) { if (m.noye) partie(m); else rester(m); }
    }
    percer(); for (let i = 0; i < 4 && aNaitre.length; i++) naitre(aNaitre.shift());
    let haut = 0; for (const x of bandes) { if (x.etat) haut = x.k + 1; if (x.etat === 2) flotter(x, dt); else if (x.etat === 3) onduler(x, dt); } B.envoyer(haut);
    for (const k in D.boules) { let haut = 0; let pose = false; for (const m of boules) if (m.etat && m.lot === k) { if (m.k >= haut) haut = m.k + 1; if (m.etat === 3) pose = true; } if (k === 'petite') D.boules[k].m.castShadow = pose; D.boules[k].envoyer(haut); }
    for (let g = 0; g < 4; g++) suivre(morceaux[g], D.morceaux[g], dt, 0.3);
    lueur *= Math.exp(-dt * 5); D.lampe.intensity = lueur > 0.05 ? lueur * 380 : D.lampe.portee * 14; D.lampe.distance = 60;
    if (enCours && !vives && !attente.length) { enCours = false; bus.dire('fleau', { id: 'meteore', phase: 'fin' }); }
  }
  function vider() {
    attente.length = aNaitre.length = fosses.length = repos = 0; for (const m of boules) { if (m.etat) partie(m); if (m.ombre) { m.ombre.regler(0); m.ombre.libre = true; m.ombre = null; } m.rang.length = 0; }
    for (const x of bandes) { x.etat = 0; B.cacher(x.k); } lueur = 0; if (enCours) { enCours = false; bus.dire('fleau', { id: 'meteore', phase: 'fin' }); }
    morceaux.forEach((l, g) => l.forEach((s, k) => { if (s.corps) { monde?.retirer?.(s.corps); s.corps = null; D.morceaux[g].cacher(k); } }));
  }
  bus.sur('remise', vider);
  return { id: 'meteore', nom: 'Météore', touche: '1', portee: force => { const t = taille(force); return Math.max(2, 0.7 * Math.sqrt(t.energie)); }, lancer, pluie, avancer, arreter() { attente.length = 0; }, vider, get actif() { return vives > 0 || attente.length > 0; } };
}
