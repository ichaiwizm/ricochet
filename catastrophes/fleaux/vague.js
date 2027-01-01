/* La grande vague : une vague maîtresse de papier, bien plus haute que tout le reste, dont la lèvre blanche s'enroule
   au-dessus du port ; trois rouleaux bas l'accompagnent, deux à ses pieds, un derrière. Ils passent le pont, le port, montent dans les rues en perdant leur élan, se retirent
   et laissent des bandes bleues. La cause est une seule valeur, `front` (z du premier pied) ; l'image, la poussée, les
   coups et l'eau qui reste en dépendent tous.
   Temps : la mer se creuse, les rouleaux se lèvent, avancent, montent (l'élan s'épuise), se retirent, bandes au sol. */
import * as THREE from 'three';
import { commune, habiller } from '../style/matiere.js';
import { COULEURS, hasard } from '../socle/commun.js';
import { feuilles, bribes, bout, relief, auSol } from './feuilles.js';

const FORCES = [   // hauteur au large, vitesse au quai, dernier z mouillé, eau laissée derrière le front
  { haut: 13, vite: 11, loin: -16, fond: 1.1 }, { haut: 21, vite: 13, loin: 1, fond: 1.9 }, { haut: 32, vite: 15, loin: 22, fond: 2.8 },
];
const QUAI = -45, DEPART = -74, LARGE = 20, PAS = 8.6, ROULEAUX = 4, BANDES = 17, TUILES = 14, RAD = Math.PI / 180;
const TAILLES = [0.56, 0.7, 0.86, 1];   // l'eau que chaque rouleau apporte : poussée et coups
/* Le dessin : la maîtresse est le troisième rouleau. Les autres, en part de la hauteur de la force choisie. */
const MAITRE = 2, PETITS = [[0, 0.17], [1, 0.32], [3, 0.5]], COLONNES = 30, PASM = 6, ANGLE = 112 * RAD, ARC = 20 * RAD, PUISSANCE = 2.4, RUBANS = 76, LAMBEAUX = 80, CAISSES = 9;
const mele = (a, b, f) => new THREE.Color(a).lerp(new THREE.Color(b), f), MARINE = mele(COULEURS.bleuFonce, COULEURS.bitume, 0.4), PROFOND = mele(COULEURS.bleuFonce, COULEURS.bleu, 0.35);
/* Feuilles de la maîtresse, du dos vers le creux : [part de la longueur, décalage, couleur, découpe]. */
const FEUILLETS = [
  [0.9, 0, mele(COULEURS.bleu, COULEURS.bleuFonce, 0.25), {}], [0.88, 0.18, MARINE, {}],
  [0.52, 0.42, PROFOND, { bout: 0.2, dechire: 2 }], [0.3, 0.62, mele(COULEURS.bleu, COULEURS.mer, 0.3), { bout: 0.3, dechire: 2 }], [0.14, 0.82, COULEURS.mer, { bout: 0.45, dechire: 2 }],
  [1, 0.5, COULEURS.blanc, { debut: 0.8, pied: 0.09, bout: 0.13, dechire: 2 }], [1, -0.66, COULEURS.blanc, { debut: 0.79, pied: 0.11, bout: 0.13, dechire: 2 }],
];
const BLEUS = [[COULEURS.bleu, COULEURS.mer], [PROFOND, COULEURS.bleu], [COULEURS.bleuFonce, PROFOND]];
const milieuDe = r => { const a = r.entre(-1, 1); return a * (0.45 + 0.55 * Math.abs(a)); };   // plus serré au centre
const borne = (x, a = 0, b = 1) => x < a ? a : x > b ? b : x, doux = x => (x = borne(x), x * x * (3 - 2 * x));
const tirette = x => x <= 0 ? 0 : x >= 1 ? 1 : 1 - Math.pow(1 - x, 3) * Math.cos(x * 5.5);   // monte, dépasse un peu, se cale
/** Force du jeu, de 0 à 1 (clic bref 0,3, tenu 1) → rang 0, 1, 2. */
const rang = (f = 0.6) => f < 0.45 ? 0 : f < 0.8 ? 1 : 2;

