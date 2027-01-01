/* Les immeubles qui tiennent, plient, cèdent et s'écroulent.
   Intact, un immeuble est un seul corps fixe. Touché, il devient un graphe : des morceaux (pièces du Plan, puis leurs
   éclats) et des liens. charge.js dit quel effort passe dans chaque lien ; un lien trop chargé s'use, plie, puis lâche, et
   sa charge passe aux autres. Ce qui n'est plus relié au sol part en groupe rigide, qui se casse à son tour en touchant.
   Le travail est étalé : chaque image a un temps compté pour le calcul et pour les déchirures, le reste attend la suivante. */
import { hasard, GRAVITE } from '../socle/commun.js';
import { Reseau, masse } from './charge.js';
import { dechirer as dechirerVrai, froisser as froisserVrai } from './dechirure.js';

const R = {
  calcul: 3,               // ms par image pour le report de charge, tous immeubles réunis
  dechire: 4,              // ms par image pour déchirer ; une pièce au moins, les autres attendent entières
  eclats: 3200,            // au-delà, les pièces se détachent entières
  marge: [2.2, 4.5],       // résistance d'un lien, en multiples de l'effort qu'il porte au repos
  cede: 0.3,               // s : temps que met un lien chargé au double de sa résistance pour lâcher
  ecroule: 0.6,            // résistance restante d'un immeuble entamé, après `duree` s
  duree: 4,
  choc: 0.12,              // s : durée d'un arrêt contre un obstacle
  seuil: 2.5,              // m/s perdus d'un coup : en dessous, rien ne casse
  ampleur: 2.2,            // le pli montré, en multiples du pli calculé
  bloc: 12,                // à partir de ce nombre de pièces, un groupe écrase les débris au lieu de s'y poser
  ecrase: 4,               // poids ressenti par la tranche où un bloc appuie, en multiples du vrai
  tranche: 0.45,           // m : épaisseur écrasée de part et d'autre du contact
  penche: 0.35,            // rad/s : bascule d'un bloc vers le côté abîmé quand il se détache
  retrait: 0.04,           // m : jeu autour d'un morceau libre, qui naît collé à ses voisins
  // Grandes tours seulement :
  grande: 14,              // m : hauteur à partir de laquelle un immeuble se défait en tranches et en pans
  fend: [22, 82],          // énergie d'un coup qui n'entame rien, et de celui qui abat la tour
  reserve: 2,              // résistance ajoutée autour du trou d'un petit coup
  plie: 1.2,               // s : temps que l'arrière tient encore après un gros coup
  coeur: 2.3,              // m : rayon le plus grand où un coup met en miettes
  etage: 3.2,              // m : hauteur visée d'une tranche
  descente: [1.3, 0.55],   // s : attente avant que la tranche sous le choc cède, puis entre deux tranches
  ouvre: 3.2,              // m/s : un pan de façade s'écarte de la tour quand sa tranche s'ouvre
  ecrasee: 0.9,            // s : après son départ, une tranche du bas s'aplatit et s'ouvre
  bascule: 0.7,            // rad/s : le haut pivote sur l'arrière avant de descendre
};

/* Petits calculs de poses. */
const tourner = (q, x, y, z, s) => { const [a, b, c, w] = q, u = 2 * (b * z - c * y), v = 2 * (c * x - a * z), t = 2 * (a * y - b * x); s[0] = x + w * u + b * t - c * v; s[1] = y + w * v + c * u - a * t; s[2] = z + w * t + a * v - b * u; return s; };
const detourner = (q, x, y, z, s) => tourner([-q[0], -q[1], -q[2], q[3]], x, y, z, s);
const mul = (a, b, s) => { const [x, y, z, w] = a, [i, j, k, l] = b; s[0] = w * i + x * l + y * k - z * j; s[1] = w * j - x * k + y * l + z * i; s[2] = w * k + x * j - y * i + z * l; s[3] = w * l - x * i - y * j - z * k; return s; };
const borner = (x, a, b) => Math.min(b, Math.max(a, x));
const ecart = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
const T = [0, 0, 0], D = [0, 0, 0], A = [0, 0, 0], V0 = [0, 0, 0];

/** Forme de collision d'une pièce de Plan. */
function volume(q) {
  if (q.forme === 'tube') return { tube: q.taille, demi: [q.taille[0] / 2, q.taille[1] / 2, q.taille[0] / 2] };
  const demi = q.taille.map(v => v / 2);
  return q.contour ? { points: q.contour.flatMap(([x, y]) => [[x, y, -demi[2]], [x, y, demi[2]]]), demi } : { boite: q.taille, demi };
}
/** La même forme, un peu rognée pour naître libre contre ses voisins. */
function rognee(v) {
  const k = d => Math.max(d * 0.7, d - 2 * R.retrait);
  if (v.boite) return { boite: v.boite.map(k) };
  if (v.tube) return { tube: v.tube.map(k) };
  const s = v.demi.map(d => k(2 * d) / (2 * d || 1)); return { points: v.points.map(p => [p[0] * s[0], p[1] * s[1], p[2] * s[2]]) };
}

