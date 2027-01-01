// Bruitages de synthese. Voir ORIGINES.md et bruitages.py.
// Les fichiers sont à une voie : la largeur vient de deux lectures de la même prise, à deux endroits et deux vitesses, une de chaque côté.
// contexte et hasard ne servent qu'à mesurer le moteur hors du jeu.
const borne = (x, a, b) => Math.min(b, Math.max(a, x)), mel = (a, b, t) => a + (b - a) * t;
// niveau : volume à pleine vitesse. bas, haut : jusqu'où montent les aigus, geste lent puis geste vif. lent, vif : hauteur. v : vitesse (demi-largeurs de visage par seconde) à mi-volume.
// monte, tombe : attaque et relâche en secondes. fond : ce qui reste quand le doigt appuie sans bouger. grain : la part de la deuxième lecture, plus fine, qui arrive avec la vitesse
const FROTTE = {
  mousse: { niveau: .95, bas: 2400, haut: 9000, lent: .9, vif: 1.07, v: .9, monte: .05, tombe: .16, fond: .05, grain: .9 },
  eponge: { niveau: .9, bas: 1700, haut: 6800, lent: .88, vif: 1.06, v: .9, monte: .05, tombe: .2, fond: .04, grain: .8 },
  creme: { niveau: .95, bas: 1500, haut: 6000, lent: .86, vif: 1.05, v: .8, monte: .07, tombe: .2, fond: .04, grain: .75 },
  decolle: { niveau: .9, bas: 2600, haut: 8500, lent: .9, vif: 1.12, v: .7, monte: .025, tombe: .09, fond: 0, grain: .85 },
  rouleau: { niveau: .9, bas: 1300, haut: 5200, lent: .84, vif: 1.1, v: 1.1, monte: .06, tombe: .24, fond: 0, grain: .7 },
};
// prises : elles se relaient. ecart : de combien la hauteur change d'une fois à l'autre. attente : jamais deux plus rapprochés, en secondes
const BREF = {
  goutte: { prises: ['goutte', 'goutte-2'], niveau: .5, ecart: .09, attente: .05 },
  plop: { prises: ['plop', 'plop-2'], niveau: .34, ecart: .14, attente: .035 },
  pate: { prises: ['pate', 'pate-2'], niveau: .5, ecart: .08, attente: .07 },
  pose: { prises: ['pose', 'pose-2'], niveau: .5, ecart: .06, attente: .08 },
  arrache: { prises: ['arrache'], niveau: .6, ecart: .06, attente: .15 },
  eclat: { prises: ['eclat'], niveau: .3, ecart: .03, attente: .35 },
  ronron: { prises: ['ronron'], niveau: .5, ecart: .04, attente: .5 },
};
const SALLE = { niveau: .08, jour: 4200, nuit: 1500 }, JOUR = { aigus: 15000, niveau: 1 }, NUIT = { aigus: 3200, niveau: .7 }, COTE = .6, VOIX = 9, DEBIT = 44100;

// Une prise prête à jouer. Bouclée : les vides ajoutés par le mp3 sont ôtés, puis la fin se fond dans le début à énergie égale, donc aucun claquement quel que soit le décodeur.
async function prendre(nom, fondu) {
  const O = window.OfflineAudioContext || window.webkitOfflineAudioContext, r = await fetch(nom + '.mp3'); if (!r.ok) throw Error(nom + ' ' + r.status);
  const c = new O(1, 1, DEBIT), d = await r.arrayBuffer(), b = await new Promise((oui, non) => { c.decodeAudioData(d, oui, non)?.catch?.(non); }), s = b.getChannelData(0);
  let haut = 0; for (let i = 0; i < s.length; i++) haut = Math.max(haut, Math.abs(s[i])); if (!haut) throw Error(nom + ' vide');
  const seuil = haut * (fondu ? .002 : .015); let a = 0, z = s.length; while (Math.abs(s[a]) < seuil) a++; while (Math.abs(s[z - 1]) < seuil) z--;
  if (!fondu) return { b, de: Math.max(0, a / DEBIT - .002), dure: b.duration };
  a += 441; z -= 441; const x = Math.min(Math.floor(fondu * DEBIT), (z - a) >> 2), n = z - a - x; if (n < DEBIT / 2) throw Error(nom + ' trop court');
  const o = c.createBuffer(1, n, DEBIT), q = o.getChannelData(0); for (let i = 0; i < n; i++) { q[i] = s[a + i]; if (i < x) { const t = i / x * Math.PI / 2; q[i] = s[a + i] * Math.sin(t) + s[a + n + i] * Math.cos(t); } }
  return { b: o, de: 0, dure: n / DEBIT };
}

