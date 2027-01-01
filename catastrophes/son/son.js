/* Le son de la ville de papier. Chaque bruit a sa cause sur le bus, à sa place et à sa force ; rien ne joue pour décorer, sauf le port au loin.
   son(bus) → { demarrer(), ecoute(p, avant), volume(x), pause(b), avancer(dt), suivre(id, p), pret }
   Aucune musique : elle se choisit ailleurs. Avant `demarrer`, tout est muet et rien ne coûte.
   `suivre('tornade', p)` à chaque image place un fléau qui marche ; sans lui, il s'entend là où il est né.
   Écoute aussi `sifflement {p, duree, energie, tete}` : `tete` est la position vivante du météore. */
import { matieres } from './matieres.js';
import { table } from './table.js';
import { nappe } from './nappe.js';
import { foule, force } from './foule.js';

const borne = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x)), serre = (a, b, x) => { const t = borne((x - a) / (b - a)); return t * t * (3 - 2 * t); };
const lire = (p, s = [0, 0, 0]) => { if (!p) return s; if (p.x !== undefined) { s[0] = p.x; s[1] = p.y; s[2] = p.z; } else { s[0] = p[0]; s[1] = p[1]; s[2] = p[2]; } return s; };
const vite = v => typeof v === 'number' ? Math.abs(v) : Array.isArray(v) ? Math.hypot(v[0], v[1], v[2]) : v ? Math.hypot(v.x, v.y, v.z) : 0, fin = p => p && [p.x ?? p[0], p.y ?? p[1], p.z ?? p[2]].every(Number.isFinite), leger = m => m === 'papier' || m === 'soie';
const PORT = [[-34, 0, -50], [30, 0, -48]];