export function structure(monde, assemblage, bus, { dechirer = dechirerVrai, froisser = froisserVrai, reglages, horloge = () => performance.now(), detail = false } = {}) {
  if (reglages) Object.assign(R, reglages);
  const immeubles = [], groupes = new Set(), file = [], parCollider = new Map();
  // Où passe le temps de l'image en cours, en ms. `corps` et `dechirer` sont comptés aussi dans l'étape qui les appelle ; `corps` seulement avec `detail`, car le mesurer coûte.
  const mesure = { chocs: 0, ouvrir: 0, detacher: 0, porter: 0, montrer: 0, dechirer: 0, corps: 0 };
  const chrono = (nom, f) => { if (!detail && nom === 'corps') return f(); const a = horloge(), r = f(); mesure[nom] += horloge() - a; return r; };
  let t = 0, oscille = null, nEclats = 0, tourDeRole = 0, liensDits = 0, des = hasard('structure');

  /* ---------- Morceaux et liens ---------- */
  function morceau(im, id, piece, vol, m, p, q, fixe) {
    const n = { im, id, piece, vol, masse: m, p0: [...p], q0: [...q], p: [...p], q: [...q], fixe, sol: false, groupe: null, lp: [0, 0, 0], lq: [0, 0, 0, 1], liens: [], eclat: false, corps: null, collider: null, usure: 0, brule: 0, elan: null, parti: false, vu: new Float64Array(6) };
    n.i = im.res.noeud(...p, m, false); im.noeuds.push(n); im.parId.set(id, n); return n;
  }
  function lier(im, a, b, p, force, pli, pb) { const l = im.res.lien(a.i, b.i, p, force, pli, pb); a.liens.push(l); b.liens.push(l); return l; }
  /** Où est ce lien maintenant ? Il suit son morceau `a`. */
  function pointLien(im, l, s) { const r = im.res, n = im.noeuds[r.a[l]]; detourner(n.q0, r.p[l * 3] - n.p0[0], r.p[l * 3 + 1] - n.p0[1], r.p[l * 3 + 2] - n.p0[2], T); tourner(n.q, T[0], T[1], T[2], s); s[0] += n.p[0]; s[1] += n.p[1]; s[2] += n.p[2]; return s; }
  function couper(im, l, dire = true) {
    const r = im.res; if (!r.vif[l]) return;
    r.vif[l] = 0; r.forme = true;
    for (const n of [im.noeuds[r.a[l]], im.noeuds[r.b[l]]]) { const k = n.liens.indexOf(l); if (k >= 0) n.liens.splice(k, 1); if (n.groupe) n.groupe.sale = true; else im.sale = true; }
    if (dire && liensDits++ < 12) bus.dire('lien', { p: pointLien(im, l, [0, 0, 0]), force: r.cap[l] });
  }
  function user(im, l, d) { const r = im.res; r.dom[l] += d; r.forme = true; if (r.dom[l] >= 1) couper(im, l); }

  /* ---------- Tranches et pans ---------- */
  /** Une grande tour se lit en tombant : elle se sépare en tranches de deux étages, en pans de façade et en un toit d'une pièce.
      Chaque morceau reçoit sa tranche (`bande`) et sa face (0 à 3, 4 pour le dedans). `choc` : hauteur du coup, qui ouvre sa tranche en pans. */
  function decouper(im, choc = null) {
    const murs = im.noeuds.filter(n => !n.parti && !n.eclat && n.demiHaut > 1.2), H = im.hauteur, base = im.p[1];
    if (!im.coupes) {
      im.coupes = [0]; const cout = y => murs.reduce((c, n) => c + (Math.min(y - n.p0[1] + n.demiHaut, n.p0[1] + n.demiHaut - y) > 0.3 ? n.masse : 0), 0);
      for (let y = 0; H - y > 10;) { let m = y + R.etage, c = 1e9; for (let d = 2.4; d < 5; d += 0.1) { const k = cout(base + y + d) + Math.abs(d - R.etage) * 2; if (k < c) { c = k; m = y + d; } } im.coupes.push(y = m); }
    }
    const rang = y => { let k = im.coupes.length - 1; while (k && y - base < im.coupes[k]) k--; return k; }, N = im.coupes.length, k0 = choc === null ? N - 2 : rang(choc), local = (n, s) => detourner(im.pose.q ?? [0, 0, 0, 1], n.p0[0] - im.p[0], 0, n.p0[2] - im.p[2], s), L = [0, 0, 0];
    im.bandes = im.coupes.map((y, k) => ({ y, pans: k < N - 1 && k <= k0 && (k0 - k) % 2 === 0, x: 0.5, z: 0.5, depart: null }));
    for (const n of murs) { const b = im.bandes[rang(n.p0[1])]; local(n, L); b.x = Math.max(b.x, Math.abs(L[0])); b.z = Math.max(b.z, Math.abs(L[2])); }
    for (const n of im.noeuds) { if (n.parti) continue; n.bande = rang(n.p0[1]); const b = im.bandes[n.bande]; local(n, L); const x = L[0] / b.x, z = L[2] / b.z; n.face = Math.max(Math.abs(x), Math.abs(z)) < 0.8 ? 4 : Math.abs(x) > Math.abs(z) ? (x > 0 ? 0 : 1) : z > 0 ? 2 : 3; }
    return k0;   // La tranche du pied reçoit aussi un choc venu d'un sol plus bas.
  }
  /** Part d'usure que prend un lien pendant la chute : presque rien dans un pan, peu dans une tranche, tout entre les deux. */
  function couture(im, l) {
    if (!im.bandes) return 1; const r = im.res, a = im.noeuds[r.a[l]], b = im.noeuds[r.b[l]]; if (a.bande !== b.bande) return 1;
    const pans = im.bandes[a.bande].pans; return a.face === b.face ? (pans && a.face === 4 ? 0.5 : 0.04) : pans ? 1 : 0.1;
  }
  const abimer = (im, l, d) => user(im, l, d * couture(im, l));
  /** Sens d'une face, dans le monde. */
  const versFace = (im, k) => tourner(im.pose.q ?? [0, 0, 0, 1], k === 0 ? 1 : k === 1 ? -1 : 0, 0, k === 2 ? 1 : k === 3 ? -1 : 0, [0, 0, 0]);
  /** Sépare une tranche du reste. `faces` : celles qui partent, toutes par défaut. */
  function lacher(im, k, faces = [0, 1, 2, 3, 4]) {
    const b = im.bandes[k], r = im.res; b.depart ??= t; im.repese = true; if (!im.actif) { im.actif = true; im.depuis = 0; }
    for (const n of im.noeuds) {
      if (!n.fixe || n.parti || n.bande !== k || n.sol || !faces.includes(n.face)) continue;
      for (const l of [...n.liens]) { const a = im.noeuds[r.a[l]], o = a === n ? im.noeuds[r.b[l]] : a; if (o.bande !== k || o.sol || (b.pans && (o.face !== n.face || (n.face === 4 && des() < 0.9)))) couper(im, l); }
      if (b.pans && n.face < 4) { const v = versFace(im, n.face); n.elan = { t, v: v.map(x => x * R.ouvre * (0.6 + 0.8 * borner((n.p0[1] - im.p[1] - b.y) / R.etage, 0, 1))) }; }
    }
    // Un pan tourné vers le choc se déchire en deux ou trois grands lambeaux.
    if (b.pans) for (const n of im.noeuds) if (n.fixe && !n.parti && !n.eclat && n.bande === k && n.demiHaut > 1.2 && faces.includes(n.face) && n.face < 4 && des() < 0.35) demander(n, [n.p[0] + des.entre(-1, 1), n.p[1] + des.entre(-0.8, 0.8), n.p[2] + des.entre(-1, 1)], versFace(im, n.face).map(x => -x), 10, 0.35, 0.6, 3);
  }
  /** Face la plus proche du côté abîmé, et la face opposée. */
  const faceVers = (im, c, s = 1) => [0, 1, 2, 3].reduce((a, k) => { const v = versFace(im, k), x = s * (v[0] * c[0] + v[2] * c[1]); return x > a[1] ? [k, x] : a; }, [0, -9])[0];

  /* ---------- Pose et remise à neuf ---------- */
  function monter(im) {
    const { plan, pose } = im, q = pose.q ?? [0, 0, 0, 1]; im.res = new Reseau(plan.pieces.length + 8, plan.liens.length + 8); im.noeuds = []; im.parId = new Map();
    Object.assign(im, { intact: true, pret: false, actif: false, sale: false, tenu: 1, tombe: 0, fragile: 0.85 + 0.3 * hasard(String(im.numero) + plan.id)(), depuis: 0, agite: false, eclats: 0, cible: false, cote: null, fente: 0, front: null, dit: false, reserve: false, champ: false, bandes: null, coupes: null, ouvre: 0, ouvertes: 0, coup: -9, tenaces: new Set(), liensPlan: [] });
    const ancres = new Set(plan.ancres); let haut = 0, M = 0;
    for (const x of plan.pieces) {
      tourner(q, x.p[0], x.p[1], x.p[2], T); const n = morceau(im, x.id, x, volume(x), x.masse ?? masse(x), [T[0] + pose.p[0], T[1] + pose.p[1], T[2] + pose.p[2]], mul(q, x.q ?? [0, 0, 0, 1], [0, 0, 0, 1]), true);
      M += n.masse; n.sol = ancres.has(x.id); im.res.fixe[n.i] = n.sol ? 1 : 0; n.demiHaut = etendue(n); haut = Math.max(haut, n.p[1] + n.demiHaut - pose.p[1]);
    }
    const monde3 = v => { tourner(q, v[0], v[1], v[2], T); return [T[0] + pose.p[0], T[1] + pose.p[1], T[2] + pose.p[2]]; };
    for (const l of plan.liens) {
      const a = im.parId.get(l.a), b = im.parId.get(l.b); if (!a || !b || a === b) { im.liensPlan.push(-1); continue; }
      im.liensPlan.push(l.hauban ? lier(im, a, b, monde3(l.haut), l.force, 0, monde3(l.bas)) : lier(im, a, b, monde3(l.p), l.force, l.genre === 'pli' ? 0.15 : 1));
      if (l.tenace) im.tenaces.add(im.liensPlan.at(-1));
    }
    im.masse = M; im.hauteur = haut; im.rayon = Math.max(...im.noeuds.map(n => ecart(n.p, [pose.p[0], pose.p[1] + haut / 2, pose.p[2]]) + Math.hypot(...n.vol.demi))); im.centre = [pose.p[0], pose.p[1] + haut / 2, pose.p[2]];
    im.res.K = M * GRAVITE * 2;
    trierLibres(im);            // une pièce que rien ne relie au sol ne doit pas bloquer le calcul
    if (im.repos) { im.res.cap.set(im.repos.cap); im.res.u.set(im.repos.u); im.res.u0.set(im.repos.u); im.pret = true; } else peser(im);
    ancrer(im);
  }
  /** Le corps fixe d'un immeuble intact : un collider par pièce, un seul corps. */
  function ancrer(im) {
    im.corps = monde.statique({ parties: im.noeuds.map(n => ({ boite: n.vol.boite, tube: n.vol.tube, points: n.vol.points, p: n.p, q: n.q })), p: V0, q: [0, 0, 0, 1], matiere: 'carton', donnee: { immeuble: im } });
    im.noeuds.forEach((n, i) => { n.corps = im.corps; n.collider = im.corps.collider(i); parCollider.set(n.collider.handle, n); });
  }
  const etendue = n => { let h = 0; for (let k = 0; k < 3; k++) { T.fill(0); T[k] = n.vol.demi[k]; tourner(n.q, T[0], T[1], T[2], D); h += Math.abs(D[1]); } return h; };
  function poser(plan, pose) {
    const im = { numero: immeubles.length, plan, pose: { p: [...pose.p], q: [...(pose.q ?? [0, 0, 0, 1])] }, p: [...pose.p], poignee: assemblage.ajouter(plan, pose) };
    im.pose = Object.assign((id, s = { p: [0, 0, 0], q: [0, 0, 0, 1] }) => { const n = im.parId.get(id); if (!n || n.parti) return null; for (let k = 0; k < 4; k++) { if (k < 3) s.p[k] = n.p[k]; s.q[k] = n.q[k]; } return s; }, im.pose);
    im.tient = k => im.liensPlan[k] >= 0 && im.res.vif[im.liensPlan[k]] === 1;
    monter(im); immeubles.push(im); return im;
  }
  let w = monde.w;
  /** monde.vider() a refait un monde vide : les immeubles y retrouvent leur corps. */
  function suivreMonde() {
    if (monde.w === w) return; w = monde.w; parCollider.clear();
    for (const g of groupes) for (const n of g.l) n.groupe = n.corps = n.collider = null;
    groupes.clear(); file.length = 0; for (const im of immeubles) if (im.intact) ancrer(im); else neuf(im);
  }
  function neuf(im) { monter(im); im.penche = false; if (assemblage.remettre) assemblage.remettre(im.poignee); else { assemblage.retirer(im.poignee); im.poignee = assemblage.ajouter(im.plan, { p: im.p, q: im.pose.q }); } }
  function vider() {
    suivreMonde();
    for (const g of groupes) monde.retirer(g.corps);
    groupes.clear(); file.length = 0; nEclats = 0; oscille = null; des = hasard('structure');
    for (const im of immeubles) {
      if (im.intact && !im.penche) continue;
      for (const n of im.noeuds) { if (n.corps && n.corps !== im.corps && !n.groupe) monde.retirer(n.corps); if (n.collider) parCollider.delete(n.collider.handle); }
      monde.retirer(im.corps); neuf(im);
    }
  }

  /* ---------- Charge ---------- */
  function peser(im) {
    const r = im.res, f = r.f; im.agite = im.champ = false;
    const sol = !im.intact || im.pret ? monde.sol?.(A) : false, sx = sol ? A[0] : 0, sy = sol ? A[1] : 0, sz = sol ? A[2] : 0; if (sol) im.agite = im.champ = true;
    for (const n of im.noeuds) {
      const I = n.i * 6; if (!n.fixe || n.sol || n.parti) { for (let k = 0; k < 6; k++) f[I + k] = 0; continue; }
      const h = 1 + (n.p0[1] - im.p[1]) / im.hauteur; f[I] = -n.masse * sx * h; f[I + 1] = -n.masse * (GRAVITE + sy); f[I + 2] = -n.masse * sz * h;
      if (!im.intact || im.pret) { A.fill(0); if (monde.acceleration?.(n.p, V0, A, 1 / 60)) { im.agite = im.champ = true; f[I] += n.masse * A[0]; f[I + 1] += n.masse * A[1]; f[I + 2] += n.masse * A[2]; } }
      if (n.appui) { const k = Math.exp(-(t - n.appui.t) / 0.25); if (k < 0.05) n.appui = null; else { im.agite = true; for (let c = 0; c < 3; c++) f[I + c] += n.appui.f[c] * k; } }
    }
    r.neuf = true;
  }
  /** Résistance de chaque lien d'après l'effort qu'il porte quand l'immeuble est intact : aucun ne s'écroule seul. */
  function etalonner(im) {
    const r = im.res; r.efforts(); let s = 0; for (let k = 0; k < r.na; k++) s += r.effort[r.actifs[k]];
    const bas = 0.5 * s / (r.na || 1) + 20; for (let l = 0; l < r.m; l++) { const e = r.effort[l]; r.cap[l] = borner(r.force[l], Math.max(R.marge[0] * e, bas), im.tenaces.has(l) ? Infinity : Math.max(R.marge[1] * e, 3 * bas)); }
    r.u0.set(r.u); im.pret = true; im.repos = { cap: r.cap.slice(0, r.m), u: r.u.slice(0, r.n * 6) };
  }
  function reveiller(im) {
    if (!im.pret) { im.res.resoudre(3000, 0.05); etalonner(im); }
    im.intact = false; if (!im.actif) { im.actif = true; im.depuis = 0; } if (!im.bandes && im.hauteur >= R.grande) decouper(im);
  }
  /** Les liens trop chargés s'usent, donc plient, puis lâchent. Rend vrai tant que quelque chose cède. */
  function ceder(im, dt) {
    const r = im.res; r.efforts(); let bouge = false; let k = im.fragile;
    // Une tour percée par un petit coup reporte sa charge autour du trou ; le feu, le vent et le sol, eux, la trouvent telle qu'elle est.
    if (im.reserve && !im.champ) k *= 1 + R.reserve * Math.max(0, 1 - im.fente / 0.6, im.front ? 1.2 - (t - im.front.t) / R.plie : 0);
    if (im.tombe && !im.bandes) { const fin = R.ecroule, a = Math.min(1, (t - im.tombe) / R.duree); k *= 1 + (fin - 1) * a; if (a < 1) bouge = true; }
    for (let c = 0; c < r.na; c++) {
      const l = r.actifs[c], q = couture(im, l), x = r.effort[l] / (r.cap[l] * k * (1 - 0.5 * Math.min(1, r.dom[l]))) * (q === 1 ? 1 : q < 0.1 ? 0.2 : 0.4);
      if (x > 1) { bouge = true; user(im, l, x > 4 ? 1 : Math.min(0.6, (x - 1) * dt / R.cede + 0.02)); } else if (im.agite && x > 0.75) { bouge = true; user(im, l, (x - 0.75) * dt * 0.5); }
    }
    return bouge;
  }
  function porter(dt) {
    const N = immeubles.length, fin = horloge() + R.calcul; if (!N) return;
    const regarde = t >= (porter.la ?? 0); if (regarde) porter.la = t + 0.1;
    // Par petites tranches, pour s'arrêter à l'heure.
    const chercher = (r, precision) => { do r.resoudre(4, precision); while (!r.converge && horloge() < fin); return r.converge; };
    for (let c = 0; c < N; c++) {
      const im = immeubles[(tourDeRole + c) % N], r = im.res; if (im.pret && im.actif) im.depuis += dt;
      if (c && horloge() >= fin) continue;
      if (!im.pret) { if (chercher(r, 0.05)) etalonner(im); continue; }
      if (!im.actif) { if (regarde && remue(im)) { reveiller(im); peser(im); } else continue; }
      if (im.repese) { peser(im); im.repese = false; }
      if (!chercher(r, im.agite ? 0.08 : 0.03)) continue;
      const cede = ceder(im, Math.min(0.12, im.depuis)); im.depuis = 0; im.cible = true;
      if (cede || im.agite) im.repese = true; else im.actif = false;
    }
    tourDeRole++;
  }
  /** Un champ ou le sol tire-t-il assez fort pour qu'un immeuble au calme s'en soucie ? */
  function remue(im) {
    for (const h of [1, 0.5]) { A.fill(0); D[0] = im.centre[0]; D[1] = im.p[1] + h * im.hauteur; D[2] = im.centre[2]; if (monde.acceleration?.(D, V0, A, 1 / 60) && Math.hypot(...A) > 3) return true; }
    A.fill(0); return !!monde.sol?.(A) && Math.hypot(...A) > 3.5 * im.fragile;
  }

  /** Une tour abattue se défait de haut en bas : la tranche du choc s'ouvre en pans, le haut pivote sur ce qui reste derrière,
      puis les tranches du bas cèdent une à une sous le poids, tantôt d'un bloc, tantôt en pans qui s'ouvrent. */
  function annoncer(im, p) { if (im.dit) return; im.dit = true; bus.dire('effondrement', { immeuble: im, p, hauteur: p[1] - im.p[1] }); }
  function abattre(im, y) {
    const k0 = decouper(im, y); im.cote ??= [0, 1]; const fond = faceVers(im, im.cote, -1), l = [0, 1, 2, 3, 4].filter(k => k !== fond), suite = [[k0 < 2 ? 0.6 : 0.2, k0, l], [R.descente[0], k0, [fond]]];
    for (let k = k0 - 1, a = R.descente[0] + 0.1; k >= 0; k--, a += R.descente[1]) { suite.push([a, k]); if (k && !im.bandes[k].pans) suite.push([a + R.ecrasee, k, null]); }
    suite.sort((x, y) => x[0] - y[0]); im.front = { t, suite, y, entiere: true };
  }
  function fendre(im) {
    if (!im.bandes || im.intact) return;
    if (im.tombe && im.tenu <= 0.6 && !im.front?.entiere && t - im.tombe > 0.8) { let y = -1; for (const n of im.noeuds) if (n.fixe && !n.parti && !n.sol) y = Math.max(y, n.p0[1]); if (y > im.p[1] + 1) abattre(im, y); }
    const F = im.front; while (F?.suite.length && t - F.t >= F.suite[0][0]) { const [, k, faces] = F.suite.shift(); if (F.entiere) annoncer(im, [im.p[0], F.y, im.p[2]]); if (faces === null) { for (const g of [...groupes]) if (g.im === im && g.bloc && g.l[0].bande === k) eclore(g, true); } else lacher(im, k, faces); }
  }
  /** Ce qu'un coup ouvre dans une tour. Les murs percés par une même boule comptent pour un seul coup. */
  function entamer(im, p, E) {
    if (!im.bandes) return; im.reserve = true; const y = p[1] - im.p[1]; if (t - im.coup > 1.5) { im.avant = im.fente; im.coup = t; im.ouvre = E < R.fend[0] ? 3 : 4 + E / 12; }
    const x = borner((E - R.fend[0]) / (R.fend[1] - R.fend[0]), 0, 1) * borner((0.95 - y / im.hauteur) / 0.15, 0, 1); if (x <= 0) return;
    const f = Math.min(1, im.avant + x); if (f <= im.fente) return; im.fente = f; if (im.front?.entiere) return;
    if (f > 0.8) return abattre(im, p[1]);
    if (im.front && t - im.front.t < 1.5) return; const k = decouper(im, p[1]), face = faceVers(im, im.cote ?? [0, 1]); im.front = { t, y: p[1], entiere: false, suite: [[0.2, k, [face]]] };
    if (y < 0.5 * im.hauteur) { const fond = faceVers(im, im.cote ?? [0, 1], -1); im.front.suite.push([1.2, k, [0, 1, 2, 3, 4].filter(q => q !== fond)], [2.2, k, [fond]]); }
  }
  /** Une tranche sur deux s'ouvre en pans quand elle tombe de haut ; `force` : celles du bas, que le reste écrase, s'ouvrent toutes. */
  function eclore(g, force = false) {
    const im = g.im, k = g.l[0].bande, b = im.bandes?.[k]; if (!b || b.pans || (b.close && !force) || k >= im.bandes.length - 1 || g.l.some(n => n.bande !== k)) return;
    b.close = true; if (!force && (im.ouvertes = (im.ouvertes ?? 0) + 1) % 2 === 0) return; b.pans = true; const r = im.res, m = centre(g.l);
    for (const n of g.l) { for (const l of [...n.liens]) { const x = im.noeuds[r.a[l]], o = x === n ? im.noeuds[r.b[l]] : x; if (o.face !== n.face || (n.face === 4 && des() < 0.9)) couper(im, l); } if (n.face < 4) n.elan = { t, v: n.p.map((x, c) => c === 1 ? 0 : (x - m[c]) * 0.8) }; }
  }
  /** Le haut qui bascule d'un bloc se rompt en vol entre deux tranches. */
  function rompre(g) {
    const im = g.im; if (!im.bandes || g.l.length < R.bloc || t - (g.rompu ?? g.ne) < 0.9) return; g.rompu = t; if (Math.hypot(...g.v) < 2.5) return;
    let a = 99, b = -1; for (const n of g.l) { a = Math.min(a, n.bande); b = Math.max(b, n.bande); } if (b - a < 2) return; const m = (a + b) >> 1, r = im.res;
    for (const n of g.l) if (n.bande <= m) for (const l of [...n.liens]) { const x = im.noeuds[r.a[l]], o = x === n ? im.noeuds[r.b[l]] : x; if (o.bande > m) couper(im, l); }
  }

  /* ---------- Détachement ---------- */
  /** Parcourt les liens rigides depuis `depart`, marque et rend les morceaux atteints. */
  let passe = 0;
  function atteindre(im, depart) {
    const r = im.res, l = depart; for (const n of l) n.passe = passe;
    for (let k = 0; k < l.length; k++) for (const e of l[k].liens) { if (r.axe[e]) continue; const a = im.noeuds[r.a[e]], n = a === l[k] ? im.noeuds[r.b[e]] : a; if (n.passe !== passe && !n.parti) { n.passe = passe; l.push(n); } }
    return l;
  }
  function trierLibres(im) { passe++; atteindre(im, im.noeuds.filter(n => n.fixe && n.sol && !n.parti)); for (const n of im.noeuds) im.res.dans[n.i] = n.fixe && !n.parti && n.passe === passe ? 1 : 0; im.res.forme = true; }
  function detacher(im) {
    im.sale = false; trierLibres(im); const libres = im.noeuds.filter(n => n.fixe && !n.parti && n.passe !== passe); im.repese = true; if (!im.actif) { im.actif = true; im.depuis = 0; }
    let M = 0, gros = null;
    for (const n of libres) { if (n.passe === passe) continue; const l = atteindre(im, [n]), m = l.reduce((s, x) => s + x.masse, 0); M += m; if (m > (gros?.masse ?? 0)) gros = { masse: m, l }; for (const x of l) quitter(x); const tourne = l.find(x => x.piece.roule && !x.eclat); if (tourne) { rouler(im, l, tourne); continue; } grouper(im, l, l.length >= R.bloc && im.cote ? pivot(im, l) : null); }
    im.tenu -= M / im.masse; if (im.tenu < 1e-3) im.tenu = 0;
    if (!im.tombe && gros && (gros.masse > 0.15 * im.masse || im.tenu < 0.6)) { im.tombe = t; annoncer(im, centre(gros.l)); }
  }
  /** Un bloc part en tournant. Dans une grande tour il pivote sur son bord arrière : le haut vers le choc, les tranches du bas à droite et à gauche. */
  function pivot(im, l) {
    if (!im.bandes) return { c: centre(l), v: V0, w: [im.cote[1] * R.penche, 0, -im.cote[0] * R.penche] };
    let bas = 1e9, a = 99, b = -1; for (const n of l) { bas = Math.min(bas, n.p[1] - (n.demiHaut ?? 0.3)); a = Math.min(a, n.bande); b = Math.max(b, n.bande); }
    const c = centre(l), d = Math.hypot(...im.cote) || 1, an = a === b && b < im.bandes.length - 1 ? (a % 4 < 2 ? 1.1 : -1.1) : 0, x = (im.cote[0] * Math.cos(an) - im.cote[1] * Math.sin(an)) / d, z = (im.cote[0] * Math.sin(an) + im.cote[1] * Math.cos(an)) / d, e = Math.max(im.bandes[a].x, im.bandes[a].z), w = R.bascule * (b - a > 3 ? 0.35 : an ? 1.7 : 1);
    return { c: [c[0] - x * e, bas, c[2] - z * e], v: V0, w: [z * w, 0, -x * w] };
  }
  /** Une roue qui se détache part en roulant : rotation donnée par le Plan, vitesse qui va avec. */
  function rouler(im, l, n) {
    const w = tourner(im.pose.q, ...n.piece.roule, [0, 0, 0]), c = centre(l), r = c[1] - Math.min(...l.map(x => x.p[1]));
    grouper(im, l, { c, v: [-w[2] * r, 0, w[0] * r], w }).roule = true;
  }
  /** Un morceau fixe perd sa place dans le corps de l'immeuble. */
  function quitter(n) {
    if (n.collider) { parCollider.delete(n.collider.handle); chrono('corps', () => n.corps === n.im.corps ? monde.w.removeCollider(n.collider, true) : monde.retirer(n.corps)); }
    monde.liberer?.(n.p, Math.hypot(...n.vol.demi) + 0.2);
    for (const l of [...n.liens]) if (n.im.res.axe[l]) couper(n.im, l);
    n.fixe = n.sol = false; n.corps = n.collider = null; n.im.res.dans[n.i] = 0; n.im.res.fixe[n.i] = 0;
  }
  const centre = l => { const c = [0, 0, 0]; let m = 0; for (const n of l) { m += n.masse; for (let k = 0; k < 3; k++) c[k] += n.masse * n.p[k]; } return c.map(v => v / m); };
  /** Fait tomber d'un bloc ces morceaux reliés. `avant` : mouvement du groupe dont ils viennent. */
  function grouper(im, l, avant) {
    const c = centre(l), M = l.reduce((s, n) => s + n.masse, 0), v = [0, 0, 0], w = avant ? [...avant.w] : [0, 0, 0];
    if (avant) { const x = c[0] - avant.c[0], y = c[1] - avant.c[1], z = c[2] - avant.c[2]; v[0] = avant.v[0] + w[1] * z - w[2] * y; v[1] = avant.v[1] + w[2] * x - w[0] * z; v[2] = avant.v[2] + w[0] * y - w[1] * x; }
    for (const n of l) if (n.elan) { if (t - n.elan.t < 0.4) for (let k = 0; k < 3; k++) v[k] += n.elan.v[k] * n.masse / M; n.elan = null; }
    if (l.length === 1) for (let k = 0; k < 3; k++) w[k] += des.entre(-1, 1) * Math.min(5, 0.3 * Math.hypot(...v));
    for (const [x, max] of [[v, 40], [w, 10]]) { const d = Math.hypot(...x); if (!(d < 1e6)) x.fill(0); else if (d > max) for (let k = 0; k < 3; k++) x[k] *= max / d; }
    const pan = !!im.bandes && l.every(n => n.face < 4 && n.face === l[0].face && n.bande === l[0].bande), bloc = !pan && l.length >= R.bloc || (!!im.bandes && l.length > 2 && M > 0.01 * im.masse);
    const corps = chrono('corps', () => monde.corps({ parties: l.map(n => ({ ...rognee(n.vol), p: [n.p[0] - c[0], n.p[1] - c[1], n.p[2] - c[2]], q: n.q, masse: n.masse })), p: c, q: [0, 0, 0, 1], masse: M, matiere: l[0].piece.matiere, bloc, vitesse: v, rotation: w, donnee: { immeuble: im } }));
    // Un bloc ne se pose que sur le sol, l'immeuble et les autres blocs : le papier froissé dessous ne le porte pas.
    if (bloc) for (let i = 0; i < l.length; i++) corps.collider(i).setCollisionGroups(pan ? (2 << 16) | 1 | 8 : (16 << 16) | 1 | 8 | 16);   // un pan glisse hors de la tour : il ne porte pas la tranche qui descend
    const g = { im, corps, l, bloc, masse: M, v, w, c, sale: false, perdu: [0, 0, 0, 0], ne: t, touche: false, rayon: 0 }; (corps.userData ??= {}).groupe = g; groupes.add(g);
    l.forEach((n, i) => { n.groupe = g; n.corps = corps; n.collider = corps.collider(i); parCollider.set(n.collider.handle, n); n.lp = [n.p[0] - c[0], n.p[1] - c[1], n.p[2] - c[2]]; n.lq = [...n.q]; g.rayon = Math.max(g.rayon, Math.hypot(...n.lp)); });
    return g;
  }
  function placer(g, p, q) { for (const n of g.l) { tourner(q, n.lp[0], n.lp[1], n.lp[2], n.p); n.p[0] += p[0]; n.p[1] += p[1]; n.p[2] += p[2]; mul(q, n.lq, n.q); } }
  function vraie(g) { const p = g.corps.translation(), q = g.corps.rotation(); placer(g, [p.x, p.y, p.z], [q.x, q.y, q.z, q.w]); return [p.x, p.y, p.z]; }
  function oter(g) { for (const n of g.l) { parCollider.delete(n.collider.handle); n.groupe = n.corps = n.collider = null; } chrono('corps', () => monde.retirer(g.corps)); groupes.delete(g); }
  /** Un groupe dont des liens ont lâché devient plusieurs groupes. Ce qui n'a pas encore touché garde son élan. */
  function separer(g) {
    g.sale = false; passe++; const im = g.im, parts = [];
    for (const n of g.l) if (!n.parti && n.passe !== passe) parts.push(atteindre(im, [n]).filter(x => !x.parti));
    if (parts.length === 1 && parts[0].length === g.l.length) return;
    vraie(g); const ici = mouvement(g), avant = g.avant ? { c: ici.c, v: g.avant.v.map((x, k) => x * 0.8 + ici.v[k] * 0.2), w: g.avant.w } : ici, elan = l => g.touches && !l.some(n => g.touches.has(n)) ? avant : ici;
    // Le plus gros morceau garde son corps : on lui retire seulement ce qui s'en va.
    const gros = parts.reduce((a, b) => b.length > a.length ? b : a), garde = gros.length >= R.bloc; if (!garde) oter(g); else { for (const l of parts) if (l !== gros) alleger(g, l); g.l = gros; pousserBloc(g, elan(gros)); }
    for (const l of parts) if (!garde || l !== gros) grouper(im, l, elan(l));
  }
  const mouvement = g => { const c = g.corps.worldCom(), v = g.corps.linvel(), w = g.corps.angvel(); return { c: [c.x, c.y, c.z], v: [v.x, v.y, v.z], w: [w.x, w.y, w.z] }; };
  function alleger(g, l) { for (const n of l) { parCollider.delete(n.collider.handle); chrono('corps', () => monde.w.removeCollider(n.collider, true)); g.masse -= n.masse; n.groupe = n.corps = n.collider = null; } }
  function pousserBloc(g, m) { const x = v => ({ x: v[0], y: v[1], z: v[2] }); monde.reveiller?.(g.corps); g.corps.setLinvel(x(m.v), true); g.corps.setAngvel(x(m.w), true); g.v = [...m.v]; g.w = [...m.w]; }

  /* ---------- Déchirer ---------- */
  function demander(n, p, dir, energie, portee, loin = 0.5, parts = n.im.bandes ? 3 : 9) { if (!n.eclat && !n.parti && !n.attend && file.length < 80 && nEclats < R.eclats) { n.attend = true; let k = file.length; while (k && file[k - 1].loin > loin) k--; file.splice(k, 0, { n, p: [...p], dir: [...dir], energie, portee, loin, parts, im: n.im, res: n.im.res }); } }   // le plus près du coup d'abord
  function ouvrir({ n, p, dir, energie, portee, parts, im, res }) {
    n.attend = false; if (n.parti || im.res !== res) return;
    const g = n.groupe, r = im.res; if (g) vraie(g);
    // Dans un immeuble debout, on déchire à la place de repos : le pli s'ajoute ensuite à l'image.
    const P = g ? n.p : n.p0, Q = g ? n.q : n.q0; assemblage.bouger(im.poignee, n.id, P, Q);
    const ecl = chrono('dechirer', () => dechirer({ ...n.piece, id: n.id, p: P, q: Q, masse: n.masse }, { p, n: [-dir[0], -dir[1], -dir[2]], energie, parts, graine: n.i * 7919 + im.numero + 1 })); if (!ecl?.length) return;
    const nes = ecl.map(e => {
      const loin = ecart(e.p, p) / portee; if (loin < 1) { const entier = e; e = chrono('dechirer', () => froisser(entier, borner((1.1 - loin) * (0.25 + energie / 60), 0, 1))); }
      const demi = [0, 1, 2].map(k => Math.max(0.01, ...e.points.map(q => Math.abs(q[k])))), x = morceau(im, e.id, n.piece, { points: e.points, demi }, e.masse, e.p, e.q, n.fixe);
      x.eclat = true; x.bande = n.bande; x.face = n.face; x.donnees = e; x.loin = loin; x.brule = n.brule; x.coins = e.points.map(q => { tourner(e.q, q[0], q[1], q[2], T); return [T[0] + e.p[0], T[1] + e.p[1], T[2] + e.p[2]]; });
      x.vu.set(n.vu); if (n.fixe) { const a = e.p[0] - n.p0[0], b = e.p[1] - n.p0[1], c = e.p[2] - n.p0[2]; for (const u of [r.u, r.u0]) { const I = n.i * 6, J = x.i * 6; for (let k = 0; k < 6; k++) u[J + k] = u[I + k]; u[J] += u[I + 4] * c - u[I + 5] * b; u[J + 1] += u[I + 5] * a - u[I + 3] * c; u[J + 2] += u[I + 3] * b - u[I + 4] * a; } }
      if (n.elan || loin < 1) { const k = Math.max(0, 1.2 - loin) * (1.5 + Math.min(energie, im.bandes ? 45 : 100) * 0.09), d = Math.max(0.3, ecart(e.p, p)); x.elan = { t, v: [0, 1, 2].map(c => k * (0.55 * dir[c] + 0.6 * (e.p[c] - p[c]) / d + des.entre(-.35, .35)) + (n.elan?.v[c] ?? 0) * 0.5) }; if (energie > 8) x.elan.v[1] += k * 0.25; }
      return x;
    });
    nEclats += nes.length; const pres = (q) => { let m = null, d = 1e9; for (const x of nes) for (const c of x.coins) { const k = ecart(c, q); if (k < d) { d = k; m = x; } } return m; };
    for (const l of [...n.liens]) {
      const q = g ? pointLien(im, l, [0, 0, 0]) : [r.p[l * 3], r.p[l * 3 + 1], r.p[l * 3 + 2]], x = pres(q);
      if (g || r.axe[l] || ecart(q, p) < portee * 0.7 || x.loin < 0.8) { couper(im, l); continue; }
      const autre = im.noeuds[r.a[l] === n.i ? r.b[l] : r.a[l]]; r.a[l] = x.i; r.b[l] = autre.i; r.p.set(q, l * 3); r.pb.set(q, l * 3); r.cap[l] *= 0.7; x.liens.push(l);
    }
    const coller = (a, b, q, cap) => { const l = lier(im, a, b, q, cap, 0.3); r.cap[l] = cap; }, tenue = Math.max(60, n.masse * GRAVITE * 4);
    for (let i = 0; i < nes.length; i++) for (let j = i + 1; j < nes.length; j++) if (nes[i].loin > 1 && nes[j].loin > 1) { let d = 0.3, q = null; for (const a of nes[i].coins) for (const b of nes[j].coins) { const k = ecart(a, b); if (k < d) { d = k; q = a; } } if (q) coller(nes[i], nes[j], q, tenue); }
    for (const e of ecl) if (e.attache) { const a = im.parId.get(e.id), b = im.parId.get(e.attache.avec); if (a && b && energie < 30) coller(a, b, e.attache.p, Math.min(e.attache.force ?? 1e9, tenue * 0.5)); }
    const bas = im.p[1] + 0.2; for (const x of nes) { x.sol = n.sol && x.loin > 0.9 && x.coins.some(c => c[1] < bas); r.fixe[x.i] = x.sol ? 1 : 0; x.coins = null; }
    const dejaFixe = n.fixe; n.liens.length = 0; if (dejaFixe) quitter(n); n.parti = true; r.dans[n.i] = 0; im.parId.delete(n.id); r.forme = true;
    assemblage.remplacer(im.poignee, n.id, nes.map(x => x.donnees));
    const v = g?.corps.linvel(); bus.dire('rupture', { p: [...p], n: [-dir[0], -dir[1], -dir[2]], aire: nes.reduce((s, x) => s + (x.loin < 1 ? x.donnees.aire ?? 0.3 : 0), 0.05), vitesse: v ? [v.x, v.y, v.z] : dir.map(k => k * (1 + energie * 0.08)), couleur: n.piece.couleur, matiere: n.piece.matiere });
if (g) { const m = mouvement(g); if (g.l.length === 1) oter(g); else { alleger(g, [n]); g.l = g.l.filter(x => x !== n); g.sale = true; } passe++; for (const x of nes) { x.fixe = false; if (x.passe !== passe) grouper(im, atteindre(im, [x]), m); } } else { im.sale = true; for (const x of nes) { x.corps = chrono('corps', () => monde.statique({ parties: [{ points: x.vol.points, p: x.p0, q: x.q0 }], p: V0, q: [0, 0, 0, 1], matiere: x.piece.matiere, donnee: { immeuble: im } })); x.collider = x.corps.collider(0); parCollider.set(x.collider.handle, x); } }
  }

  /* ---------- Coups ---------- */
  /** Distance d'un point à un morceau, raccourcie dans le sens du coup : il pénètre plus qu'il ne s'étale. */
  function distance(n, p, dir) {
    detourner(n.q, p[0] - n.p[0], p[1] - n.p[1], p[2] - n.p[2], T); for (let k = 0; k < 3; k++) T[k] -= borner(T[k], -n.vol.demi[k], n.vol.demi[k]);
    tourner(n.q, T[0], T[1], T[2], D); const a = -(D[0] * dir[0] + D[1] * dir[1] + D[2] * dir[2]), c = Math.sqrt(Math.max(0, D[0] ** 2 + D[1] ** 2 + D[2] ** 2 - a * a)); return Math.hypot(c, a > 0 ? a / 1.7 : a);
  }
  function frapper({ p, dir = [0, -1, 0], rayon = 1, energie = 10 }) {
    const d = Math.hypot(...dir) || 1; dir = dir.map(k => k / d); const brut = Math.max(Math.min(rayon, 0.5 * Math.sqrt(energie)), 0.25 + 0.4 * Math.sqrt(energie)), large = brut * 1.7, touches = [];
    for (const im of immeubles) {
      if (ecart(p, im.centre) > im.rayon + large && im.intact) continue;
      for (const n of im.noeuds) { if (n.parti) continue; const e = distance(n, p, dir); if (e < large) touches.push({ n, e }); }
    }
    if (!touches.length) return 0;
    for (const im of new Set(touches.map(x => x.n.im))) { if (im.cote && t - im.coup < 1.5) continue; const x = p[0] - im.centre[0], z = p[2] - im.centre[2], d = Math.hypot(x, z) || 1, a = im.cote ?? [0, 0], k = Math.min(1, energie / 20); im.cote = [a[0] * (1 - k) + k * x / d, a[1] * (1 - k) + k * z / d]; }
    touches.sort((a, b) => a.e - b.e); { const vus = new Set(); for (const { n, e } of touches) if (!vus.has(n.im)) { vus.add(n.im); if (n.im.intact) reveiller(n.im); entamer(n.im, p, energie * borner(1.5 - 2 * e / brut, 0, 1)); } } let ouvertes = 2 + energie / 4;
    for (const { n, e } of touches) {
      const im = n.im, r = im.res, coeur = im.bandes ? Math.min(brut, R.coeur) : brut; if (im.intact) reveiller(im); else if (n.fixe && !im.actif) { im.actif = true; im.depuis = 0; } im.repese = true;
      const abri = q => im.front && energie > R.fend[0] && (q[0] - im.centre[0]) * im.cote[0] + (q[2] - im.centre[2]) * im.cote[1] < 0;   // l'arrière d'une tour tient un instant : elle penche, puis descend
      const f = borner(1.25 - e / coeur, 0, 1); n.usure += f * energie / 12;
      if (n.fixe) n.elan = { t, v: dir.map((k, c) => f * (k * (1 + energie * 0.07) + (n.p[c] - p[c]) / Math.max(1, ecart(n.p, p)) * (1 + energie * 0.03))) };
      else if (n.groupe && f > 0) { const k = n.masse * f * (1 + energie * 0.08); monde.reveiller?.(n.groupe.corps); n.groupe.corps.applyImpulseAtPoint({ x: dir[0] * k, y: dir[1] * k + k * 0.3, z: dir[2] * k }, { x: n.p[0], y: n.p[1], z: n.p[2] }, true); }
      for (const l of [...n.liens]) { pointLien(im, l, A); const x = ecart(A, p) / coeur, u = x < 1 ? 1.15 - 0.5 * x : Math.max(0, 1.7 - x) * 0.45; if (u > 0) user(im, l, u * Math.min(1, energie / 7) * (r.axe[l] ? 0.5 : 1) * (abri(A) ? 0.25 : 1) * (x < 1 ? 1 : couture(im, l))); }
      if (f > 0.25 && n.usure > 0.3 && ouvertes > 0 && (!im.bandes || im.ouvre-- > 0)) { ouvertes--; demander(n, p, dir, energie, im.bandes ? Math.min(coeur, 1.5) : coeur, e / coeur, im.bandes ? (ouvertes > energie / 4 - 2 ? 6 : 4) : 9); }
      if (n.sol && f > 0.5 && energie > 20 && !abri(n.p)) { n.sol = false; r.fixe[n.i] = 0; im.sale = true; }
      if (n.fixe && f > 0) { const k = im.masse * GRAVITE * energie * 0.002 * f / Math.min(12, touches.length); n.appui = { t, f: dir.map(c => c * k) }; }
    }
    return touches.length;
  }
  function bruler(p, rayon, chaleur) {
    for (const im of immeubles) {
      if (ecart(p, im.centre) > im.rayon + rayon && im.intact) continue;
      for (const n of im.noeuds) {
        if (n.parti || n.brule >= 1) continue; const e = distance(n, p, V0); if (e > rayon) continue;
        if (im.intact) reveiller(im); im.reserve = false;
        const vite = { papier: 2, soie: 3, ondule: 0.8 }[n.piece.matiere] ?? 1, d = Math.min(1 - n.brule, 0.07 * vite * chaleur * (1 - 0.6 * e / rayon)), reste = (1 - n.brule - d) / (1 - n.brule); n.brule += d;
        for (const l of [...n.liens]) { im.res.cap[l] *= reste; if (n.brule >= 0.999) couper(im, l); } if (n.brule >= 0.999) { n.brule = 1; if (n.sol) { n.sol = false; im.res.fixe[n.i] = 0; im.sale = true; } }
        if (n.fixe && !im.actif) { im.actif = true; im.depuis = 0; }
      }
    }
  }
  /** Ce que touche un groupe : morceau → { p, o: morceau touché }. */
  function contacts(g) {
    const s = new Map();
    for (const n of g.l) monde.w.contactPairsWith(n.collider, c => { let pt = null; monde.w.contactPair(n.collider, c, m => { if (!pt && m.numSolverContacts() > 0) pt = m.solverContactPoint(0); }); if (pt) { const o = parCollider.get(c.handle); if (!s.has(n) || o?.fixe) s.set(n, { p: [pt.x, pt.y, pt.z], o }); } });
    return s;
  }
  /** Une tour couchée par un coup moyen abîme sa voisine sans l'abattre ; l'effet domino demande un coup à pleine force. */
  const retenue = (im, o) => o !== im && im.fente > 0 && im.fente <= 0.8 ? (o.reserve = true, 0.15) : 1;
  /** Dans la voisine, ce coup-là ouvre des façades mais n'use qu'à moitié ce qui tient les étages entre eux. */
  const epargne = (o, l) => !!o.bandes && o.noeuds[o.res.a[l]].bande !== o.noeuds[o.res.b[l]].bande && o.res.dom[l] > 0.5;
  /** Un bloc posé ou qui s'arrête écrase la tranche où il appuie, des deux côtés, et davantage du côté où il penche.
      Ce qui reste au-dessus garde son élan : l'immeuble descend étage par étage au lieu de s'arrêter au premier. */
  function ecraser(g, s, F, repos = false) {
    const im = g.im, c = vraie(g), q = g.corps.rotation(), zone = new Map(), lx = 12 * (q.x * q.y - q.w * q.z) + (im.cote?.[0] ?? 0), lz = 12 * (q.y * q.z + q.w * q.x) + (im.cote?.[1] ?? 0), ray = borner(g.rayon, 1, 4);
    const pts = [...s.values()], pres = (n, l) => { const d = n.vol.demi, e = R.tranche; for (const { p } of l) { detourner(n.q, p[0] - n.p[0], p[1] - n.p[1], p[2] - n.p[2], T); if (Math.abs(T[0]) < d[0] + e && Math.abs(T[1]) < d[1] + e && Math.abs(T[2]) < d[2] + e) return p; } return null; };
    if (!g.roule) for (const n of g.l) { const p = pres(n, pts); if (p && n.liens.length) zone.set(n, p); }
    const fixes = pts.filter(x => x.o?.fixe && !x.o.parti); for (const o of new Set(fixes.map(x => x.o.im))) for (const n of o.noeuds) { if (!n.fixe || n.parti) continue; const p = pres(n, fixes); if (p) zone.set(n, p); }
    let cede = false; const vus = new Set(s.keys());
    for (const [n, p] of zone) {
      const o = n.im, r = o.res; let cap = 1; for (const l of n.liens) cap += r.cap[l] * (1 - 0.5 * Math.min(1, r.dom[l]));
      const c0 = repos && o.bandes ? 0 : 1, doux = retenue(im, o), x = doux * F / zone.size * 2 / cap * borner(1 + 1.2 * (lx * (p[0] - c[0]) + lz * (p[2] - c[2])) / ray, 0.1, 4); if (x < 0.4) continue;
      cede = true; if (o.intact) reveiller(o); if (n.fixe) { o.repese = true; if (!o.actif) { o.actif = true; o.depuis = 0; } } else vus.add(n);
      for (const l of [...n.liens]) if ((c0 || couture(o, l) === 1) && (doux === 1 || !epargne(o, l))) abimer(o, l, Math.min(doux < 1 ? 0.4 : 1, 0.5 * x * des.entre(0.3, 1.7)));   // le poids au repos ne défait que les coutures
      if (n.sol && x > 1 && doux === 1) { n.sol = false; r.fixe[n.i] = 0; o.sale = true; }
      if (c0 && x > 1 && des() < (o.bandes ? 0.03 : 0.3)) demander(n, p, [0, -1, 0], 8, 0.7);
    }
    if (cede) { g.touches = vus; g.avant ??= { v: g.v, w: g.w }; } return cede;
  }
  function peserBlocs() {
    for (const g of [...groupes]) {
      if (!g.bloc || g.stable || g.touches || t < (g.examen ?? g.ne + 0.05)) continue; g.examen = t + 0.05;
      const s = contacts(g); if (s.size && ecraser(g, s, g.masse * GRAVITE * R.ecrase, true)) continue; if (g.vu !== t) g.stable = true;   // posé, et rien ne cède plus
    }
  }
  const vitesse = { x: 0, y: 0, z: 0 }, rotation = { x: 0, y: 0, z: 0 };
  /** Lit les arrêts brusques des groupes qui tombent : ils se cassent, et ce qu'ils touchent aussi. */
  function chocs(dt) {
    let lus = 0;
    for (const c of [...monde.bouges]) {
      const g = c.userData?.groupe; if (!g || !groupes.has(g) || !c.isEnabled()) continue; g.vu = t; g.stable = false;
      // Un arrêt dure plusieurs images : on additionne ce qui a été perdu sur un dixième de seconde.
      const v = g.corps.linvel(vitesse), w = g.corps.angvel(rotation), h = g.perdu; h[0] = h[0] * 0.8 + v.x - g.v[0]; h[1] = h[1] * 0.8 + v.y - g.v[1] + GRAVITE * dt; h[2] = h[2] * 0.8 + v.z - g.v[2]; h[3] = h[3] * 0.8 + Math.hypot(w.x - g.w[0], w.y - g.w[1], w.z - g.w[2]);
      // Un petit morceau pincé entre deux gros giclerait comme un noyau : on retient ce bond.
      const bond = Math.hypot(v.x, v.y, v.z); if (g.l.length < 4 && bond > 16 && bond > Math.hypot(...g.v) + 1.5) { v.x *= 16 / bond; v.y *= 16 / bond; v.z *= 16 / bond; g.corps.setLinvel(v, true); }
      if (g.l.length < 4 && v.y > 7 && v.y > g.v[1] + 1.5) { v.y = 7; g.corps.setLinvel(v, true); }
      // Deux pièces emboîtées qui se libèrent ne font ni monter ni tournoyer une tranche.
      if (g.bloc && g.im.bandes && !g.im.champ) { if (v.y > 1.5 && v.y > g.v[1] + 0.3) { v.y = Math.max(1.5, g.v[1]); g.corps.setLinvel(v, true); } const o = Math.hypot(w.x, w.y, w.z), max = Math.max(2.2, Math.hypot(...g.w) + 0.05); if (o > max) { w.x *= max / o; w.y *= max / o; w.z *= max / o; g.corps.setAngvel(w, true); } }
      const [x, y, z] = h, perte = Math.hypot(x, y, z), dv = perte + 0.5 * Math.min(4, g.rayon) * h[3];
      const avant = { v: g.v, w: g.w }; g.v = [v.x, v.y, v.z]; g.w = [w.x, w.y, w.z];
      const vite = Math.hypot(...g.v); if (vite > 42) { g.v = g.v.map(k => k * 42 / vite); g.corps.setLinvel({ x: g.v[0], y: g.v[1], z: g.v[2] }, true); }
      if (dv < R.seuil || t - g.ne < 0.06 || lus > 500 || (g.l.length === 1 && (g.l[0].eclat || g.masse < 1))) continue;
      h.fill(0); lus += g.l.length; const touches = contacts(g);
      if (!touches.size) continue;
      const force = g.masse * dv / R.choc / touches.size, d = perte || 1, dir = [-x / d, -y / d, -z / d], energie = borner(g.masse * dv * dv / 900 / Math.sqrt(touches.size), 2, 45); vraie(g); g.avant = avant; g.touches = new Set(touches.keys());
      if (g.bloc) { ecraser(g, touches, g.masse * dv / R.choc); for (const n of g.l) for (const l of [...n.liens]) if (des() < (dv - 3) / 90 * couture(g.im, l)) couper(g.im, l); if (dv > 5) eclore(g); if (dv > 7) casser(g, dv); continue; }
      casser(g, dv); let k = 0;
      for (const [n, { p, o }] of touches) {
        if (dv > 4 && k++ < (g.im.bandes ? 1 : 5) && (!g.im.bandes || des() < 0.12)) demander(n, p, [-dir[0], -dir[1], -dir[2]], energie, 0.5 + 0.06 * dv);
        if (o?.fixe && !o.parti) encaisser(o, p, dir, force, energie, retenue(g.im, o.im));
      }
    }
  }
  /** L'arrêt remonte de proche en proche depuis le contact : chaque rang doit freiner tout ce qui le suit. */
  function casser(g, dv) {
    const im = g.im, r = im.res, rangs = [[...g.touches]]; if (g.l.length < 2) return; passe++; for (const n of rangs[0]) { n.passe = passe; n.rang = 0; }
    for (let k = 0; k < rangs.length; k++) { const s = []; for (const n of rangs[k]) for (const l of n.liens) { const a = im.noeuds[r.a[l]], o = a === n ? im.noeuds[r.b[l]] : a; if (o.passe !== passe) { o.passe = passe; o.rang = k + 1; s.push(o); } } if (s.length) rangs.push(s); }
    let M = g.masse; const max = Math.min(rangs.length, 1 + Math.floor(dv / 3));
    for (let k = 0; k < max; k++) {
      let cap = 0; const pont = new Set(), plat = new Set(); for (const n of rangs[k]) { M -= n.masse; for (const l of n.liens) { const a = im.noeuds[r.a[l]], o = a === n ? im.noeuds[r.b[l]] : a; if (o.rang > k) { pont.add(l); cap += r.cap[l] * (1 - 0.5 * Math.min(1, r.dom[l])); } else if (o.rang === k) plat.add(l); } }
      for (const l of plat) if (des() < dv / 14 * couture(im, l)) couper(im, l); else abimer(im, l, 0.2);
      const x = M * dv / R.choc / (cap || 1); if (x < 0.5) break;
      for (const l of pont) if (des() < (im.bandes ? Math.min(x - 0.3, 2) : x - 0.3) * couture(im, l)) couper(im, l); else abimer(im, l, 0.3 * Math.min(x, 3));
      if (x < 1) break;
    }
    if (g.l.length > 1) g.sale = true;
  }
  function encaisser(n, p, dir, force, energie, doux = 1) {
    force *= doux; const im = n.im, r = im.res; let cap = 0; for (const l of n.liens) cap += r.cap[l]; if (force < 0.35 * cap) return;
    if (im.intact) reveiller(im); else if (!im.actif) { im.actif = true; im.depuis = 0; } im.repese = true;
    const x = force / (cap || 1), k = Math.min(1, 3 * cap / force); n.appui = { t, f: dir.map(c => c * force * k) };
    for (const l of [...n.liens]) if (doux === 1 || !epargne(im, l)) abimer(im, l, Math.min(doux < 1 ? 0.4 : 1, 0.3 * x * des.entre(0.5, 1.5)));
    if (x > 1 && (!im.bandes || des() < 0.2)) demander(n, p, dir, energie, 0.5 + energie * 0.02);
  }

  /* ---------- Image ---------- */
  function montrer(dt) {
    // `bouges` garde une dernière fois le corps qui vient de se poser, et reprend celui qu'un choc relance.
    for (const c of monde.bouges) { const g = c.userData?.groupe; if (!g || !groupes.has(g)) continue; placer(g, c.pose.p, c.pose.q); for (const n of g.l) assemblage.bouger(g.im.poignee, n.id, n.p, n.q); }
    const sol = monde.secousse?.p, secoue = !!oscille || !!(sol && (sol[0] || sol[1] || sol[2])), k = 1 - Math.exp(-dt * 9), O = [0, 0]; let rang = 0;
    for (const im of immeubles) {
      if (!secoue && !im.penche && !im.cible) continue;
      O[0] = O[1] = 0; oscille?.(im, O); const sx = sol?.[0] ?? 0, sy = sol?.[1] ?? 0, sz = sol?.[2] ?? 0;
      if (im.intact && assemblage.pencher) { assemblage.pencher(im.poignee, [sx, sy, sz], O, im.hauteur); im.penche = secoue; continue; }
      if (im.intact && secoue && (rang++ + tourDeRole) % 5) { im.penche = true; continue; }
      const u = im.res.u, u0 = im.res.u0; let bouge = false;
      for (const n of im.noeuds) {
        if (!n.fixe || n.parti) continue; const I = n.i * 6;
        for (let c = 0; c < 6; c++) { const m = c < 3 ? 1.6 : 0.4; let b = im.intact || n.sol ? 0 : R.ampleur * (u[I + c] - u0[I + c]); b = b === b ? borner(b, -m, m) : 0; const e = b - n.vu[c]; if (Math.abs(e) > 1e-3) bouge = true; n.vu[c] += e * k; }
        const h = borner((n.p0[1] - im.p[1]) / im.hauteur, 0, 1), w = n.vu; n.p[0] = n.p0[0] + w[0] + sx + O[0] * h * h; n.p[1] = n.p0[1] + w[1] + sy; n.p[2] = n.p0[2] + w[2] + sz + O[1] * h * h;
        const a = Math.hypot(w[3], w[4], w[5]); if (a > 1e-4) { const s = Math.sin(a / 2) / a; mul([w[3] * s, w[4] * s, w[5] * s, Math.cos(a / 2)], n.q0, n.q); } else for (let c = 0; c < 4; c++) n.q[c] = n.q0[c];
        assemblage.bouger(im.poignee, n.id, n.p, n.q);
      }
      im.penche = secoue; im.cible = bouge && !im.intact;
    }
  }

  /** Les premiers appels d'une fonction sont dix fois plus lents : on déchire de vraies pièces pour rien, une par image, avant le premier coup. */
  let echauffement = 45;
  function echauffer() {
    if (!immeubles.length || file.length) return; const l = immeubles[echauffement % immeubles.length].plan.pieces, q = l[(echauffement * 37) % l.length]; echauffement--;
    for (const x of dechirer({ ...q, masse: 20 }, { p: q.p, n: [0, 0, 1], energie: 40, graine: echauffement + 1 })) froisser(x, 0.5);
  }

  return {
    immeubles, groupes, mesure, get attente() { return file.length; }, poser, frapper, bruler, vider,
    /** À appeler une fois par image, après monde.avancer. */
    avancer(dt) {
      suivreMonde(); if (!(dt > 0)) return; t += dt; liensDits = 0; if (echauffement > 0) echauffer();
      for (const k in mesure) mesure[k] = 0;
      chrono('chocs', () => { chocs(dt); peserBlocs(); });
      chrono('ouvrir', () => { const fin = horloge() + R.dechire; if (file.length) do ouvrir(file.shift()); while (file.length && horloge() < fin); });
      chrono('detacher', () => { for (const g of [...groupes]) { rompre(g); if (g.sale) separer(g); g.avant = g.touches = null; } for (const im of immeubles) { fendre(im); if (im.sale) detacher(im); } });
      chrono('porter', () => porter(dt)); chrono('montrer', () => montrer(dt));
    },
    etat: im => ({ tenu: im.tenu }),
    /** f(immeuble, sortie) écrit le déplacement du sommet [dx, dz] ; null arrête. */
    osciller(f) { oscille = f; },
    /** La pièce du Plan derrière un collider touché, ou null. */
    piece(c) { const n = c && parCollider.get(c.handle ?? c); return n ? { id: n.id, piece: n.piece, matiere: n.piece.matiere, couleur: n.piece.couleur, immeuble: n.im } : null; },
  };
}