export function creerSon({ contexte = null, hasard = Math.random } = {}) {
  const prises = {}, voix = {}, dernier = {}, brefs = []; let a = null, entree, sortie, feutre, salle = null, B = null, pret = false, nuit = false, arret = false, cachee = false, sommeil = 0, horloge = 0;
  const lire = [...Object.keys(FROTTE).map(n => [n, .35]), ['ambiance', 2.5], ...Object.values(BREF).flatMap(b => b.prises.map(n => [n, 0]))];
  // Un fichier absent ou illisible se tait, les autres jouent.
  const charge = Promise.all(lire.map(([n, f]) => prendre(n, f).then(p => { prises[n] = p; }, () => {}))).then(() => { pret = true; if (a) ouvrirSalle(); });
  const gain = v => { const g = a.createGain(); g.gain.value = v; return g; }, filtre = (type, f, q = .5) => { const b = a.createBiquadFilter(); b.type = type; b.frequency.value = f; b.Q.value = q; return b; };
  const cote = v => { if (!a.createStereoPanner) return gain(1); const p = a.createStereoPanner(); p.pan.value = v; return p; }, suite = (...n) => { for (let i = 1; i < n.length; i++) n[i - 1].connect(n[i]); return n.at(-1); };
  // Un réglage et sa dernière consigne. N'écrit que ce qui change : une consigne à chaque image encombrerait le moteur.
  const bouton = p => ({ p, but: null }), viser = (b, v, t) => { if (b.but !== null && Math.abs(v - b.but) <= Math.abs(b.but) * .015) return; b.but = v; b.p.setTargetAtTime(v, a.currentTime, t); };

  function construire() {
    entree = gain(1); feutre = filtre('lowpass', JOUR.aigus); sortie = gain(1);
    const pres = filtre('lowshelf', 190), lim = a.createDynamicsCompressor(), arrondi = a.createWaveShaper(); pres.gain.value = 2.5;
    lim.threshold.value = -14; lim.knee.value = 12; lim.ratio.value = 10; lim.attack.value = .003; lim.release.value = .18;
    // Dernier garde-fou : droit jusqu'à .55, puis la crête s'arrondit et ne passe jamais .8.
    const n = 2049, c = new Float32Array(n); for (let i = 0; i < n; i++) { const x = i / (n - 1) * 2 - 1, m = Math.abs(x); c[i] = Math.sign(x) * (m < .55 ? m : .55 + .25 * Math.tanh((m - .55) / .25)); } arrondi.curve = c;
    suite(entree, pres, feutre, lim, gain(.7), arrondi, sortie, a.destination); B = { aigus: bouton(feutre.frequency), niveau: bouton(entree.gain), sortie: bouton(sortie.gain) }; regler(.01); if (pret) ouvrirSalle();
  }
  const lecture = (p, vers, vitesse) => { const s = a.createBufferSource(); s.buffer = p.b; s.loop = true; s.playbackRate.value = vitesse; s.connect(vers); s.start(a.currentTime, hasard() * p.dure); return s; };
  function ouvrirSalle() {
    const p = prises.ambiance; if (salle || !p) return; salle = gain(0); const salleF = filtre('lowpass', nuit ? SALLE.nuit : SALLE.jour); suite(salleF, salle, entree); B.salle = bouton(salle.gain); B.salleF = bouton(salleF.frequency);
    for (const k of [-1, 1]) { const c = cote(k * .75); c.connect(salleF); lecture(p, c, 1 + k * .021); } regler(1.6);
  }
  function regler(t) {
    if (!a) return; const q = nuit ? NUIT : JOUR; viser(B.aigus, q.aigus, t); viser(B.niveau, q.niveau, t);
    if (salle) { viser(B.salle, SALLE.niveau, t); viser(B.salleF, nuit ? SALLE.nuit : SALLE.jour, t); }
  }
  function ouvrir(nom) {
    const p = prises[nom], r = FROTTE[nom], v = { r, corps: filtre('lowpass', r.bas), fin: filtre('highpass', 700), g: gain(0), gc: gain(.8), gf: gain(0), p: cote(0), vide: 0 };
    const g = cote(-.28), d = cote(.28); suite(v.corps, v.gc, g, v.g); suite(v.fin, v.gf, d, v.g); v.g.connect(v.p); v.p.connect(entree);
    v.s = [lecture(p, v.corps, r.lent), lecture(p, v.fin, r.lent * 1.09)]; v.phase = hasard() * 50;
    v.B = { g: bouton(v.g.gain), bas: bouton(v.corps.frequency), grain: bouton(v.gf.gain), x: bouton(v.p.pan ?? gain(1).gain), h: bouton(v.s[0].playbackRate), h2: bouton(v.s[1].playbackRate) }; return voix[nom] = v;
  }
  function fermer(nom) { const v = voix[nom]; delete voix[nom]; for (const s of v.s) { s.stop(); s.disconnect(); } v.p.disconnect(); }

  // A-t-on le droit de sonner ? Le son s'éteint avant de s'arrêter, et revient de la même façon.
  function veiller() {
    if (!a) return; clearTimeout(sommeil); const dort = arret || cachee;
    if (!dort) a.resume?.()?.catch?.(() => {}); viser(B.sortie, dort ? 0 : 1, dort ? .03 : .08); if (dort) sommeil = setTimeout(() => a.suspend?.()?.catch?.(() => {}), 220);
  }
  document.addEventListener('visibilitychange', () => { cachee = document.hidden; veiller(); });

  return {
    charge,
    reveiller() {
      if (a) { if (a.state !== 'running' && !arret && !cachee) a.resume?.()?.catch?.(() => {}); return; }
      try { const C = window.AudioContext || window.webkitAudioContext; a = contexte || new C({ latencyHint: 'interactive' }); construire(); if (!contexte) veiller(); } catch (x) { a = null; console.warn('son', x); }
    },
    tenir(nom, { vitesse = 0, x = 0 } = {}) {
      if (!a) return;
      for (const n in voix) if (n !== nom) { const v = voix[n]; viser(v.B.g, 0, v.r.tombe); }
      const r = FROTTE[nom]; if (!r || !prises[nom] || arret) return;
      const v = voix[nom] ?? ouvrir(nom), w = Number.isFinite(vitesse) ? Math.max(0, vitesse) : 0, k = w * w / (w * w + r.v * w + .02), souffle = 1 + .1 * Math.sin(horloge * 1.7 + v.phase) + .07 * Math.sin(horloge * 4.3 + v.phase * 2);
      const but = r.niveau * (r.fond + (1 - r.fond) * Math.pow(k, .75)) * souffle; viser(v.B.g, but, but > (v.B.g.but ?? 0) ? r.monte : r.tombe);
      viser(v.B.bas, mel(r.bas, r.haut, k), .06); viser(v.B.grain, r.grain * k, .07); viser(v.B.x, borne(x * .85, -COTE, COTE), .05);
      const h = mel(r.lent, r.vif, k) * (1 + .012 * Math.sin(horloge * .9 + v.phase)); viser(v.B.h, h, .09); viser(v.B.h2, h * 1.09, .09); v.vide = 0;
    },
    jouer(nom, { x = 0, force = .7, hauteur = 1 } = {}) {
      const r = BREF[nom]; if (!a || !r || arret || cachee) return; const t = a.currentTime, d = dernier[nom] ??= { t: -9, h: 0, i: hasard() * 8 | 0 }; if (t - d.t < r.attente) return;
      const l = r.prises.filter(n => prises[n]); if (!l.length) return; const p = prises[l[++d.i % l.length]], f = borne(force, 0, 1);
      let h = (hasard() * 2 - 1) * r.ecart; if (Math.abs(h - d.h) < r.ecart * .3) h += h < d.h ? -r.ecart * .4 : r.ecart * .4; d.h = h; d.t = t;
      const s = a.createBufferSource(), c = filtre('lowpass', mel(1800, 9000, f)), g = gain(0), k = cote(borne(x * .85, -COTE, COTE)), v = borne(hauteur, .4, 2.5) * (1 + h), fin = t + (p.dure - p.de) / v;
      s.buffer = p.b; s.playbackRate.value = v; suite(s, c, g, k, entree); g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(r.niveau * mel(.3, 1, f) * mel(.88, 1, hasard()), t + .003);
      while (brefs.length >= VOIX) { const o = brefs.shift(); o.g.gain.cancelScheduledValues(t); o.g.gain.setTargetAtTime(0, t, .015); o.s.stop(t + .1); }
      const o = { s, g }; brefs.push(o); s.onended = () => { const i = brefs.indexOf(o); if (i >= 0) brefs.splice(i, 1); k.disconnect(); }; s.start(t, p.de); s.stop(fin);
    },
    temps(dt) { if (!a || arret) return; horloge += dt; for (const n in voix) { const v = voix[n]; v.vide = v.B.g.but === 0 ? v.vide + dt : 0; if (v.vide > 1.6) fermer(n); } },
    pause(b) { arret = !!b; veiller(); },
    nuit(b) { nuit = !!b; regler(.6); },
  };
}