export function son(bus, { contexte: fourni } = {}) {
  const mat = matieres(), { r } = mat, oreille = { p: [0, 11, 34], a: [0, 0, -1] }, attente = [];
  let ctx = null, T = null, foules = null, N = null, pret = false, enPause = false, fort = 1, temps = 0, baisse = 1, effroi = 0, prochainCri = 9, prochainMat = 5, reveil = 0, dernierPlein = -9;

  /* ---------- Jouer ---------- */
  const B = [0, 0, 0];
  /** Une prise de la famille, à un endroit. Hauteur, force et couleur bougent un peu à chaque fois. */
  function bruit(f, p, gain, o = {}) {
    const v = mat.tirer(f); if (!v || !pret) return 0;
    return T.jouer(mat.sons[f].b, v, { ...o, p, gain: gain * r.entre(0.84, 1.16), allure: (o.allure ?? 1) * r.entre(0.94, 1.07), sombre: (o.sombre ?? 1) * r.entre(0.85, 1.1) });
  }
  const plusTard = (dans, f) => { if (attente.length < 160) attente.push({ t: temps + dans, f }); };
  const autour = (p, d, h = d) => [p[0] + r.entre(-d, d), Math.max(0.2, p[1] + r.entre(-h, h)), p[2] + r.entre(-d, d)];
  /** Un très gros bruit passe devant : le reste s'efface un instant puis revient. */
  const ecraser = k => { baisse = Math.min(baisse, 1 - 0.6 * k); effroi = Math.max(effroi, 4 + 14 * k); };

  /* ---------- Les morceaux, un par un ---------- */
  const brefs = {
    chute(m, quand, k) {
      const e = m.e, g = 0.8 * force(e) * k, petit = e < 9 || (m.papier && e < 60), gros = e > 170, o = { quand, sombre: borne(0.6 + g * 0.5, 0.6, 1) };
      bruit(petit ? 'tombe-papier' : gros ? 'carton-gros' : 'carton-moyen', m.p, petit ? g * 1.1 : g, { ...o, allure: borne(1.25 * Math.pow(e / 60, -0.075), 0.68, 1.45) });
      if (e > 60) bruit('froisse-court', m.p, g * 0.75, { ...o, quand: quand + r.entre(0.005, 0.05), allure: r.entre(0.7, 0.95) });
      if (e > 2500 && temps - dernierPlein > 0.16) { dernierPlein = temps; bruit('grave', m.p, 0.55 * g, { quand, allure: r.entre(0.95, 1.35), sortie: 0.3 }); }
    },
    rupture(m, quand, k) {
      const aire = m.x, g = borne(0.34 + 0.34 * Math.sqrt(aire) + m.e / 3000, 0.2, 1.15) * k, a = borne(1.2 - 0.16 * Math.sqrt(aire), 0.72, 1.2);
      if (m.papier) bruit(aire > 2.5 ? 'dechire-long' : 'dechire-papier', m.p, g * 0.9, { quand, allure: a * 1.05 });
      else { bruit('dechire-carton', m.p, g, { quand, allure: a }); if (aire > 0.8 || r() < 0.35) bruit('dechire-papier', m.p, g * 0.42, { quand: quand + r.entre(0, 0.04), allure: a * 0.9 }); }
    },
    lien(m, quand, k) { bruit('pli', m.p, borne(0.12 * Math.pow(m.x / 100, 0.33), 0.1, 0.75) * k, { quand, allure: borne(1.3 * Math.pow(m.x / 300, -0.07), 0.7, 1.4) }); },
    calage(p, k) { const f = r(); bruit(f < 0.4 ? 'pli' : f < 0.75 ? 'tombe-papier' : 'froisse', autour(p, 3, 1), r.entre(0.18, 0.42) * (0.5 + k), { allure: r.entre(0.65, 1), duree: r.entre(0.3, 1), sortie: 0.2 }); },
  };

  /* ---------- Les grands moments ---------- */
  /** énergie 1 à 100 : du caillou au gros météore. Plus c'est gros, plus c'est grave, long et fourni. */
  function impact({ p: ou, energie = 10, source, rayon = 1 }) {
    if (!fin(ou)) return; const p = lire(ou, [0, 0, 0]), u = borne(Math.log10(Math.max(1, energie)) / 2), k = source === 'foudre' ? 0.7 : 1, g = (0.34 + 1.2 * u) * k, a = 1.3 - 0.62 * u; arriver(p);
    bruit('eclate', p, g * 0.85, { allure: a * 1.1, salle: 0.4 }); bruit('carton-gros', p, g * (0.45 + 0.6 * u), { allure: a * 0.95, salle: 0.4 });
    if (u > 0.3) { bruit('dechire-carton', p, g * 0.7, { quand: 0.02, allure: a }); bruit('grave', p, Math.pow(u, 1.3) * 1.25 * k, { allure: 1.45 - 0.55 * u, sortie: 0.5, salle: 0.3 }); }
    if (u > 0.5) { bruit('carton-gros', autour(p, rayon), g * 0.8, { quand: r.entre(0.04, 0.09), allure: a * 0.8, salle: 0.5 }); bruit('froisse', autour(p, rayon), g * 0.55, { quand: 0.07, allure: a * 0.9 }); }
    if (u > 0.68) { bruit('souffle', p, 1.1 * u * k, { quand: 0.05, allure: 0.6, duree: 1.7, entree: 0.16, sortie: 1.3, sombre: 0.05, salle: 0.8 }); bruit('dechire-long', p, g * 0.5, { quand: 0.12, allure: a }); ecraser((u - 0.5) * 1.6 * k); }
    // Les confettis : de plus en plus clairsemés, sur un cercle qui s'ouvre.
    const n = Math.round(3 + 24 * u * u), long = 1.2 + 3 * u; for (let i = 0; i < n; i++) { const x = Math.pow((i + r()) / n, 1.5), c = autour(p, 2 + 9 * u * x, 1); plusTard(0.35 + long * x, () => bruit(r() < 0.8 ? 'tombe-papier' : 'pli', c, r.entre(0.05, 0.15) * (1.1 - 0.6 * x), { allure: r.entre(1.05, 1.6), duree: r.entre(0.08, 0.3), sortie: 0.05 })); }
  }
  function effondrement({ p: ou, hauteur = 8 }) {
    if (!fin(ou)) return; const p = lire(ou, [0, 0, 0]), u = borne(hauteur / 26, 0.15, 1), chute = Math.sqrt(2 * Math.max(1, hauteur) / 9.81), sol = [p[0], Math.max(0, p[1] - hauteur), p[2]];
    // Il cède : le carton gémit, lentement, avant de partir.
    bruit('dechire-carton', p, 0.55 + 0.3 * u, { allure: 0.62 - 0.14 * u, duree: 1.6, sortie: 0.4, salle: 0.5 }); bruit('dechire-long', p, 0.35 + 0.3 * u, { quand: 0.15, allure: 0.6, duree: 2.2, sortie: 0.5, salle: 0.4 });
    bruit('froisse', p, 0.5 + 0.3 * u, { quand: 0.1, allure: 0.55, duree: 2.6, entree: 0.25, sortie: 0.8 });
    // Il descend, étage par étage, de plus en plus vite.
    const n = Math.round(3 + 7 * u); for (let i = 1; i <= n; i++) { const x = i / n, c = [p[0] + r.entre(-2, 2), p[1] + (sol[1] - p[1]) * x * x, p[2] + r.entre(-2, 2)]; plusTard(chute * (0.25 + 0.75 * x), () => { bruit('froisse-court', c, 0.3 + 0.4 * x * u, { allure: 0.8 - 0.2 * u }); if (i % 2) bruit('carton-moyen', c, 0.3 + 0.3 * x, { allure: 0.95 - 0.25 * u }); }); }
    // Il arrive : un seul grand coup sourd, l'air chassé, puis le tas se cale tout seul avec les vraies chutes.
    plusTard(chute, () => { ecraser(0.35 * u); bruit('grave', sol, 0.5 + 0.75 * u, { allure: 1.15 - 0.3 * u, sortie: 0.6, salle: 0.4 }); bruit('carton-gros', sol, 0.5 + 0.5 * u, { allure: 0.86 - 0.22 * u, salle: 0.5 }); bruit('souffle', sol, 0.7 * u, { allure: 0.5, duree: 2.2, entree: 0.2, sortie: 1.8, sombre: 0.045, salle: 0.9 }); foules.recevoir(0, sol, 2500 * u, false); });
  }
  function tonnerre({ p: ou }) {
    if (!fin(ou)) return; const p = lire(ou, [0, 0, 0]), ciel = h => [p[0] * 0.7 + r.entre(-22, 22), h, p[2] * 0.7 + r.entre(-26, 10)];
    bruit('dechire-papier', p, 1.1, { allure: 0.85, salle: 0.5 }); bruit('eclate', p, 1, { allure: 0.75, salle: 0.6 }); bruit('grave', p, 0.9, { allure: 0.95, sortie: 0.6 });
    bruit('tole', ciel(22), 0.95, { quand: 0.05, allure: r.entre(0.8, 1.1), sortie: 1.5, salle: 0.9 }); bruit('tremble', ciel(22), 0.85, { quand: 0.03, allure: r.entre(0.42, 0.56), duree: 5, sortie: 1.8, salle: 0.7 });
    plusTard(r.entre(0.7, 1.3), () => bruit('tole', ciel(34), 0.42, { allure: r.entre(0.6, 0.75), entree: 0.3, sortie: 2, sombre: 0.35, salle: 1 })); plusTard(r.entre(1.5, 2.3), () => bruit('tremble', ciel(40), 0.3, { allure: r.entre(0.32, 0.4), entree: 0.5, duree: 4, sortie: 2, sombre: 0.3, salle: 1 })); ecraser(0.6);
  }
  /** La ville se redéplie : les froissements lus à l'envers, du plus près au plus loin comme `jeu/depliage.js` (départs sur 0,9 s, 0,75 s par immeuble), puis deux rabats qui se ferment. */
  function remise() {
    attente.length = 0; foules.vider(); for (const n of N.durables) n.taire(); for (const s of suivis.values()) s.fini = true; suivis.clear(); effroi = 6; baisse = 1;
    for (let i = 0; i < 30; i++) { const x = (i + r()) / 30, p = [r.entre(-42, 42), r.entre(1, 12), 20 - 58 * x + r.entre(-5, 5)]; plusTard(0.9 * x + r.entre(0, 0.35), () => bruit(i % 5 === 4 ? 'pli' : 'deplie', p, r.entre(0.3, 0.62), { allure: 0.82 + 0.4 * x, salle: 0.4 })); }
    for (const d of [1.45, 1.62]) plusTard(d, () => bruit('pli', [r.entre(-10, 12), 6, r.entre(-4, 14)], 0.7, { allure: 0.8 }));
    for (let i = 0; i < 5; i++) plusTard(1.75 + 0.22 * i + 0.1 * r(), () => bruit(i % 2 ? 'froisse-court' : 'pli', [r.entre(-30, 30), 3, r.entre(-25, 14)], 0.42 - 0.07 * i, { allure: r.entre(0.95, 1.2), salle: 0.5 }));   // les derniers plis se calent
  }

  /* ---------- Ce qui dure ---------- */
  const suivis = new Map();   // fléau → { p, t, debut, fini }
  function brancher() {
    const n = m => nappe(T, mat, m), sifflets = [0, 1, 2, 3].map(() => n({ monte: 0.05, tombe: 0.05, salle: 0.5, couches: [   // une boule de papier qui fend l'air : deux notes soufflées, la traîne qui claque
      { f: 'souffle', grain: [0.5, 1], recouvre: 2, gain: 5, filtre: { type: 'bandpass', f: 700, q: 11 } }, { f: 'souffle', grain: [0.4, 0.9], recouvre: 2, gain: 3, filtre: { type: 'bandpass', f: 1500, q: 16 } }, { f: 'vole', grain: [0.08, 0.2], recouvre: 2, allure: [1.2, 1.7], gain: 0.5 }, { f: 'souffle', grain: [0.6, 1], recouvre: 2, gain: 0.5, allure: [0.5, 0.7], filtre: { type: 'lowpass', f: 260, q: 0.5 } }] }));
    const tornade = n({ monte: 1, tombe: 0.9, salle: 0.4, couches: [{ f: 'vole', grain: [0.12, 0.4], recouvre: 3.2, allure: [0.7, 1.15], gain: 0.9 }, { f: 'froisse', grain: [0.1, 0.35], recouvre: 2.2, allure: [0.7, 1.1], gain: 0.42 }, { f: 'souffle', grain: [1, 2], recouvre: 2, allure: [0.7, 1], gain: 1.1, filtre: { type: 'bandpass', f: 260, q: 1.4 } }, { f: 'roule', grain: [1.2, 2.4], recouvre: 2, allure: [0.9, 1.2], gain: 0.6 }] });
    const terre = n({ monte: 0.5, tombe: 0.9, salle: 0.1, couches: [{ f: 'roule', grain: [1, 2.5], recouvre: 2.2, allure: [0.7, 1], gain: 1 }, { f: 'tremble', grain: [0.6, 1.4], recouvre: 1.6, allure: [0.35, 0.5], gain: 0.35 }] }), vaisselle = n({ monte: 0.7, tombe: 0.7, salle: 0.5, couches: [{ f: ['carton-moyen', 'carton-moyen', 'pli'], grain: [0.08, 0.24], recouvre: 2.6, allure: [0.8, 1.25], sec: true, gain: 0.6 }, { f: 'dechire-carton', grain: [0.3, 0.9], recouvre: 1.1, allure: [0.5, 0.75], gain: 0.5 }] });
    const vague = [0, 1].map(() => n({ monte: 0.5, tombe: 0.9, salle: 0.4, couches: [{ f: 'froisse', grain: [0.25, 0.8], recouvre: 3.4, allure: [0.5, 0.85], gain: 0.75 }, { f: 'souffle', grain: [1, 2], recouvre: 2, allure: [0.6, 0.9], gain: 1, filtre: { type: 'lowpass', f: 420, q: 0.4 } }, { f: 'dechire-long', grain: [0.4, 1.2], recouvre: 1.2, allure: [0.55, 0.8], gain: 0.35 }, { f: 'roule', grain: [1, 2], recouvre: 2, allure: [0.9, 1.1], gain: 0.5 }] }));
    const feux = [0, 1, 2].map(() => Object.assign(n({ monte: 0.5, tombe: 1, salle: 0.15, couches: [{ f: 'feu', grain: [0.5, 1.4], recouvre: 2, allure: [0.85, 1.12], gain: 0.9 }, { f: 'flamme', grain: [0.6, 1.3], recouvre: 2, allure: [0.7, 1.05], gain: 0.5 }, { f: 'froisse', grain: [0.1, 0.4], recouvre: 0.5, allure: [0.8, 1.2], gain: 0.3 }] }), { jusque: -1, rayon: 0 }));
    const port = PORT.map(p => { const x = n({ monte: 3, tombe: 2, salle: 0.1, couches: [{ f: 'mer', grain: [3, 6], recouvre: 2, allure: [0.9, 1.05], gain: 1 }] }); lire(p, x.p); return x; });
    N = { sifflets, tornade, terre, vaisselle, vague, feux, port, durables: [...sifflets, tornade, terre, vaisselle, ...vague, ...feux], tout: [...sifflets, tornade, terre, vaisselle, ...vague, ...feux, ...port] };
  }
  const vols = [];   // météores en route
  function siffler(d) {
    if (!fin(d.p)) return; const duree = d.duree ?? 2.5, e = d.energie ?? 20; let n = N.sifflets.find(x => !vols.some(v => v.n === x)) ?? null;
    if (!n) { let bas = null; for (const v of vols) if (v.e < e && (!bas || v.e < bas.e)) bas = v; if (!bas) return; n = bas.n; vols.splice(vols.indexOf(bas), 1); }
    vols.push({ n, e, duree, t: 0, tete: fin(d.tete) ? d.tete : null, depart: fin(d.depart) ? lire(d.depart) : null, cible: lire(d.p, [0, 0, 0]), q: [0, 0, 0], d: -1, v: 0 });
  }
  function arriver(p) { let b = null, l = 9; for (const v of vols) { const k = Math.hypot(v.cible[0] - p[0], (v.cible[1] - p[1]) * 0.4, v.cible[2] - p[2]); if (k < l && v.t > v.duree * 0.5) { l = k; b = v; } } if (b) { b.n.couper(); vols.splice(vols.indexOf(b), 1); } }
  function voler(dt) {
    for (let i = vols.length - 1; i >= 0; i--) {
      const v = vols[i], n = v.n, x = (v.t += dt) / v.duree; if (x > 1.08) { n.taire(); vols.splice(i, 1); continue; }
      if (v.tete) lire(v.tete, v.q); else for (let k = 0; k < 3; k++) { const a = v.depart ? v.depart[k] : v.cible[k] + [-30, 45, -20][k]; v.q[k] = a + (v.cible[k] - a) * Math.min(1, x); }
      if (!fin(v.q)) { v.tete = null; continue; }
      const d = T.distance(v.q), u = borne(Math.log10(Math.max(1, v.e)) / 2); if (v.d >= 0 && dt > 0) v.v += (borne((v.d - d) / dt, -90, 90) - v.v) * Math.min(1, dt * 9); v.d = d; lire(v.q, n.p);
      const doppler = 340 / (340 - v.v * 1.4), f = (1250 - 620 * u) * (1.12 - 0.42 * x * x) * doppler;   // la note tombe avec la boule
      n.regler(0, { f }); n.regler(1, { f: f * 2.13 }); n.regler(2, { gain: 0.25 + 0.7 * x, allure: 0.85 + 0.5 * x }); n.regler(3, { gain: 0.3 + 1.2 * u * x }); n.cible = (0.1 + 0.95 * x * x) * (0.3 + 0.75 * u) * serre(0, 0.12, x);
    }
  }
  const durer = { terre: 0, houle: 0, eau: [0, 0, -60] };
  function entretenir(dt) {
    voler(dt); const t = temps, tor = suivis.get('tornade'), sei = suivis.get('seisme'), vag = suivis.get('vague');
    if (tor) { const a = t - tor.debut, s = 0.5 + 0.5 * Math.sin(t * 5.6) * 0.8 + 0.25 * Math.sin(t * 2.3); N.tornade.cible = 1.35 * serre(0, 2.2, a) * (0.72 + 0.28 * s); lire(tor.p, N.tornade.p); N.tornade.p[0] += 3.2 * Math.cos(t * 5.6); N.tornade.p[2] += 3.2 * Math.sin(t * 5.6); N.tornade.p[1] += 6; N.tornade.regler(2, { f: 210 + 130 * s }); } else N.tornade.taire();
    if (sei) { const a = t - sei.debut; durer.terre += (r.entre(0.55, 1.15) - durer.terre) * Math.min(1, dt * 5); const k = serre(0, 0.7, a) * (0.55 + 0.45 * Math.exp(-a / 5)); N.terre.cible = 1.15 * k * durer.terre; N.vaisselle.cible = 0.75 * k * durer.terre; for (let i = 0; i < 3; i++) { N.terre.p[i] = oreille.p[i] * 0.75 + sei.p[i] * 0.25 - (i === 1 ? 6 : 0); N.vaisselle.p[i] = sei.p[i]; } } else { N.terre.taire(); N.vaisselle.taire(); }
    durer.houle = Math.max(vag ? 0.3 : 0, durer.houle - dt * 0.5); for (const [i, n] of N.vague.entries()) { n.cible = vag || durer.houle > 0.05 ? 1.7 * Math.min(1, durer.houle) * serre(0, 1.5, vag ? t - vag.debut : 9) : 0; n.p[0] = (i ? 1 : -1) * 20 + oreille.p[0] * 0.4; n.p[1] = 2 + durer.eau[1]; n.p[2] += ((vag ? durer.eau[2] : n.p[2]) - n.p[2]) * Math.min(1, dt * 4); }
    for (const f of N.feux) f.cible = t < f.jusque ? borne(0.22 + 0.17 * f.rayon, 0.25, 0.95) * baisse : 0;
    // Le port : l'eau au pied du quai, un goéland, un mât. Après une catastrophe, les oiseaux se taisent.
    effroi = Math.max(0, effroi - dt); for (const n of N.port) n.cible = 0.42 * (vag ? 0.3 : 1) * (0.5 + 0.5 * baisse);
    if ((prochainCri -= dt) < 0) { prochainCri = r.entre(9, 30); if (!effroi) { const p = [r.entre(-60, 60), r.entre(14, 26), r.entre(-75, -30)], k = r.entier(1, 3); for (let i = 0; i < k; i++) plusTard(i * r.entre(0.9, 1.4), () => bruit('goeland', p, r.entre(0.3, 0.5), { salle: 0.5 })); } }
    if ((prochainMat -= dt) < 0) { prochainMat = r.entre(5, 16); if (!effroi) bruit(r() < 0.5 ? 'vole' : 'pli', [r.entre(-45, 45), 5, r.entre(-52, -40)], r.entre(0.1, 0.22), { allure: r.entre(0.9, 1.3) }); }
  }

  /* ---------- Le bus ---------- */
  const ecouter = (nom, f) => bus.sur(nom, d => { if (pret && !enPause) f(d ?? {}); });
  ecouter('impact', impact); ecouter('effondrement', effondrement); ecouter('eclair', tonnerre); ecouter('remise', remise); ecouter('sifflement', siffler);
  ecouter('chute', d => { if (!fin(d.p)) return; const v = vite(d.vitesse), e = d.energie ?? 0.5 * (d.masse ?? 1) * v * v; if (v > 0.5 && e > 0.25) foules.recevoir(0, lire(d.p, B), e, leger(d.matiere)); });
  ecouter('rupture', d => { if (fin(d.p)) { const aire = borne(d.aire ?? 0.5, 0.02, 12), v = vite(d.vitesse); foules.recevoir(1, lire(d.p, B), 30 + 220 * aire + 12 * v, leger(d.matiere), aire); } });
  ecouter('lien', d => { if (fin(d.p)) { const f = Number.isFinite(d.force) ? Math.abs(d.force) : 300; foules.recevoir(2, lire(d.p, B), 8 + Math.min(300, f * 0.06), false, f); } });
  ecouter('eau', d => { const v = vite(d.vitesse); durer.houle = Math.max(durer.houle, borne(0.35 + v / 18, 0, 1)); if (!suivis.has('vague') && fin(d.p)) { bruit('froisse-court', lire(d.p, [0, 0, 0]), 0.6, { allure: 0.65 }); bruit('dechire-long', lire(d.p, [0, 0, 0]), 0.5, { allure: 0.6, duree: 1.5, sortie: 0.6 }); durer.houle = 0; } else if (fin(d.p)) lire(d.p, durer.eau); });
  ecouter('feu', d => {
    if (!fin(d.p)) return; const p = lire(d.p, [0, 0, 0]);
    if (d.phase === 'fin') { if (d.nombre === 0 || d.source === 'feu') for (const f of N.feux) f.jusque = -1; else { const f = N.feux.find(f => Math.hypot(f.p[0] - p[0], f.p[2] - p[2]) < 8); if (f) f.jusque = -1; } return; }
    let n = null, l = 16; for (const f of N.feux) { const k = Math.hypot(f.p[0] - p[0], f.p[1] - p[1], f.p[2] - p[2]); if (f.jusque > temps && k < l) { l = k; n = f; } } const neuf = !n; n ??= N.feux.reduce((a, b) => a.jusque < b.jusque ? a : b);
    const k = neuf ? 1 : 0.4; for (let i = 0; i < 3; i++) n.p[i] += (p[i] - n.p[i]) * k; n.rayon = d.rayon ?? 1; n.jusque = temps + (d.phase === 'debut' ? 3.5 : 1.3);   // « vif » revient deux fois par seconde tant que ça brûle
    if (neuf || d.phase === 'debut') { bruit('souffle', p, 0.5, { allure: 0.9, duree: 0.7, entree: 0.1, sortie: 0.5, sombre: 0.09 }); bruit('froisse', p, 0.3, { allure: 1.15, duree: 0.8, sortie: 0.4 }); }
  });
  ecouter('fleau', d => {
    if (!d.id || d.id === 'meteore') return; if (d.phase === 'fin') { suivis.delete(d.id); return; }
    if (d.phase === 'debut' || !suivis.has(d.id)) suivis.set(d.id, { p: fin(d.p) ? lire(d.p, [0, 0, 0]) : [0, 0, 0], debut: temps }); else if (fin(d.p)) lire(d.p, suivis.get(d.id).p);
    if (d.phase !== 'debut') return; effroi = Math.max(effroi, 10); const p = suivis.get(d.id).p;
    if (d.id === 'vague') { lire(p, durer.eau); for (const n of N.vague) n.p[2] = p[2]; } else if (d.id === 'foudre') bruit('tremble', [p[0], 24, p[2]], 0.3, { allure: 0.45, entree: 0.4, duree: 2, sortie: 1.2, sombre: 0.4, salle: 0.9 }); else if (d.id === 'seisme') { bruit('dechire-carton', p, 1, { allure: 0.5, salle: 0.5 }); bruit('grave', p, 1, { allure: 0.8, sortie: 0.6 }); }
  });

  /* ---------- Ce que voit le jeu ---------- */
  let monter = null;
  async function demarrer() {
    if (monter) { if (ctx?.state !== 'running' && !enPause) ctx?.resume?.().catch(() => {}); return monter; }
    return monter = (async () => {
      ctx = fourni ?? new (globalThis.AudioContext ?? globalThis.webkitAudioContext)({ latencyHint: 'interactive' }); if (!fourni) ctx.resume?.().catch(() => {});
      T = table(ctx); T.volume.gain.value = fort; await mat.preparer(ctx); foules = foule(T, mat, brefs); brancher(); pret = true; T.ecoute(oreille.p, oreille.a);
    })();
  }
  const dit = { p: [1e9, 0, 0], a: [0, 0, 0] }, change = (a, b, e) => Math.abs(a[0] - b[0]) + Math.abs(a[1] - b[1]) + Math.abs(a[2] - b[2]) > e;
  return {
    demarrer, get pret() { return pret; }, get table() { return T; },
    ecoute(p, a) { lire(p, oreille.p); lire(a, oreille.a); if (pret && (change(oreille.p, dit.p, 0.02) || change(oreille.a, dit.a, 0.004))) { lire(p, dit.p); lire(a, dit.a); T.ecoute(oreille.p, oreille.a); } },
    volume(x) { fort = borne(Number.isFinite(+x) ? +x : 1); if (T) T.volume.gain.setTargetAtTime(fort, ctx.currentTime, 0.03); },
    pause(b) { enPause = !!b; if (!ctx || fourni) return; (enPause ? ctx.suspend() : ctx.resume()).catch?.(() => {}); },
    suivre(id, p) { const s = suivis.get(id); if (s && fin(p)) lire(p, s.p); },
    avancer(dt) {
      if (!pret || enPause) return; if (!fourni && ctx.state !== 'running') { if ((reveil -= dt) < 0) { reveil = 1; ctx.resume?.().catch(() => {}); } return; }
      temps += dt; baisse += (1 - baisse) * (1 - Math.exp(-dt / 0.55));
      for (let i = attente.length - 1; i >= 0; i--) { const a = attente[i]; if (a && a.t <= temps) { attente.splice(i, 1); a.f(); } }
      foules.avancer(dt, baisse); entretenir(dt); for (const n of N.tout) n.avancer(dt);
    },
  };
}
