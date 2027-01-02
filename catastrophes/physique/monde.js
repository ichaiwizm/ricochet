/* Le monde physique : corps de carton, air, souffles, champs de force, séisme, sommeil, chutes. Tout passe par un pas fixe de 1/60 s.
   `await monde(bus, opts)`. corps(def) et statique(def) rendent le RigidBody de Rapier : `userData` = def.donnee,
   `pose` = { p, q } lissée pour l'image, à relire pour chaque corps de `bouges` après avancer(dt).
   def = { boite | tube | points | sommets+indices (statique) | parties: [{boite|tube|points, p, q, masse}], p, q, masse?, matiere,
           vitesse?, rotation?, donnee?, rapide? (projectile, suivi en continu), bloc? (morceau d'immeuble : l'appui ne freine pas sa bascule), miette? (force ou interdit le groupe des miettes) } */
import RAPIER from '../vendor/rapier.mjs';
import { apporter } from '../arrivee.js';
import { GRAVITE } from '../socle/commun.js';
import { DENSITE, prise, freiner, tourner, aireVue, masseDe } from './air.js';

const PAS = 1 / 60, NUL = [0, 0, 0], DROIT = [0, 0, 0, 1];
const SOL = 1, GROS = 2, MIETTE = 4, VIF = 8, TOUT = 0xffff;
const ADHERE = { soie: 0.45, papier: 0.5, carton: 0.65, ondule: 0.7 };
const JEU = 0.01;            // les coques sont rognées d'un centimètre : deux pièces nées collées ne se repoussent pas
const TAILLE_MIETTE = 0.7;   // en dessous, une pièce ne heurte que le sol et les grosses
const GUET = 10;             // pas entre deux mesures de déplacement
const CASE = 4;              // côté en mètres d'une case de recherche des débris posés
const FOND = -60;
/** Vecteur lisible par [0] ou par .x. */
class V extends Float64Array { constructor() { super(3); } get x() { return this[0]; } set x(a) { this[0] = a; } get y() { return this[1]; } set y(a) { this[1] = a; } get z() { return this[2]; } set z(a) { this[2] = a; } }
const lire = (d, s) => { if (s.x !== undefined) { d[0] = s.x; d[1] = s.y; d[2] = s.z; } else { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; } };
const ecrire = (s, v) => { if (s.x !== undefined) { s.x = v[0]; s.y = v[1]; s.z = v[2]; } else { s[0] = v[0]; s[1] = v[1]; s[2] = v[2]; } return s; };
const xyz = a => ({ x: a[0], y: a[1], z: a[2] }), xyzw = a => ({ x: a[0], y: a[1], z: a[2], w: a[3] });
const copier = (d, s) => { for (let k = 0; k < s.length; k++) d[k] = s[k]; };
let pret;

