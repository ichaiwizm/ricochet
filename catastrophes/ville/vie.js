/* La vie de la ville : véhicules, arbres, mobilier de rue, oiseaux. Une maquette vide : aucune personne.
   await construire({ graine, chemins, arbres, lampadaires, bancs, feux, kiosques, gares, port, perchoirs, hauteur, densite }, contexte)
   → { objet, avancer(dt, t), vider(), trier(camera), etat() }. Les listes viennent de plan().places ; à défaut, de contexte.ville.
   Rien n'a de corps tant que rien ne le touche. Un choc, un débris ou un champ assez fort en donne un (contexte.monde), rendu à `remise`. */
import * as THREE from 'three';
import { hasard } from '../socle/commun.js';
import { moules, Lot, suivreLesLots, circulation, GENRES } from './vehicules.js';

const { hypot, min, max, sin, cos, atan2, PI } = Math;
/** tient : accélération du vent, en m/s², qui arrache. points : enveloppe du corps, origine au sol. */
const tour = (d, y, n = 8) => Array.from({ length: n }, (_, i) => [cos(i / n * 2 * PI) * d, y, sin(i / n * 2 * PI) * d]);
const boite = ([l, h, p]) => [-1, 1].flatMap(x => [0.02, h].flatMap(y => [-1, 1].map(z => [x * l / 2, y, z * p / 2])));
const SOLIDES = {
  ...Object.fromEntries(Object.entries(GENRES).map(([n, g]) => [n, { points: boite(g.boite), masse: g.masse, tient: 13, r: g.boite[2] / 2 }])),
  boule: { points: [...tour(0.4, 0, 6), ...tour(0.72, 1.35), ...tour(1, 2.1), ...tour(0.6, 2.9)], masse: 9, tient: 10, r: 1 },
  cone: { points: [...tour(0.4, 0, 6), ...tour(0.96, 0.6), ...tour(0.12, 3.2, 4)], masse: 8, tient: 11, r: 0.9 },
  lampadaire: { points: [...tour(0.17, 0, 6), [-0.08, 2.7, 0], [0, 2.86, 0.72], [0.2, 2.56, 0.7], [-0.2, 2.56, 0.7]], masse: 5, tient: 15, r: 0.3 },
  banc: { points: boite([1.44, 0.45, 0.6]).concat([[-0.7, 0.85, -0.35], [0.7, 0.85, -0.35]]), masse: 6, tient: 9, r: 0.6 },
  feu: { points: [...tour(0.16, 0, 6), [-0.2, 2.2, 0.1], [0.2, 2.2, 0.1], [-0.2, 2.2, -0.1], [0.2, 2.2, -0.1]], masse: 5, tient: 14, r: 0.3 },
  kiosque: { points: boite([1.6, 1.9, 1.6]).concat([[0, 2.55, 0]]), masse: 45, tient: 15, r: 0.9 },
};
const FEUILLAGES = ['vert', 'vert', 'vertFonce', 'vertFonce', 'turquoise', 'vert', 'jaune', 'corail'], CORPS_MAX = 170, LOIN = 35;
const M = new THREE.Matrix4(), P = new THREE.Vector3(), Q = new THREE.Quaternion(), E = new THREE.Vector3(1, 1, 1), R = new THREE.Euler(0, 0, 0, 'YXZ');