/** Hauteur d'une feuille de longueur 1 selon son enroulement : la vague garde sa taille quand la lèvre se referme. */
const STATURE = Float32Array.from({ length: 27 }, (_, k) => { const b = [0, 0]; let h = 0; for (let s = 0.2; s <= 1; s += 0.04) h = Math.max(h, bout(1, ANGLE, ARC, k * 10 * RAD, s, b, PUISSANCE)[1]); return h; });
const stature = R => { const f = borne(R / RAD / 10, 0, 25.99), k = Math.floor(f); return STATURE[k] + (STATURE[k + 1] - STATURE[k]) * (f - k); };
/** Un conteneur de carton aux flancs plissés, emporté du large. */
function caisses() {
  let g = new THREE.BoxGeometry(5.4, 2.3, 2.3, 27, 1, 1); const p = g.attributes.position;
  for (let i = 0; i < p.count; i++) { const k = Math.round((p.getX(i) + 2.7) / 0.2); if (k > 0 && k < 27 && k % 4 > 1) { p.setZ(i, p.getZ(i) * 0.9); p.setY(i, p.getY(i) * 0.95); } }
  g = g.toNonIndexed(); g.computeVertexNormals(); habiller(g, { forme: 'boite', taille: [5.4, 2.3, 2.3], matiere: 'papier' }, { graine: 5 });
  const o = new THREE.InstancedMesh(g, commune({}), CAISSES); o.castShadow = o.receiveShadow = true; o.frustumCulled = false; o.visible = false;
  const tons = [COULEURS.rouge, COULEURS.jaune, COULEURS.orange, COULEURS.vert, COULEURS.corail]; for (let i = 0; i < CAISSES; i++) o.setColorAt(i, new THREE.Color(tons[i % tons.length]));
  return o;
}