export async function monde(bus, { reveilles = 1200, chutes = 12, pasMax = 2, iterations = [4, 3, 2] } = {}) {
  await (pret ??= apporter('vendor/rapier.bin').then(o => RAPIER.init(o)));
  let w, lourd = false, cout = 0, figes = 0, tours = 0, rang = 0, reste = 0, temps = 0, sondage = 0, tremble = null, bouge = false;
  const fiches = new Map(), statiques = new Set(), champs = new Map(), actifs = [], bouges = [], tas = [];
  const cases = new Map(), proches = [];
  const vent = new V(), secousse = { p: new V(), v: new V(), a: new V() };
  const P = new V(), N = new V(), S = new V(), A = new V(), T = new V(), D = new V(), vec = { x: 0, y: 0, z: 0 }, quat = { x: 0, y: 0, z: 0, w: 1 };
  const coups = Array.from({ length: chutes }, () => ({ e: 0, vitesse: 0, f: null, p: [0, 0, 0] }));

  function naitre() {
    w = new RAPIER.World({ x: 0, y: -GRAVITE, z: 0 });
    w.timestep = PAS; w.integrationParameters.numSolverIterations = iterations[0];
    w.integrationParameters.contact_natural_frequency = 12;   // un chevauchement se défait lentement, sans projeter
  }

  // ——— Formes ———
  function partie(d, matiere, statique) {
    const q = d.q ?? DROIT, p = d.p ?? NUL, j = statique ? 0 : JEU, rogne = h => Math.max(h * 0.6, h - j);
    let desc, demi, aire, centre = NUL;
    if (d.sommets) { desc = RAPIER.ColliderDesc.trimesh(new Float32Array(d.sommets.flat()), new Uint32Array(d.indices), RAPIER.TriMeshFlags.FIX_INTERNAL_EDGES); demi = aire = [1, 1, 1]; }
    else if (d.tube) { const [e, h] = d.tube; demi = [e / 2, h / 2, e / 2]; aire = [e * h, Math.PI * e * e / 4, e * h]; desc = RAPIER.ColliderDesc.cylinder(rogne(h / 2), rogne(e / 2)); }
    else {
      let coins = true;
      if (d.boite) demi = d.boite.map(x => Math.max(0.005, x / 2));
      else {
        const mi = [1e9, 1e9, 1e9], ma = [-1e9, -1e9, -1e9];
        for (const s of d.points) for (let k = 0; k < 3; k++) { mi[k] = Math.min(mi[k], s[k]); ma[k] = Math.max(ma[k], s[k]); }
        demi = mi.map((m, k) => Math.max(0.005, (ma[k] - m) / 2)); centre = mi.map((m, k) => (m + ma[k]) / 2);
        coins = d.points.length >= 8 && d.points.every(s => s.every((x, k) => Math.abs(Math.abs(x - centre[k]) - demi[k]) < 1e-3));
      }
      const plein = coins ? 1 : 0.75; aire = [4 * demi[1] * demi[2] * plein, 4 * demi[0] * demi[2] * plein, 4 * demi[0] * demi[1] * plein];
      if (!coins) {
        const t = new Float32Array(d.points.length * 3); d.points.forEach((s, i) => s.forEach((x, k) => { t[3 * i + k] = centre[k] + (x - centre[k]) * rogne(demi[k]) / demi[k]; }));
        desc = RAPIER.ColliderDesc.convexHull(t);
      }
      if (coins) desc = RAPIER.ColliderDesc.cuboid(...demi.map(rogne));
      desc.coins = coins;
    }
    const c = d.points && desc.coins ? tourner(q, centre, [0, 0, 0]) : NUL, m = tourner(q, centre, [0, 0, 0]);
    desc.setTranslation(p[0] + c[0], p[1] + c[1], p[2] + c[2]).setRotation(xyzw(q)).setFriction(ADHERE[matiere] ?? 0.65).setRestitution(0.03);
    return { desc, demi, aire, q, p: [p[0] + m[0], p[1] + m[1], p[2] + m[2]], masse: d.masse };
  }
  function poser(def, statique) {
    const p = def.p ?? NUL, q = def.q ?? DROIT, matiere = def.matiere ?? 'carton';
    const parties = def.parties ? def.parties.map(d => partie(d, matiere, statique)) : [partie({ ...def, p: NUL, q: DROIT }, matiere, statique)];
    const b = statique ? (bouge ? RAPIER.RigidBodyDesc.kinematicPositionBased() : RAPIER.RigidBodyDesc.fixed()) : RAPIER.RigidBodyDesc.dynamic();
    const s = statique ? secousse.p : NUL;
    b.setTranslation(p[0] + s[0], p[1] + s[1], p[2] + s[2]).setRotation(xyzw(q));
    if (!statique) { if (def.vitesse) { lire(T, def.vitesse); b.setLinvel(T[0], T[1], T[2]); } if (def.rotation) { lire(T, def.rotation); b.setAngvel(xyz(T)); } b.setCcdEnabled(!!def.rapide); }
    let petite = false;
    if (!statique) { const t = prise(parties, 1).demi; petite = !def.rapide && (def.miette ?? (matiere === 'soie' || 2 * Math.max(...t) < TAILLE_MIETTE)); if (!petite && !def.rapide) b.setSoftCcdPrediction(0.4); }
    const groupe = statique ? SOL : def.rapide ? VIF : petite ? MIETTE : GROS, filtre = petite ? SOL | GROS | VIF : TOUT;
    const rb = w.createRigidBody(b), voulue = def.parties && def.masse && parties.every(x => x.masse) ? def.masse / parties.reduce((a, x) => a + x.masse, 0) : 1;
    for (const x of parties) {
      x.desc.setCollisionGroups((groupe << 16) | filtre);
      const m = def.parties ? x.masse && x.masse * voulue : def.masse;
      if (m) x.desc.setMass(Math.max(0.002, m)); else x.desc.setDensity(DENSITE[matiere] ?? DENSITE.carton);
      try { w.createCollider(x.desc, rb); } catch { const r = RAPIER.ColliderDesc.cuboid(...x.demi).setTranslation(...x.p).setRotation(xyzw(x.q)).setCollisionGroups((groupe << 16) | filtre).setFriction(0.65); m ? r.setMass(m) : r.setDensity(50); w.createCollider(r, rb); }   // coque refusée : sa boîte
    }
    rb.userData = def.donnee; rb.pose = { p: [...p], q: [...q] };
    if (statique) { statiques.add(rb); rb.base = [...p]; return rb; }
    rb.recomputeMassPropertiesFromColliders();
    const f = { rb, no: ++rang, caseSol: null, vif: !!def.rapide, bloc: !!def.bloc, matiere, miette: petite, ...prise(parties, rb.mass()), p: [...p], q: [...q], pa: [...p], qa: [...q],
      v: [0, 0, 0], w: [0, 0, 0], va: [0, 0, 0], ancre: [...p], ancreq: [...q], lieu: [...p], lieuq: [...q], depuis: tours, n: 0, calme: 0, fige: 0, sur: 0, retard: false, doux: 0, appui: 0, tour: -1, pret: -1, neuf: true, muet: 0, ec: 0, gain: 0 };
    f.bord = Math.max(...f.demi); rb.fiche = f; fiches.set(rb.handle, f); return rb;
  }
  function retirer(rb) {
    if (!rb) return;
    if (statiques.delete(rb)) { w.removeRigidBody(rb); return; }
    const f = rb.fiche; if (!f || fiches.get(rb.handle) !== f) return;   // déjà retiré, ou né avant un vider()
    fiches.delete(rb.handle); f.parti = true; w.removeRigidBody(rb);
    if (f.fige) sortirDuRepos(f); libererAutour(f.p, f.bord + 0.2);
    const i = bouges.indexOf(rb); if (i >= 0) bouges.splice(i, 1);
  }

  // ——— Forces ———
  function sommer(p, v, dt, corps) {   // somme des champs dans S
    S[0] = S[1] = S[2] = 0;
    for (const f of champs.values()) { A[0] = A[1] = A[2] = 0; f(p, v, A, dt, corps); S[0] += A[0]; S[1] += A[1]; S[2] += A[2]; }
  }
  function acceleration(p, v, sortie, dt = PAS) { lire(P, p); if (v) lire(N, v); else N.fill(0); sommer(P, N, dt, null); ecrire(sortie, S); return champs.size > 0; }
  /** Souffle : `impulsion` en N·s par m² de face au centre (60 lance une plaque de carton à 10 m/s). Une feuille part plus loin qu'un bloc. */
  function pousser({ p, rayon, impulsion, montee = 0.25 }) {
    lire(P, p);
    for (const f of fiches.values()) {
      if (!f.rb.isEnabled()) continue;
      D[0] = f.p[0] - P[0]; D[1] = f.p[1] - P[1]; D[2] = f.p[2] - P[2];
      const d = Math.hypot(D[0], D[1], D[2]), x = 1 - d / rayon; if (x <= 0) continue;
      const n = d > 0.05 ? 1 / d : 0; D[0] *= n; D[1] = D[1] * n + montee + (n ? 0 : 1); D[2] *= n;
      const l = 1 / Math.hypot(D[0], D[1], D[2]); D[0] *= l; D[1] *= l; D[2] *= l;
      const dv = Math.min(40, impulsion * x * Math.sqrt(x) * aireVue(f, f.q, D) / f.masse);
      if (dv < 0.15) continue;
      if (f.fige) liberer(f); f.sur = 0;
      lireVitesses(f);
      for (let k = 0; k < 3; k++) { T[k] = f.demi[k] * (((f.no * (k ? k === 1 ? 7919 : 104729 : 31337)) % 1000) / 1000 - 0.5) * 0.6; f.v[k] += dv * D[k]; }   // jamais pile au centre : la pièce tourne
      tourner(f.q, D, N, -1);
      for (let k = 0; k < 3; k++) { const a = (k + 1) % 3, b = (k + 2) % 3; S[k] = Math.max(-10, Math.min(10, f.masse * dv * (T[a] * N[b] - T[b] * N[a]) / f.inertie[k])); }
      tourner(f.q, S, S); f.w[0] += S[0]; f.w[1] += S[1]; f.w[2] += S[2];
      donner(f, true); f.calme = f.n = 0;
    }
  }
  const lireVitesses = f => { f.rb.linvel(vec); f.v[0] = vec.x; f.v[1] = vec.y; f.v[2] = vec.z; f.rb.angvel(vec); f.w[0] = vec.x; f.w[1] = vec.y; f.w[2] = vec.z; };
  const donner = (f, reveil) => { vec.x = f.v[0]; vec.y = f.v[1]; vec.z = f.v[2]; f.rb.setLinvel(vec, reveil); vec.x = f.w[0]; vec.y = f.w[1]; vec.z = f.w[2]; f.rb.setAngvel(vec, reveil); };
  const cinetique = f => { tourner(f.q, f.w, T, -1); const { v, inertie: I } = f; return 0.5 * (f.masse * (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) + I[0] * T[0] * T[0] + I[1] * T[1] * T[1] + I[2] * T[2] * T[2]); };

  function bougerSol() {
    if (!tremble && !bouge) return;
    const { p, v, a } = secousse, k = tremble ? 2 : 7;   // rappel vers la place d'origine, plus ferme une fois le séisme fini
    A[0] = A[1] = A[2] = 0; tremble?.(p, v, A, PAS);
    let fini = !tremble;
    for (let i = 0; i < 3; i++) {
      a[i] = A[i] - 2 * k * (tremble ? 0.3 : 1) * v[i] - k * k * p[i]; v[i] += a[i] * PAS;
      const b = p[i] + v[i] * PAS, c = Math.max(-0.6, Math.min(0.6, b)); if (b !== c) v[i] = 0; p[i] = c;
      if (Math.abs(p[i]) > 1e-3 || Math.abs(v[i]) > 1e-2) fini = false;
    }
    if (!bouge) { bouge = true; for (const s of statiques) s.setBodyType(RAPIER.RigidBodyType.KinematicPositionBased, false); }
    if (fini) { p.fill(0); v.fill(0); a.fill(0); bouge = false; }
    for (const s of statiques) {
      vec.x = s.base[0] + p[0]; vec.y = s.base[1] + p[1]; vec.z = s.base[2] + p[2];
      if (fini) { s.setTranslation(vec, false); s.setBodyType(RAPIER.RigidBodyType.Fixed, false); } else s.setNextKinematicTranslation(vec);
      s.pose.p[0] = vec.x; s.pose.p[1] = vec.y; s.pose.p[2] = vec.z;
    }
    // Un corps posé suit le sol : au-delà de ce que le frottement tient, il se réveille et glisse.
    if (Math.hypot(a[0], a[2]) > 1.5 || Math.abs(a[1]) > 3) for (const f of fiches.values()) if ((f.no + tours) % 8 === 0 && dort(f)) reveiller(f);
  }

  // ——— Un pas ———
  const noter = h => { const f = fiches.get(h); if (f && !f.fige) actifs.push(f); };   // Rapier garde un corps figé dans sa liste
  function pas() {
    bougerSol();
    if (champs.size) {   // les endormis, un huitième à la fois
      sondage = (sondage + 1) % 8; N.fill(0);
      for (const f of fiches.values()) if (f.no % 8 === sondage && dort(f)) { copier(P, f.p); sommer(P, N, PAS, f.rb); if (S[0] * S[0] + S[1] * S[1] + S[2] * S[2] > 6.25) reveiller(f); }
    }
    if (figes && tours % 6 === 3 && actifs.length < reveilles / 3) { let n = 30; for (const f of fiches.values()) if (f.fige && !f.sur && f.fige < tours) { liberer(f); f.sur = 1; f.doux = tours + 40; if (!--n) break; } }   // vérification, par petits paquets
    actifs.length = 0; w.islands.forEachActiveRigidBodyHandle(noter);
    for (const f of actifs) {
      const { v, w: o } = f; lireVitesses(f);
      if (champs.size) { copier(P, f.p); copier(N, v); sommer(P, N, PAS, f.rb); v[0] += S[0] * PAS; v[1] += S[1] * PAS; v[2] += S[2] * PAS; }
      freiner(f, f.q, v, o, vent, PAS);
      if (f.appui) {   // l'appui dissipe ; un bloc d'immeuble garde tout son élan pour basculer
        const c = f.calme, pose = c >= (f.bloc ? 6 : f.miette ? 1 : 2), a = pose ? 0.5 : f.bloc ? 1 : c ? 0.9 : 0.97, b = pose ? 0.5 : 1;
        for (let k = 0; k < 3; k++) { o[k] *= a; v[k] *= b; }
      }
      const n = Math.hypot(v[0], v[1], v[2]), m = Math.hypot(o[0], o[1], o[2]);
      if (figes && n > 3 && f.masse > 8 && (tours + f.no) % 2 === 0) { for (let k = 0; k < 3; k++) T[k] = f.p[k] + v[k] * 0.05; libererAutour(T, f.bord + 0.15); }   // ce qu'elle va heurter doit pouvoir céder
      if (n > 90) for (let k = 0; k < 3; k++) v[k] *= 90 / n;
      if (m > 25) for (let k = 0; k < 3; k++) o[k] *= 25 / m;
      donner(f, false); copier(f.va, v); f.va[1] -= GRAVITE * PAS; v[1] = f.va[1]; f.ec = cinetique(f); f.pret = tours + 1;
      copier(f.pa, f.p); copier(f.qa, f.q);
    }
    w.integrationParameters.numSolverIterations = iterations[actifs.length > 700 ? 2 : actifs.length > 350 ? 1 : 0];   // la foule se calcule plus vite, le reste plus juste
    w.step(); temps += PAS; tours++;
    actifs.length = 0; w.islands.forEachActiveRigidBodyHandle(noter);
    let perdu = 0, gagne = 0;
    for (const f of actifs) {
      f.neuf = f.pret !== tours;   // né ou réveillé pendant ce pas : rien à comparer
      if (f.neuf) { copier(f.pa, f.p); copier(f.qa, f.q); f.calme = f.n = 0; }
      f.tour = tours; f.rb.translation(vec); f.p[0] = vec.x; f.p[1] = vec.y; f.p[2] = vec.z; f.rb.rotation(quat); f.q[0] = quat.x; f.q[1] = quat.y; f.q[2] = quat.z; f.q[3] = quat.w;
      lireVitesses(f); const e = f.neuf ? 0 : cinetique(f) - f.ec; f.gain = e; if (e > 0) gagne += e; else perdu -= e;
    }
    // Un choc ne crée pas d'énergie : ce que les uns gagnent, d'autres l'ont perdu. Le surplus vient d'un chevauchement, on l'ôte.
    const garde = !bouge && gagne > perdu + 1e-6 ? perdu / gagne : 1;
    for (const f of actifs) {
      if (garde < 1 && f.gain > 1e-4) { const k = Math.sqrt((f.ec + f.gain * garde) / (f.ec + f.gain)); for (let i = 0; i < 3; i++) { f.v[i] *= k; f.w[i] *= k; } donner(f, false); }
      if (f.doux > tours) {   // rendu d'office : il peut tomber, pas gicler
        const a = Math.hypot(f.v[0], f.v[1], f.v[2]), b = Math.hypot(f.va[0], f.va[1], f.va[2]) + 0.1; if (a > b) { for (let i = 0; i < 3; i++) f.v[i] *= b / a; donner(f, false); }
      }
      juger(f);
    }
    if (actifs.length > reveilles && tours % 6 === 0) calmer(actifs.length - reveilles);
  }
  const ecart = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]), tourne = (q, b) => 2 * Math.sqrt(Math.max(0, 1 - (q[0] * b[0] + q[1] * b[1] + q[2] * b[2] + q[3] * b[3]) ** 2));
  function juger(f) {
    if (f.neuf) { copier(f.va, f.v); f.appui = 0; }
    const dx = f.v[0] - f.va[0], dy = f.v[1] - f.va[1], dz = f.v[2] - f.va[2], choc = Math.hypot(dx, dy, dz);
    f.appui = choc > 0.03 ? 6 : Math.max(0, f.appui - 1);
    if (choc > 0.6 && -f.gain > 0.05 && temps > f.muet) retenir(f, -f.gain, choc, dx, dy, dz);
    if (figes && choc > 1.5 && !f.miette && tours - f.depuis < 60) libererAutour(f.p, f.bord);
    if (f.p[1] < FOND) { f.rb.setEnabled(false); return; }
    if (++f.n < GUET) return;
    f.n = 0;   // le déplacement réel juge le repos, pas la vitesse : un tremblement sur place n'empêche pas de dormir
    const a = f.ancre, b = f.ancreq, q = f.q, bord = f.bord, d = ecart(f.p, a), angle = tourne(q, b);
    if (ecart(f.p, f.lieu) + tourne(q, f.lieuq) * bord > 0.25) { copier(f.lieu, f.p); copier(f.lieuq, q); f.depuis = tours; }
    copier(a, f.p); copier(b, q);
    f.calme = f.appui && d + angle * bord < (f.miette ? 0.03 : 0.01) ? f.calme + 1 : 0;
    if (d > 0.15) f.sur = 0;   // elle est vraiment repartie : son appui sera revérifié
    const coince = f.appui && tours - f.depuis > (f.bloc ? 300 : 150);   // serré entre deux autres, il remue sans aller nulle part
    if (!tremble && !f.vif && !champs.size && coince) { figer(f); f.sur = 1; }
    else if (!tremble && !f.vif && f.calme >= (f.bloc ? 7 : f.miette ? 2 : 3) && (f.calme > 9 || appuiCalme(f))) { figer(f); f.sur = 1; }
  }
  /* Le repos. Endormir un seul corps au milieu d'un tas réveillé fausse ses contacts dans Rapier (les voisins s'y enfoncent puis giclent),
     et Rapier n'endort un tas qu'entier. Un corps posé est donc figé : il porte comme le sol et ne coûte plus rien. Un souffle, un champ, un
     séisme, une grosse pièce qui arrive ou un voisin retiré le rend au mouvement. On ne fige que ce dont les voisins sont calmes aussi.
     Trop de corps réveillés : on fige d'abord les plus petits et les plus lents, jamais une pièce en l'air (elle doit
     toucher pendant ce pas), et par paquets pour qu'une limite abaissée en pleine partie ne se voie pas ; ceux-là sont
     rendus une fois d'office, dès qu'il y a de la place, pour vérifier leur appui. */
  // Seuls les débris figés ne changent plus de place. Une grande pièce agrandit
  // la portée de sa case, même si elle dépasse sur plusieurs cases voisines.
  function figer(f) {
    if (f.fige) return;   // juger et calmer peuvent retenir la même pièce au même pas
    const x = Math.floor(f.p[0] / CASE), z = Math.floor(f.p[2] / CASE), cle = x + ':' + z;
    let c = cases.get(cle);
    if (!c) { c = { x: (x + 0.5) * CASE, z: (z + 0.5) * CASE, marge: 0, pieces: new Set() }; cases.set(cle, c); }
    c.marge = Math.max(c.marge, CASE / 2 + f.bord); c.pieces.add(f); f.caseSol = cle;
    f.fige = tours + 180 + f.no % 120; figes++; f.rb.setBodyType(RAPIER.RigidBodyType.Fixed, false);
  }
  function sortirDuRepos(f) {
    const c = cases.get(f.caseSol); c.pieces.delete(f); if (!c.pieces.size) cases.delete(f.caseSol);
    f.caseSol = null; f.fige = 0; figes--;
  }
  let remue = false; const voisin = c => { const g = c.parent()?.fiche; if (g && !g.fige && !g.calme && !g.rb.isSleeping()) remue = true; };
  function appuiCalme(f) { remue = false; for (let i = 0, n = f.rb.numColliders(); i < n && !remue; i++) w.contactPairsWith(f.rb.collider(i), voisin); return !remue; }
  function calmer(trop) {
    tas.length = 0;
    for (const f of actifs) if (f.appui === 6 && !f.vif && !(f.bloc && f.calme < 6)) { const n = f.v[0] * f.v[0] + f.v[1] * f.v[1] + f.v[2] * f.v[2]; if (n < (f.miette ? 1 : 0.1)) { f.note = f.masse * (0.02 + n) / (1 + f.calme); tas.push(f); } }
    tas.sort((a, b) => a.note - b.note || a.no - b.no);
    for (let i = 0, n = Math.min(trop, 80, tas.length); i < n; i++) figer(tas[i]);
  }
  function liberer(f) { sortirDuRepos(f); f.doux = 0; f.rb.setBodyType(RAPIER.RigidBodyType.Dynamic, true); f.calme = f.n = 0; f.depuis = tours; }
  function atteint(f, p, rayon) {
    const d = rayon + f.bord, q = f.p;
    return Math.abs(q[0] - p[0]) < d && Math.abs(q[2] - p[2]) < d && Math.abs(q[1] - p[1]) < d && ecart(q, p) < d;
  }
  const parNumero = (a, b) => a.no - b.no;
  function libererAutour(p, rayon) {
    if (!figes) return;
    for (const c of cases.values()) {
      if (Math.abs(c.x - p[0]) > rayon + c.marge || Math.abs(c.z - p[2]) > rayon + c.marge) continue;
      for (const g of c.pieces) if (atteint(g, p, rayon)) proches.push(g);
    }
    // Rapier reçoit les réveils dans l'ordre de création, comme dans fiches.
    if (proches.length > 1) proches.sort(parNumero);
    for (const g of proches) { g.sur = 0; liberer(g); }
    proches.length = 0;
  }
  const dort = f => f.fige > 0 || f.rb.isSleeping(), reveiller = f => { f.fige ? liberer(f) : f.rb.wakeUp(); f.calme = f.n = f.sur = 0; };
  function retenir(f, e, vitesse, x, y, z) {   // les plus forts de l'image
    let c = coups[0]; for (const k of coups) if (k.e < c.e) c = k;
    if (e <= c.e) return;
    f.muet = temps + 0.12; T[0] = -x; T[1] = -y; T[2] = -z; tourner(f.q, T, T, -1);   // le coin qui a touché est du côté du coup
    for (let k = 0; k < 3; k++) T[k] = f.centre[k] + (Math.abs(T[k]) > 0.15 * vitesse ? Math.sign(T[k]) * f.demi[k] : 0);
    tourner(f.q, T, T); c.e = e; c.vitesse = vitesse; c.f = f; for (let k = 0; k < 3; k++) c.p[k] = f.p[k] + T[k];
  }

  const R = [0, 0, 0, 1];
  function meler(a, b, x, s) {   // rotation entre a et b, rangée dans s
    const g = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0 ? -1 : 1; let n = 0;
    for (let k = 0; k < 4; k++) { s[k] = a[k] * g * (1 - x) + b[k] * x; n += s[k] * s[k]; }
    n = 1 / Math.sqrt(n); for (let k = 0; k < 4; k++) s[k] *= n;
  }
  function avancer(dt) {
    reste += Math.abs(dt - PAS) < 0.002 ? PAS : Math.max(0, dt);   // l'écran bat à 60 : pas d'image à zéro ou deux pas
    const a0 = performance.now(), debut = tours;
    let n = Math.floor(reste / PAS + 1e-6);
    const permis = lourd ? 1 : pasMax; if (n > permis) { n = permis; reste = n * PAS; }   // une image en retard ralentit, elle ne s'emballe pas
    for (let i = 0; i < n; i++) { pas(); reste -= PAS; }
    reste = Math.max(0, reste); const x = Math.min(1, reste / PAS);
    if (n) { bouges.length = 0; for (const f of fiches.values()) if (f.tour > debut || f.retard) bouges.push(f.rb); }
    for (const rb of bouges) {
      const { p, q } = rb.pose, f = rb.fiche, y = f.tour < tours || dort(f) ? 1 : x;
      let d = 0; for (let k = 0; k < 3; k++) { R[k] = f.pa[k] + (f.p[k] - f.pa[k]) * y - p[k]; d += R[k] * R[k]; }
      d = Math.sqrt(d);   // l'image ne va pas plus vite que le corps : un chevauchement qui se défait se rattrape en glissant d'un centimètre par image
      const permis = 0.012 + 1.2 * PAS * Math.max(1, n) * Math.max(Math.hypot(f.v[0], f.v[1], f.v[2]), Math.hypot(f.va[0], f.va[1], f.va[2])), m = d > permis && d < 1 ? permis / d : 1;
      f.retard = m < 1; for (let k = 0; k < 3; k++) p[k] += R[k] * m;
      meler(f.qa, f.q, y, R); meler(q, R, m, q);
    }
    if (n) { api.mesure.ms = (performance.now() - a0) / n; cout += (api.mesure.ms - cout) * 0.15; lourd = cout > (lourd ? 22 : 25);   // au-delà, deux pas à la fois feraient tomber l’image sous vingt par seconde
       api.mesure.reveilles = actifs.length; api.mesure.corps = fiches.size; api.mesure.poses = figes; }
    for (const c of coups) if (c.e > 0) { const { f } = c, e = c.e; c.e = 0; c.f = null; if (!f.parti) bus.dire('chute', { p: [...c.p], masse: f.masse, vitesse: c.vitesse, matiere: f.matiere, energie: e, corps: f.rb }); }
  }
  function vider() {
    fiches.clear(); statiques.clear(); champs.clear(); cases.clear(); actifs.length = bouges.length = tas.length = proches.length = 0; for (const c of coups) { c.e = 0; c.f = null; }
    tremble = null; bouge = false; for (const k of ['p', 'v', 'a']) secousse[k].fill(0); vent.fill(0); figes = tours = rang = reste = temps = sondage = 0;
    w.free(); naitre();   // un monde neuf : aucune fuite, et le même coup redonne la même chute
  }

  naitre();
  const api = {
    /** Limite de corps réveillés, modifiable en cours de partie : monde.reveilles = 700. */
    get reveilles() { return reveilles; }, set reveilles(n) { if (Number.isFinite(n)) reveilles = Math.max(50, Math.round(n)); },
    RAPIER, get w() { return w; }, get t() { return temps; }, bouges, vent, secousse, mesure: { ms: 0, reveilles: 0, corps: 0 }, masse: masseDe,
    /** Secondes de jeu que cette image peut calculer. Le reste du jeu avance d'autant, pour rester au pas des débris. */
    permis: dt => Math.min(dt, (lourd ? 1 : pasMax) * PAS),
    corps: def => poser(def, false), statique: def => poser(def, true), retirer, vider, pousser, avancer,
    /** Rend un corps posé au mouvement, à appeler avant de lui donner une vitesse. Sans effet sur un statique ou un corps retiré. */
    reveiller(rb) { const f = rb?.fiche; if (f && fiches.get(rb.handle) === f) reveiller(f); },
    /** Rend au mouvement tout ce qui repose près de p : à appeler quand un appui disparaît sans passer par retirer(). */
    liberer(p, rayon) { lire(P, p); for (const f of fiches.values()) if (atteint(f, P, rayon) && dort(f)) reveiller(f); },
    champ(id, f) { f ? champs.set(id, f) : champs.delete(id); },
    secouer(f) { tremble = f ?? null; },
    acceleration, air(p, v, sortie) { acceleration(p, v, sortie); return sortie; },
    sol(sortie) { ecrire(sortie, secousse.a); return bouge; },
    donnee: collider => collider?.parent()?.userData,
  };
  return api;
}