export async function construire(opts = {}, contexte = {}) {
  const o = { ...(contexte.ville?.places ?? {}), ...opts }, hauteur = opts.hauteur ?? contexte.ville?.hauteur ?? (() => 0), { monde, bus } = contexte;
  const r = hasard(`vie ${o.graine ?? 1}`), formes = await moules(), objet = new THREE.Group(); objet.name = 'vie';
  const rue = circulation({ chemins: o.chemins, feux: o.feux, hauteur, r, densite: o.densite }), choses = [], lots = {};

  // ——— Peupler ———
  const fixe = (genre, lot, [x, z, cap = r.entre(0, 2 * PI)], plus = {}) => choses.push({ genre, lot, p: [x, hauteur(x, z), z], cap, pente: 0, roulis: 0, taille: 1, sorte: 0, ...plus });
  for (const a of o.arbres ?? []) { const g = r() < 0.62 ? 'boule' : 'cone'; fixe(g, g, a, { taille: r.entre(0.78, 1.18), teinte: r.parmi(FEUILLAGES) }); }
  for (const a of o.lampadaires ?? []) fixe('lampadaire', 'mobilier', a, { teinte: 'corail' });
  for (const a of o.bancs ?? []) fixe('banc', 'mobilier', a, { sorte: 1, teinte: r.parmi(['rouge', 'bleu', 'vert', 'jaune']) });
  (o.feux ?? []).forEach(a => fixe('feu', 'mobilier', a, { sorte: 2, teinte: 'blanc', groupe: Math.abs(sin(a[2] ?? 0)) > 0.7 ? 1 : 0 }));
  for (const a of o.kiosques ?? []) fixe('kiosque', 'kiosque', a, { teinte: r.parmi(['vertFonce', 'bleu', 'rouge']) });
  for (const a of o.gares ?? []) { const g = r() < 0.75 ? 'voiture' : 'camionnette'; fixe(g, g, a, { teinte: r.parmi(['bleu', 'rouge', 'turquoise', 'rose']) }); }
  for (const e of rue.vehicules) { e.lot = e.genre; e.taille = 1; e.sorte = 0; e.roule = true; choses.push(e); }
  const compte = {}; choses.forEach((c, i) => { c.no = i; c.i = compte[c.lot] = (compte[c.lot] ?? -1) + 1; c.ecrase = 0; c.brule = 0; c.penche = 0; c.axe = 0; c.corps = null; c.libre = false; });
  for (const [nom, n] of Object.entries(compte)) { lots[nom] = new Lot(formes[nom], n + 1, { lointain: n > 5 }); objet.add(lots[nom].nommer(nom)); }
  if (lots.mobilier) for (const m of lots.mobilier.toiles) m.userData.dessus = false;   // pieds trop fins pour la vue du dessus : l’ombre du soleil suffit à les poser
  const nichoirs = choses.filter(c => c.genre === 'lampadaire'), port = o.port ?? [0, 9, -30], oiseaux = volee(), nuee = new Lot(formes.oiseau, oiseaux.length, { ombres: false, lointain: false });
  objet.add(nuee.nommer('oiseaux'));
  const regard = suivreLesLots(contexte.scene, objet, [...Object.values(lots), nuee]);

  // ——— Dessiner une chose ———
  function montrer(c) {
    if (c.corps) { const { p, q } = c.corps.pose; P.fromArray(p); Q.fromArray(q); }
    else {
      const s = monde?.secousse?.p; P.fromArray(c.p); if (s) { P.x += s[0]; P.y += s[1]; P.z += s[2]; }
      Q.setFromEuler(R.set(-c.pente + (c.piquerVu ?? 0), c.cap, c.roulis));
      if (c.penche) { QP.setFromAxisAngle(AX.set(cos(c.axe), 0, -sin(c.axe)), c.penche); Q.premultiply(QP); }
    }
    lots[c.lot].placer(c.i, M.compose(P, Q, E.setScalar(c.taille))); lots[c.lot].gester(c.i, 1, c.ecrase);
  }
  function habiller(c) { const l = lots[c.lot]; l.teindre(c.i, c.teinte, c.brule); l.gester(c.i, 2, c.sorte); l.gester(c.i, 3, -9); montrer(c); }
  const QP = new THREE.Quaternion(), AX = new THREE.Vector3(); choses.forEach(habiller);

  // ——— Donner un corps, sur demande ———
  let corps = 0; const liberes = [];
  function liberer(c, vitesse, rotation) {
    if (c.corps || !monde || corps >= CORPS_MAX) return c.corps;
    const s = SOLIDES[c.genre], k = c.taille, plat = 1 - 0.6 * c.ecrase; R.set(-c.pente, c.cap, 0); Q.setFromEuler(R);
    const v = vitesse ?? (c.roule && !c.libre ? [c.ux * c.v, 0, c.uz * c.v] : undefined);
    c.corps = monde.corps({ points: s.points.map(([x, y, z]) => [x * k, y * k * plat, z * k]), p: [c.p[0], c.p[1] + 0.03, c.p[2]], q: Q.toArray(), masse: s.masse * k ** 3, matiere: 'carton', vitesse: v, rotation, donnee: { vie: c } });
    if (!c.corps) return null;
    c.libre = true; c.pose = c.corps.pose; c.penche = 0; corps++; liberes.push(c); if (c.genre === 'feu') lots[c.lot].gester(c.i, 3, -9); return c.corps;
  }
  const souffle = (c, p, force) => { let x = c.p[0] - p[0], z = c.p[2] - p[2]; const d = hypot(x, z) || 1, s = force * (1 - 0.4 * (c.no % 7) / 7); x /= d; z /= d; return [[x * s, s * 0.55, z * s], [z * s * 0.5, (c.no % 5 - 2) * 0.5, -x * s * 0.5]]; };
  const froisser = (c, e) => { e = min(1, e); if (e > c.ecrase + 0.02) { c.ecrase = e; if (!c.corps) montrer(c); else lots[c.lot].gester(c.i, 1, e); } };
  const ou = c => c.corps ? c.corps.pose.p : c.p;

  // ——— Ce que la ville entend ———
  let alerte = 0, fini = true;
  const abonnements = bus ? [
    bus.sur('fleau', ({ phase, p }) => {
      if (phase === 'debut') { alerte++; fini = false; rue.alerter(p ?? [0, 0, 0]); effrayer(p ?? port); }
      else { alerte = max(0, alerte - 1); if (!alerte) { rue.calmer(); fini = true; } }
    }),
    bus.sur('impact', ({ p, rayon = 1, energie = 10 }) => {
      const loin = rayon * 2 + 1.5 + energie * 0.07;
      for (const c of choses) {
        const q = ou(c), d = hypot(q[0] - p[0], (q[1] + 0.6 - p[1]) * 0.8, q[2] - p[2]); if (d > loin + SOLIDES[c.genre].r) continue;
        const k = max(0.1, 1 - d / (loin + 1)); if (d < rayon + 0.4) froisser(c, 0.3 + energie / 200);
        if (c.corps) continue; liberer(c, ...souffle(c, p, k * (6 + energie * 0.2)));   // déjà libre : monde.pousser s'en charge
      }
      effrayer(p);
    }),
    bus.sur('effondrement', ({ p, hauteur: h = 6 }) => { const loin = 4 + h * 0.45; for (const c of choses) if (!c.corps && hypot(c.p[0] - p[0], c.p[2] - p[2]) < loin) liberer(c); effrayer(p); }),
    bus.sur('chute', ({ p, masse, vitesse, corps: qui }) => {
      if (masse < 3 || qui?.userData?.vie) return; if (p[1] - hauteurDe(p) < 1.2 && masse > 6) rue.boucher(p[0], p[2]);
      for (const c of choses) { const q = ou(c), x = q[0] - p[0], z = q[2] - p[2], l = SOLIDES[c.genre].r + 0.7; if (x * x + z * z > l * l || Math.abs(p[1] - q[1]) > 3.4) continue; if (masse * vitesse > 60) froisser(c, c.ecrase * 0.6 + masse * vitesse / 700); liberer(c); }
    }),
    bus.sur('feu', ({ p, rayon = 2, phase }) => { if (phase !== 'fin') for (const c of choses) { const q = ou(c); if (c.brule < 1 && hypot(q[0] - p[0], q[1] - p[1], q[2] - p[2]) < rayon + 1) { c.brule = min(1, c.brule + 0.25); lots[c.lot].teindre(c.i, c.teinte, c.brule); } } }),
    bus.sur('eclair', ({ p }) => effrayer(p)),
    bus.sur('remise', vider),
  ] : [];
  let hauteurs = new Map(); function hauteurDe(p) { const k = Math.round(p[0]) * 4096 + Math.round(p[2]); let h = hauteurs.get(k); if (h === undefined) hauteurs.set(k, h = hauteur(p[0], p[2])); return h; }

  // ——— Les oiseaux ———
  function volee() {
    const l = [], n = o.oiseaux ?? 26, poses = o.perchoirs?.length ? o.perchoirs.map(p => ({ p })) : [...nichoirs].sort((a, b) => hypot(a.p[0] - port[0], a.p[2] - port[2]) - hypot(b.p[0] - port[0], b.p[2] - port[2])).filter((_, i) => i % 2 === 0).map(c => ({ c, p: [c.p[0] + sin(c.cap) * 0.3, c.p[1] + 2.87, c.p[2] + cos(c.cap) * 0.3] }));
    for (let i = 0; i < n; i++) {
      const b = { rayon: r.entre(5, 15), haut: r.entre(-2.5, 4), tour: r.entre(0, 2 * PI), sens: i % 9 === 0 ? -1 : 1, vite: r.entre(3.6, 5.2), bat: r.entre(0, 6), taille: r.entre(0.62, 0.9), teinte: r.parmi(['blanc', 'blanc', 'creme', 'blanc', 'rose', 'ciel']), p: [0, 0, 0], v: [0, 0, 0], peur: 0, pose: i % 3 === 2 ? poses[(i - 2) / 3] : null };
      b.assis = !!b.pose; l.push(b); placer(b);
    }
    return l;
  }
  function placer(b) { if (b.assis) { b.p = [...b.pose.p]; b.v = [0, 0, 0]; b.cap = b.tour; } else { b.p = [port[0] + cos(b.tour) * b.rayon, port[1] + b.haut, port[2] + sin(b.tour) * b.rayon * 0.7]; b.v = [-sin(b.tour) * b.vite * b.sens, 0, cos(b.tour) * b.vite * b.sens]; } b.peur = 0; b.angle = 0; }
  function effrayer(p) { for (const b of oiseaux) { const d = hypot(b.p[0] - p[0], b.p[2] - p[2]); if (d > 90) continue; b.peur = max(b.peur, 5 + b.bat * 0.6); b.fuite = b.fuite ?? atan2(b.p[2] - p[2], b.p[0] - p[0]) + (b.bat - 3) * 0.22; if (b.assis) { b.assis = false; b.v = [cos(b.fuite) * 2, 4.5, sin(b.fuite) * 2]; } } }
  function voler(b, i, dt, t) {
    const v = b.v; let battre = 1, bx, by, bz;
    if (b.assis) { battre = 0; b.angle = -0.95 + 0.05 * sin(t * 2 + b.bat); if (b.pose.c?.libre) effrayer(b.p); }
    else {
      if (b.peur > 0) { b.peur -= dt; if (b.peur <= 0) b.fuite = undefined; bx = cos(b.fuite) * 10; bz = sin(b.fuite) * 10; by = b.p[1] < 24 ? 4.5 : 0; if (hypot(b.p[0], b.p[2]) > 85) bx = bz = 0; }
      else {   // une ronde autour du port, chacun son rayon
        const x = b.p[0] - port[0], z = (b.p[2] - port[2]) / 0.7, d = hypot(x, z) || 1, k = max(-1, min(1, (b.rayon - d) / 4)), h = port[1] + b.haut + sin(t * 0.35 + b.bat) * 1.4; bx = (-z / d * b.sens + x / d * k) * b.vite; bz = (x / d * b.sens + z / d * k) * b.vite; by = max(-2, min(2, h - b.p[1]));
      }
      const f = min(1, dt * (b.peur > 0 ? 2.4 : 1.5)), cap0 = atan2(v[0], v[2]); v[0] += (bx - v[0]) * f; v[1] += (by - v[1]) * f; v[2] += (bz - v[2]) * f; b.p[0] += v[0] * dt; b.p[1] += v[1] * dt; b.p[2] += v[2] * dt;
      b.cap = atan2(v[0], v[2]); let d = b.cap - cap0; if (d > PI) d -= 2 * PI; if (d < -PI) d += 2 * PI; b.vire = (b.vire ?? 0) + (max(-0.8, min(0.8, -d / dt * 0.55)) - (b.vire ?? 0)) * min(1, dt * 4);
      const plane = b.peur > 0 || v[1] > 0.4 ? 1 : max(0.12, sin(t * 0.7 + b.bat * 2)); b.bruit = (b.bruit ?? b.bat) + dt * (b.peur > 0 ? 17 : 9); b.angle = 0.12 + sin(b.bruit) * 0.72 * plane * battre;
    }
    R.set(b.assis ? -0.1 : max(-0.7, min(0.5, -atan2(v[1], hypot(v[0], v[2]) + 0.1))), b.cap, b.assis ? 0 : b.vire); nuee.placer(i, M.compose(P.fromArray(b.p), Q.setFromEuler(R), E.setScalar(b.taille))); nuee.gester(i, 0, b.angle);
  }
  oiseaux.forEach((b, i) => { nuee.teindre(i, b.teinte); voler(b, i, 1 / 60, 0); });

  /** Qui mérite le moule de près : ce que l'œil sépare à cette distance, rapporté à un champ de 46°. Six mètres de marge, pour que rien ne clignote. */
  function trier(camera) {
    const e = camera.matrixWorld.elements, k = camera.isPerspectiveCamera ? Math.tan(camera.fov * PI / 360) / camera.zoom / 0.4245 : 1;
    for (const c of choses) { const l = lots[c.lot]; if (l.toiles.length < 2) continue; const q = ou(c), pres = l.estPres(c.i), d = hypot(q[0] - e[12], q[1] + 1 - e[13], q[2] - e[14]) * k; if (pres ? d > LOIN + 3 : d < LOIN - 3) l.changer(c.i); }
  }
  if (contexte.camera) trier(contexte.camera);

  // ——— Une image ———
  const acc = [0, 0, 0], nul = [0, 0, 0]; let image = 0, tremblait = false, temps = 0;
  function avancer(dt, t = temps) {
    if (!(dt > 0)) return; temps = t + dt; image++; rue.avancer(dt, t); const s = monde?.secousse, tremble = !!s && (Math.abs(s.p[0]) + Math.abs(s.p[1]) + Math.abs(s.p[2]) > 1e-3), vent = monde?.acceleration;
    for (const c of choses) {
      if (c.corps) continue; let change = c.roule && (c.v > 0 || Math.abs(c.piquer) > 1e-3) || tremble || tremblait, but = c.but ?? 0;
      if (vent && (image + c.no) % 5 === 0) {   // l'air et l'eau : plier d'abord, partir ensuite
        acc[0] = acc[1] = acc[2] = 0; P.fromArray(c.p); nul[0] = c.p[0]; nul[1] = c.p[1] + 1; nul[2] = c.p[2];
        const a = vent(nul, null, acc, dt) ? hypot(acc[0], acc[1], acc[2]) : 0;
        if (a > SOLIDES[c.genre].tient) { liberer(c); continue; } but = c.but = a > 1 && !c.roule ? a / SOLIDES[c.genre].tient * 0.38 : 0; if (but) c.axe = atan2(-acc[2], acc[0]) + PI / 2;
      }
      if (tremble && !c.roule && c.genre !== 'kiosque') but = sin(t * 11 + c.no) * min(0.16, hypot(s.a[0], s.a[2]) * 0.012);
      if (but || c.penche) { c.penche += (but * (1 + 0.25 * sin(t * 9 + c.no)) - c.penche) * min(1, dt * 8); if (!but && Math.abs(c.penche) < 1e-3) c.penche = 0; change = true; }
      if (c.roule) lots[c.lot].gester(c.i, 0, c.roue % (2 * PI));
      if (c.genre === 'feu') lots[c.lot].gester(c.i, 3, 2 - rue.phase(c.groupe, t));
      if (change) montrer(c);
    }
    tremblait = tremble; if (contexte.camera && image % 10 === 0) trier(contexte.camera);
    for (const c of liberes) { montrer(c); if (c.roule && !c.parti && hypot(c.pose.p[0] - c.p[0], c.pose.p[2] - c.p[2]) > 3) c.parti = true; }
    oiseaux.forEach((b, i) => voler(b, i, dt, t));
  }
  /** La ville reconstruite : tout le monde à sa place. Les corps partent avec le monde s'il a déjà été vidé. */
  function vider() {
    for (const c of liberes) monde.retirer(c.corps); liberes.length = corps = 0; rue.vider(); alerte = 0; fini = true;
    for (const c of choses) { c.corps = null; c.libre = false; c.pose = null; c.ecrase = c.brule = c.penche = c.but = 0; habiller(c); } oiseaux.forEach(b => { b.fuite = undefined; b.assis = !!b.pose; placer(b); });
  }
  return { objet, avancer, vider, trier, liberer, choses, reglages: regard.reglages, etat: () => ({ choses: choses.length, corps, vehicules: rue.vehicules.length, roulent: rue.vehicules.filter(e => !e.libre && e.v > 0.2).length, calme: fini }), fermer() { regard.fermer(); abonnements.forEach(f => f()); vider(); } };
}