export function fleau(contexte) {
  const { scene, bus, monde, structure, ville } = contexte, r = hasard('la grande vague'), hauteurSol = relief(ville);
  const nMaitre = COLONNES * FEUILLETS.length, nRubans = nMaitre + RUBANS, nLambeaux = nRubans + LAMBEAUX, nPetits = nLambeaux + PETITS.length * 3 * LARGE, nVague = nPetits + LARGE, conteneurs = caisses(), vague = feuilles(nVague), nappe = feuilles(BANDES * TUILES), embruns = bribes(420, r);
  scene.add(vague.objet, conteneurs); auSol(scene, monde, nappe.objet, embruns.objet);
  // Hasards propres à chaque feuille, tirés une fois.
  const reste = Array.from({ length: BANDES * TUILES }, () => r() < 0.4), biais = Float32Array.from(reste, () => r.entre(-1, 1));
  const index = (rang, couche, j) => nLambeaux + (rang * 3 + couche) * LARGE + j, largeDe = (rang, j) => (j - (LARGE - 1) / 2 + (rang & 1) * 0.5) * PAS, colonne = c => (c + 0.5 - COLONNES / 2) * PASM;
  for (let c = 0; c < COLONNES; c++) FEUILLETS.forEach(([, decale, couleur, coupe], k) => { const n = c * FEUILLETS.length + k; vague.teindre(n, couleur); vague.decoupe(n, { bout: 0, bombe: 0.22, epaisseur: 0.2, puissance: PUISSANCE, graine: colonne(c) / 100, decale, ...coupe }); });
  // Longues bandes étroites le long de la courbe : dans le creux elles montent vers la lèvre, dessus elles redescendent avec elle.
  const rubans = Array.from({ length: RUBANS }, (_, i) => ({ x: ((i + 0.5) / RUBANS - 0.5) * COLONNES * PASM * 0.94 + r.entre(-1.2, 1.2), l: r.entre(0.5, 2), dos: i % 2 }));
  rubans.forEach((q, i) => { const n = nMaitre + i; vague.teindre(n, q.dos ? r.parmi([COULEURS.mer, COULEURS.ciel, COULEURS.bleuFonce]) : r.parmi([COULEURS.bleu, COULEURS.mer, COULEURS.bleu, COULEURS.ciel])); vague.decoupe(n, { debut: q.dos ? r.entre(0.3, 0.45) : r.entre(0.05, 0.3), bout: q.dos ? 0 : 0.03, epaisseur: 0.1, puissance: PUISSANCE, graine: r(), decale: q.dos ? -0.3 : 0.95 }); q.q = q.dos ? 0.8 : r.entre(0.62, 0.86); });
  const lambeaux = Array.from({ length: LAMBEAUX }, () => ({ x: milieuDe(r) * 62, ph: r(), T: r.entre(1, 1.9), vz: r.entre(5, 15), vy: r.entre(1, 8), L: r.entre(1.3, 4.4), l: r.entre(0.7, 2), tour: r.entre(-4, 4), cap: r.entre(-0.9, 0.9), s: r.entre(0.72, 0.97) }));
  lambeaux.forEach((q, i) => { const n = nRubans + i; vague.teindre(n, i % 9 ? COULEURS.blanc : COULEURS.ciel); vague.decoupe(n, { pied: 0.25, bout: 0.35, bombe: 0.15, dechire: 1.4, epaisseur: 0.06, graine: r() }); });
  const charges = Array.from({ length: CAISSES }, (_, i) => ({ x: ((i + 0.5) / CAISSES - 0.5) * 92 + r.entre(-3, 3), s: r.entre(0.14, 0.46), ph: r() * 6, cap: r.entre(-0.7, 0.7), e: r.entre(0.95, 1.25) }));
  PETITS.forEach((_, i) => { for (let j = 0; j < LARGE; j++) {
    const graine = (largeDe(i, j) + i * 37) / 100;
    for (const c of [0, 1]) { const n = index(i, c, j); vague.teindre(n, BLEUS[i][c]); vague.decoupe(n, { bout: c ? 0.25 : 0, bombe: 0.2, decale: c * 0.3, graine, epaisseur: 0.15, dechire: c ? 1.5 : 0 }); }
    const n = index(i, 2, j); vague.teindre(n, COULEURS.blanc); vague.decoupe(n, { debut: 0.74, pied: 0.12, bout: 0.1, bombe: 0.2, decale: -0.3, dechire: 1.5, epaisseur: 0.1, graine });
  } });
  for (let j = 0; j < LARGE; j++) { const n = nPetits + j; vague.teindre(n, COULEURS.blanc); vague.decoupe(n, { pied: 0.45, bout: 0.4, bombe: 0.1, dechire: 1.6, graine: largeDe(0, j) / 100 }); }
  const tons = [COULEURS.mer, COULEURS.bleu, PROFOND, COULEURS.bleu];
  for (let k = 0; k < BANDES; k++) for (let j = 0; j < TUILES; j++) { const n = k * TUILES + j; nappe.teindre(n, j === 3 + k % 7 ? COULEURS.blanc : tons[(k + (j % 5 === 2)) % 4]); nappe.decoupe(n, { pied: 0.34, bout: 0.12, bombe: 0.05, dechire: 1, epaisseur: 0.09, graine: r() }); }

  let etat = 'repos', t = 0, front = DEPART, vitesse = 0, F = FORCES[1], milieu = 0, force = 1, recul = 0, suinte = 0, frappe = 0, pousse = 0, bruitEau = 0;
  const leve = new Float32Array(ROULEAUX), pieds = new Float32Array(ROULEAUX), hauts = new Float32Array(ROULEAUX), passe = new Float32Array(BANDES), B = [0, 0, 0], file = []; let vus = [];
  /** Ce qui reste de l'élan à cette profondeur dans la ville : 1 jusqu'au quai, 0 au dernier z mouillé. */
  const elan = z => z <= QUAI ? 1 : borne((F.loin - z) / (F.loin - QUAI));
  // Le front s’élargit à mesure qu’il gagne la rive. Loin du point visé,
  // il ne reste qu’une houle basse. Même hauteur pour le dessin et la poussée.
  const crete = (x, i) => {
    const largeur = 10 + 0.62 * Math.max(0, pieds[i] - DEPART);
    const u = (x - milieu) / largeur;
    const amplitude = 1.2 + 0.085 * Math.sin(x * 0.085 + i * 1.9 + t * 0.35);
    return 0.025 + amplitude * Math.exp(-u * u);
  };
  const fleche = x => -(x - milieu) * (x - milieu) * 0.0013 + 1.1 * Math.sin(x * 0.13);
  const fond = z => F.fond * Math.sqrt(elan(z)) * (1 - doux(recul * 1.5));

  /* La maîtresse est décrite à chaque bord de colonne (pied, longueur, enroulement) : feuilles, rubans, écume, bateaux et
     conteneurs lisent tous ces quatre listes. */
  const eZ = new Float32Array(COLONNES + 1), eL = new Float32Array(COLONNES + 1), eR = new Float32Array(COLONNES + 1), eY = new Float32Array(COLONNES + 1), eC = new Float32Array(COLONNES + 1), ici = { c: 0, z: 0, L: 0, R: 0, y: 0, cap: 0 };
  const perdu = z => 0.16 + 0.84 * Math.pow(elan(z), 0.75), assise = z => -1 + (z > QUAI - 4 ? borne((z - QUAI + 4) / 5) : 0);
  function lire(x) {
    const f = borne(x / PASM + COLONNES / 2, 0, COLONNES - 0.001), k = Math.floor(f), m = f - k;
    ici.z = eZ[k] + (eZ[k + 1] - eZ[k]) * m; ici.L = eL[k] + (eL[k + 1] - eL[k]) * m; ici.R = eR[k] + (eR[k + 1] - eR[k]) * m; ici.y = eY[k] + (eY[k + 1] - eY[k]) * m; ici.c = eC[k] + (eC[k + 1] - eC[k]) * m; ici.cap = -Math.atan((eZ[k + 1] - eZ[k]) / PASM); return ici;
  }
  /** Le point de la maîtresse à la part s de sa courbe : B = [z, y, écart en x]. */
  const surMaitre = (x, s) => { lire(x); bout(ici.L, ANGLE, ARC, ici.R, s, B, PUISSANCE); B[2] = ici.c * B[0]; B[0] += ici.z; B[1] += ici.y; return B; };
  const penche = s => Math.PI - (ANGLE - ARC * s - ici.R * s ** PUISSANCE);   // de combien la paroi redresse ce qui s'y pose
  function poserMaitre() {
    const z0 = pieds[MAITRE], e = elan(z0), ferme = doux((front + 72) / 23) * (0.35 + 0.65 * e), p = perdu(z0), sol = assise(z0), sens = milieu < 0 ? 1 : -1;   // la lèvre tombe vers le cœur de la ville
    for (let k = 0; k <= COLONNES; k++) {
      const x = (k - COLONNES / 2) * PASM, d = (x - milieu) * sens, u = d / (d > 0 ? 23 : 46), H = F.haut * crete(x, MAITRE) * p;
      eR[k] = (50 + 155 * borne(ferme * 1.3 - 0.3 * Math.min(1, u * u / 3)) + 7 * Math.sin(t * 1.3 + x * 0.09)) * RAD; eL[k] = H / stature(eR[k]); eZ[k] = z0 + fleche(x) * 1.6; eC[k] = sens * 1.05 * ferme * Math.exp(-u * u * 0.8); eY[k] = sol - (1 - leve[MAITRE]) * H * 1.12;
    }
    for (let c = 0; c < COLONNES; c++) {
      const L = (eL[c] + eL[c + 1]) / 2, R = (eR[c] + eR[c + 1]) / 2, pl = (eL[c + 1] - eL[c]) / L * 1.08, pr = (eR[c + 1] - eR[c]) * 1.08, z = (eZ[c] + eZ[c + 1]) / 2, y = (eY[c] + eY[c + 1]) / 2, cap = -Math.atan((eZ[c + 1] - eZ[c]) / PASM);
      for (let k = 0; k < FEUILLETS.length; k++) { const q = FEUILLETS[k][0], w = q ** PUISSANCE; vague.poser(c * FEUILLETS.length + k, colonne(c), y, z, cap, 0, 0, L * q, PASM * 1.08, ANGLE, ARC * q, R * w, pl, pr * w); vague.coucher(c * FEUILLETS.length + k, (eC[c] + eC[c + 1]) / 2, (eC[c + 1] - eC[c]) * 1.08); }
    }
    for (let i = 0; i < RUBANS; i++) { const q = rubans[i]; lire(q.x); vague.poser(nMaitre + i, q.x, ici.y, ici.z, ici.cap, 0, 0, ici.L * q.q, q.l, ANGLE, ARC * q.q, ici.R * q.q ** PUISSANCE); vague.coucher(nMaitre + i, ici.c); }
    // Lambeaux arrachés à la lèvre : ils partent en avant, retombent, et un autre part du même endroit.
    for (let i = 0; i < LAMBEAUX; i++) {
      const q = lambeaux[i], f = (t / q.T + q.ph) % 1, a = f * q.T, n = nRubans + i, g = Math.min(1, f * 5, (1 - f) * 4) * borne(ferme * 1.6 - 0.35) * (0.5 + 0.3 * force) * leve[MAITRE]; if (g < 0.05) { vague.cacher(n); continue; }
      surMaitre(q.x + milieu * 0.6, q.s); vague.poser(n, q.x + milieu * 0.6 + B[2] + (q.cap * 3 + ici.c * 5) * a, B[1] + q.vy * a - 6.5 * a * a, B[0] + 0.5 + q.vz * a, q.cap, q.tour * a, q.cap * 0.8, q.L * g, q.l * g, 20 * RAD, 70 * RAD, 0);
    }
  }
  function poserVague() {
    for (let i = 0; i < ROULEAUX; i++) hauts[i] = F.haut * TAILLES[i] * perdu(pieds[i]) * leve[i];
    poserMaitre();
    for (let g = 0; g < PETITS.length; g++) {
      const [i, taille] = PETITS[g], z0 = pieds[i], e = elan(z0), base = F.haut * taille * perdu(z0), ferme = borne((z0 + 78) / 34) * (0.45 + 0.55 * e), va = Math.sin(t * 1.15 + i * 1.7), sol = assise(z0), devant = i < MAITRE ? 5 - 2 * i : 0;
      const roule = (60 + 170 * ferme + 8 * Math.sin(t * 1.6 + i)) * RAD;
      for (let j = 0; j < LARGE; j++) {
        const x = largeDe(g, j) + 0.55 * va, H = base * crete(x, i), a = crete(x - PAS / 2, i), b = crete(x + PAS / 2, i), L = H / 0.58, pl = (b - a) / crete(x, i) * 1.06, z = z0 + devant + fleche(x), cap = -Math.atan((fleche(x + PAS / 2) - fleche(x - PAS / 2)) / PAS), y = sol - (1 - leve[i]) * H * 1.12;
        for (let c = 0; c < 3; c++) { const q = c === 1 ? 0.5 : c ? 1 : 0.95; vague.poser(index(g, c, j), x, y, z, cap, 0, 0, L * q, PAS * 1.06, 165 * RAD, 90 * RAD * q, roule * q ** 4, pl, 0); }
        if (!g) vague.poser(nPetits + j, x, y + 0.14, z + 1.5, cap, 0, 0, 4.2 * leve[0], PAS * 1.06, 178 * RAD, 10 * RAD, 0);
      }
    }
    vague.envoyer();
  }
  /* Ce que la vague emporte : les vrais bateaux, pris au passage, et des conteneurs venus du large. */
  const Q = new THREE.Quaternion(), EU = new THREE.Euler(0, 0, 0, 'YXZ'), P = new THREE.Vector3(), U = new THREE.Vector3(), M = new THREE.Matrix4(); let pris = [];
  function emporter(dt) {
    for (let i = 0; i < CAISSES; i++) {
      const q = charges[i], x = q.x + milieu * 0.7 + 1.5 * Math.sin(t * 0.5 + q.ph), s = q.s + 0.05 * Math.sin(t * 0.9 + q.ph); surMaitre(x, s); const a = penche(s), d = 1.6 * q.e;
      conteneurs.setMatrixAt(i, M.compose(P.set(x + B[2], B[1] + Math.cos(a) * d, B[0] + Math.sin(a) * d), Q.setFromEuler(EU.set(a * 0.8 + 0.35 * Math.sin(t * 1.3 + q.ph), q.cap * 0.4, q.cap + 0.3 * Math.sin(t * 1.1 + q.ph))), U.setScalar(q.e)));
    }
    conteneurs.instanceMatrix.needsUpdate = true;
    const mer = ville?.mer, liste = mer?.bateaux; if (!liste) return;
    if (etat !== 'retrait') for (let i = 0; i < liste.length; i++) { const b = liste[i]; if (leve[MAITRE] > 0.3 && !pris.some(q => q.b === b) && Math.abs(b.p[0]) < 88 && lire(b.p[0]).z > b.p[2] - 1) pris.push({ b, n: 0, s: 0.2 + 0.3 * Math.abs(Math.sin(b.phase * 7)), x: b.p[0], dx0: b.dx, dx: 0, dz: 0, y: 0, roulis: 0, y0: b.y, r0: b.roulis }); }
    for (const q of pris) {
      const b = q.b; b.vx = b.vz = b.vy = b.vr = b.vt = 0;
      if (etat !== 'retrait') {
        q.n = Math.min(1, q.n + dt / 1.8); const k = doux(q.n), s = (q.s + 0.03 * Math.sin(t + b.phase)) * k; surMaitre(q.x, s); const a = penche(s), d = 0.5 * b.e;
        b.dx = q.dx0 + B[2] * k; b.dz = B[0] + Math.sin(a) * d - b.z0; b.y = Math.max(q.y0 + (B[1] + Math.cos(a) * d - q.y0) * k, -1.4); b.roulis = q.r0 + (a * 0.62 * Math.sign(Math.cos(b.cap) || 1) - q.r0) * k; b.tangage = 0.22 * k * Math.sin(t * 1.2 + b.phase);
        q.dx = b.dx; q.dz = b.dz; q.y = b.y; q.roulis = b.roulis;
      } else { const k = doux(recul * 1.15), x = b.p[0], z = b.p[2]; b.dx = q.dx * (1 - k); b.dz = q.dz * (1 - k); b.y = Math.max(q.y + (-1.4 - q.y) * doux(recul * 2.2), z > QUAI ? hauteurSol(x, z) + 0.1 : mer.niveau?.(x, z) ?? -1.4); b.roulis = q.roulis * (1 - k); b.tangage *= 1 - k; }
    }
  }
  function poserNappe(dt) {
    for (let k = 0; k < BANDES; k++) {
      const z = QUAI + 1.2 + k * 4, e = elan(z); if (front > z + 2 && etat !== 'retrait') passe[k] = Math.min(1, passe[k] + dt / 0.9);
      const part = borne(recul * 2.1 - (1 - (k + 1) / BANDES) * 0.9), fuite = part * part;
      for (let j = 0; j < TUILES; j++) {
        const n = k * TUILES + j, b = biais[n], x = (j - (TUILES - 1) / 2 + (k & 1) * 0.5) * 9.2, ici = hauteurSol(x, z + b), garde = reste[n] && ici > -0.5 && ici < 0.5 && e > 0.02;
        if (!passe[k] || e <= 0) { nappe.cacher(n); continue; }
        const haut = fond(z) - 0.25 + 0.1 * Math.sin(t * 2.1 + k * 0.9 + j * 0.6) * (1 - part);
        let y = haut, zz = z + fleche(x) * 0.35 + 0.9 * b - (1 - doux(passe[k])) * 7, L = 6.4, cap = 0.05 * b, pente = 0.035, roule = 0;
        if (garde) { const d = doux(part * 1.4); y = Math.max(ici + 0.07 + 0.012 * (n % 5), haut); cap += 0.24 * b * d; L -= (1.8 + 1.5 * b) * d; pente *= 1 - d; roule = -0.9 * d * Math.max(0, b); }
        else { zz -= fuite * (z - QUAI + 14); y -= fuite * 1.6; if (part >= 1) { nappe.cacher(n); continue; } }
        nappe.poser(n, x, y, zz, cap, 0, 0, L, 9.9, Math.PI + pente, 0, roule);
      }
    }
    nappe.envoyer();
  }
  /** Ce que ressent un corps : il flotte sous la surface et prend la vitesse de l'eau. */
  function champ(p, v, s, dt) {
    const x = p[0] ?? p.x, y = p[1] ?? p.y, z = p[2] ?? p.z; let surface = -1, vz = 0, vy = 0;
    if (etat !== 'retrait') for (let i = 0; i < ROULEAUX; i++) {
      const d = pieds[i] + fleche(x) + 1.5 - z, h = hauts[i] * crete(x, i), l = h * 0.75 + 2; if (d < 0 || d > l || leve[i] < 0.5) continue;
      const m = h * 0.8 * doux(d / (l * 0.45)); if (m > surface) { surface = m; vz = vitesse * (1.15 - 0.35 * d / l); vy = d < l * 0.4 ? h * 0.3 : -1; }
    }
    if (z < front && z > QUAI) { const m = fond(z); if (m > surface && m > 0.05) { surface = m; vz = etat === 'retrait' ? -7 * Math.sin(Math.PI * borne(recul * 1.2)) : vitesse * 0.45; } }
    s[0] = s[1] = s[2] = 0; if (y > surface || (surface <= -1 && z > QUAI)) return;
    const prise = Math.min(4, 0.8 / Math.max(dt, 1e-3)), sous = borne((surface - y) / 0.9);
    s[0] = (Math.sin(z * 0.3 + x) * 1.2 - (v[0] ?? v.x)) * prise * 0.5; s[1] = sous * 14 + (vy - (v[1] ?? v.y)) * prise * 0.5; s[2] = borne((vz - (v[2] ?? v.z)) * prise, -45, 45);
  }
  function heurter(dt) {
    const liste = structure?.immeubles; if (!liste) return;
    frappe -= dt;
    if (frappe <= 0) { frappe = 0.08; for (let i = 0; i < ROULEAUX; i += 1) for (const m of liste) {
      const vu = vus.find(q => q.m === m) ?? (vus.push({ m, n: 0 }), vus[vus.length - 1]), x = m.p[0] ?? m.p.x, z = m.p[2] ?? m.p.z;
      if (vu.n & (1 << i) || pieds[i] + fleche(x) < z - Math.min(m.rayon ?? 3, 5)) continue; vu.n |= 1 << i;
      const sol = hauteurSol(x, z), h = hauts[i] * crete(x, i) - Math.max(0, sol); if (h < 1.5) continue;
      file.push({ p: [x, sol + Math.min(h * 0.42, (m.hauteur ?? 6) * 0.55), z - Math.min(m.rayon ?? 3, 5) * 0.8], dir: [0, 0.12, 0.99], rayon: Math.min(7, 1.5 + h * 0.3), energie: h * (i ? 1.1 : 1.7) });
      if (m.rayon > 20) { const q = file.pop(); for (const d of [-30, 0, 30]) file.push({ ...q, p: [x + milieu + d, q.p[1], z - 2] }); }   // le pont : pris en trois endroits
    } }
    if (file.length) { const c = file.shift(); structure.frapper(c); bus.dire('eau', { p: c.p, vitesse: vitesse }); gerbe(c.p[0], c.p[1] + 1, c.p[2], 9); }   // un immeuble par image au plus
  }
  function gerbe(x, y, z, n) { for (let i = 0; i < n; i++) embruns.jeter(x + r.entre(-3, 3), y + r.entre(0, 2), z, r.entre(-4, 4), r.entre(3, 10), vitesse * r.entre(0.3, 1.1), r.entre(0.2, 0.75), r() < 0.7 ? COULEURS.blanc : COULEURS.ciel); }
  function ecumer(dt) {
    suinte += dt * (26 + 12 * force) * borne(vitesse / 8) * elan(front);
    for (; suinte > 1; suinte--) { const x = r.entre(-70, 70); surMaitre(x, r.entre(0.7, 0.95)); embruns.jeter(x + B[2], B[1], B[0], r.entre(-2, 2), r.entre(1, 6), vitesse * r.entre(0.9, 1.5), r.entre(0.25, 0.95), r() < 0.8 ? COULEURS.blanc : COULEURS.ciel); }
    bruitEau -= dt; if (bruitEau <= 0) { bruitEau = 0.25; bus.dire('eau', { p: [r.entre(-40, 40), hauts[0] * 0.5, front], vitesse }); }
    pousse -= dt; if (pousse <= 0 && front > QUAI - 14) { pousse = 0.22; for (let x = -48; x <= 48; x += 16) monde?.pousser?.({ p: [x, 1, front + 1], rayon: 9, impulsion: 0.6 * force + 0.4, montee: 0.5 }); }   // réveille ce qui dormait
  }
  function finir() { etat = 'bandes'; vitesse = 0; vague.montrer(0); conteneurs.visible = false; pris = []; monde?.champ?.('vague', null); ville?.mer?.houle?.(1); ville?.mer?.creuser?.(null); file.length = 0; bus.dire('fleau', { id: 'vague', phase: 'fin', p: [milieu, 0, F.loin] }); }
  const enCours = () => etat !== 'repos' && etat !== 'bandes';
  function vider() { if (enCours()) finir(); etat = 'repos'; nappe.montrer(0); embruns.vider(); }
  bus.sur('remise', vider);

  return {
    id: 'vague', nom: 'Grande vague', touche: '5', portee: f => [45, 60, 80][rang(f)], objets: [vague.objet, conteneurs, nappe.objet, embruns.objet],
    get actif() { return enCours(); },
    lancer({ p, force: f } = {}) {
      if (enCours()) return false;
      force = rang(f); F = FORCES[force++]; milieu = borne(p?.[0] ?? p?.x ?? 0, -35, 35); t = recul = 0; front = DEPART; vitesse = 0; etat = 'leve'; leve.fill(0); passe.fill(0); vus = []; file.length = 0;
      for (let i = 0; i < ROULEAUX; i++) pieds[i] = front - i * 7.5;
      vague.montrer(nVague); conteneurs.visible = true; pris = []; nappe.montrer(BANDES * TUILES); monde?.champ?.('vague', champ); ville?.mer?.houle?.(3);
      bus.dire('fleau', { id: 'vague', phase: 'debut', p: [milieu, 0, DEPART] }); poserVague(); emporter(0); poserNappe(0); return true;
    },
    avancer(dt, _t) {
      embruns.avancer(dt, (x, z) => z < QUAI ? -1 : hauteurSol(x, z)); if (!enCours()) return; t += dt;
      if (etat === 'leve' || etat === 'avance') {
        if (front < QUAI) { vitesse += (F.vite * doux((t - 2.6) / 2.6) - vitesse) * Math.min(1, dt * 4); if (t < 2.6) vitesse = Math.max(vitesse, 1.2); etat = t > 4 ? 'avance' : 'leve'; } else etat = 'monte';
        for (let i = 0; i < ROULEAUX; i++) leve[i] = tirette((t - 0.9 - i * 0.55) / 1.9);
        ville?.mer?.creuser?.({ z: Math.min(-52, front + 12), largeur: 16, profondeur: 0.9 * doux(t / 2) });
      }
      if (etat === 'monte') { vitesse = F.vite * Math.sqrt(elan(front)); if (elan(front) < 0.012) { etat = 'retrait'; recul = 0; ville?.mer?.houle?.(2); ville?.mer?.creuser?.(null); } }
      if (etat === 'retrait') {
        recul = Math.min(1, recul + dt / 7); vitesse = -7 * Math.sin(Math.PI * borne(recul * 1.6));
        for (let i = 0; i < ROULEAUX; i++) { leve[i] = 1 - doux(recul * 1.9 - i * 0.12); pieds[i] += vitesse * dt; }
      } else { front += vitesse * dt; for (let i = 0; i < ROULEAUX; i++) pieds[i] = front - i * (front < QUAI ? 7.5 : 7.5 - 2.2 * (1 - elan(front))); heurter(dt); if (t > 2) ecumer(dt); }
      poserVague(); emporter(dt); poserNappe(dt); if (recul >= 1) finir();
    },
    /** La mer se retire plus tôt que prévu, jamais d'un coup. */
    arreter() { if (enCours() && etat !== 'retrait') { etat = 'retrait'; recul = 0; ville?.mer?.creuser?.(null); ville?.mer?.houle?.(1); } },
    vider,
  };
}
