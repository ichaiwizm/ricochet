/* La table de mixage : des pistes placées dans l'espace, la ville qui répond, et la protection de sortie.
   Une piste = volume, grave de l'air, direction. Ses nœuds servent toute la partie : seul le lecteur d'un bruit est neuf. */
const PLEINES = 14, PISTES = 44, SON = 340, PRES = 12, PENTE = 0.85;   // oreilles complètes, pistes, m/s, distance sans perte, décroissance
export const SORTIE = { seuil: -7, genou: 5, taux: 14, attaque: 0.003, retour: 0.22, rendu: 0.84 };

export function table(ctx) {
  const entree = ctx.createGain(), volume = ctx.createGain(), garde = ctx.createDynamicsCompressor(), plafond = ctx.createWaveShaper(), rendu = ctx.createGain();
  garde.threshold.value = SORTIE.seuil; garde.knee.value = SORTIE.genou; garde.ratio.value = SORTIE.taux; garde.attack.value = SORTIE.attaque; garde.release.value = SORTIE.retour; rendu.gain.value = SORTIE.rendu;
  const c = new Float32Array(4097); for (let i = 0; i < 4097; i++) { const x = (i - 2048) / 2048 * 1.5, a = Math.abs(x); c[i] = a < 0.7 ? x : Math.sign(x) * (0.7 + 0.25 * Math.tanh((a - 0.7) / 0.25)); }   // jamais au-delà de 0,95
  plafond.curve = c; const serre = ctx.createGain(); serre.gain.value = 1 / 1.5;
  entree.connect(garde).connect(rendu).connect(serre).connect(plafond).connect(volume).connect(ctx.destination);

  // La ville répond : quelques façades de carton, mates, puis le dehors. Le champ renvoyé ne faiblit pas avec la distance.
  const salle = ctx.createConvolver(), retour = ctx.createGain(); retour.gain.value = 0.5; salle.buffer = reponse(ctx); salle.connect(retour).connect(entree);

  const pistes = [], oreille = { p: [0, 11, 34], a: [0, 0, -1] };
  for (let i = 0; i < PISTES; i++) {
    const vol = ctx.createGain(), air = ctx.createBiquadFilter(), ou = ctx.createPanner(), envoi = ctx.createGain();
    air.type = 'lowpass'; air.Q.value = 0.3; vol.gain.value = 1; ou.panningModel = i < PLEINES ? 'HRTF' : 'equalpower'; ou.distanceModel = 'inverse'; ou.refDistance = PRES; ou.rolloffFactor = PENTE; ou.maxDistance = 1000;
    vol.connect(air).connect(ou).connect(entree); air.connect(envoi).connect(salle); envoi.gain.value = 0;
    pistes.push({ i, vol, air, ou, envoi, fin: -1, niveau: 0, env: null, src: null, tenue: false, p: [0, 0, 0] });
  }
  const poser = (o, nom, x, y, z, quand, doux) => {
    if (o[nom + 'X']) { for (const [k, v] of [['X', x], ['Y', y], ['Z', z]]) { const a = o[nom + k]; if (doux) a.setTargetAtTime(v, quand, doux); else { a.cancelScheduledValues(quand); a.setValueAtTime(v, quand); } } return; }
    if (nom === 'position') o.setPosition(x, y, z);
  };
  const distance = p => Math.hypot(p[0] - oreille.p[0], p[1] - oreille.p[1], p[2] - oreille.p[2]);
  const perte = d => PRES / (PRES + PENTE * Math.max(0, d - PRES));
  const grave = (d, p) => Math.max(1500, 19000 * Math.exp(-d / 95) * (derriere(p, d) ? 0.72 : 1));
  const derriere = (p, d) => d > 1 && (p[0] - oreille.p[0]) * oreille.a[0] + (p[1] - oreille.p[1]) * oreille.a[1] + (p[2] - oreille.p[2]) * oreille.a[2] < -0.3 * d;

  function ecoute(p, a) {
    const t = ctx.currentTime, l = ctx.listener, n = Math.hypot(a[0], a[1], a[2]) || 1;
    for (let k = 0; k < 3; k++) { oreille.p[k] = p[k]; oreille.a[k] = a[k] / n; }
    const [x, y, z] = oreille.a, h = Math.hypot(x, z), ux = h > 0.02 ? -x * y / h : 0, uy = h > 0.02 ? h : 0, uz = h > 0.02 ? -z * y / h : -1;   // le haut, droit sur le regard
    if (l.positionX) { l.positionX.setTargetAtTime(p[0], t, 0.03); l.positionY.setTargetAtTime(p[1], t, 0.03); l.positionZ.setTargetAtTime(p[2], t, 0.03); const v = [x, y, z, ux, uy, uz]; ['forwardX', 'forwardY', 'forwardZ', 'upX', 'upY', 'upZ'].forEach((k, i) => l[k].setTargetAtTime(v[i], t, 0.03)); } else { l.setPosition(...p); l.setOrientation(x, y, z, ux, uy, uz); }
  }
  /** Une piste libre, sinon la plus discrète si le nouveau bruit la dépasse nettement. Les plus forts ont les oreilles complètes. */
  function prendre(niveau, tenue) {
    const t = ctx.currentTime, fort = niveau > 0.16 || tenue; let libre = null, faible = null;
    for (const s of pistes) { if (s.tenue) continue; if (s.fin < t) { if (!libre || (fort ? s.i < PLEINES && libre.i >= PLEINES : s.i >= PLEINES && libre.i < PLEINES)) libre = s; } else if (!faible || s.niveau < faible.niveau) faible = s; }
    if (libre) return libre; if (!faible || faible.niveau > niveau * 0.6) return null;
    faible.env.gain.cancelScheduledValues(t); faible.env.gain.setTargetAtTime(0, t, 0.006); try { faible.src.stop(t + 0.05); } catch {}
    return faible;
  }
  function placer(s, p, doux = 0) { const t = ctx.currentTime, d = distance(p), f = grave(d, p) * (s.sombre ?? 1); s.p[0] = p[0]; s.p[1] = p[1]; s.p[2] = p[2]; poser(s.ou, 'position', p[0], p[1], p[2], t, doux); if (doux) s.air.frequency.setTargetAtTime(f, t, doux); else { s.air.frequency.cancelScheduledValues(t); s.air.frequency.setValueAtTime(f, t); } return d; }

  /** Un bruit bref. `v` = [début, durée] dans la prise. Rend l'instant où il arrive à l'oreille, ou 0 s'il n'a pas de place. */
  function jouer(b, v, { p, gain = 1, allure = 1, quand = 0, debut = 0, duree = Infinity, entree: e = 0.002, sortie = 0.06, salle: m = 0.25, sombre = 1 }) {
    const d = distance(p), niveau = gain * perte(d); if (niveau < 0.0025) return 0;
    const s = prendre(niveau, false); if (!s) return 0;
    const t0 = ctx.currentTime, t = Math.max(t0 + 0.004, t0 + quand + Math.min(0.45, d / SON)), long = Math.min(duree, (v[1] - debut) / allure); if (long < 0.01) return 0;
    const src = ctx.createBufferSource(), env = ctx.createGain(), g = env.gain; src.buffer = b; src.playbackRate.value = allure; src.connect(env).connect(s.vol);
    const a = Math.min(e, long * 0.3), z = Math.min(sortie, long * 0.5); g.setValueAtTime(0, t); g.linearRampToValueAtTime(gain, t + a); g.setValueAtTime(gain, t + long - z); g.linearRampToValueAtTime(0, t + long);
    s.sombre = sombre; placer(s, p); s.vol.gain.cancelScheduledValues(t0); s.vol.gain.setValueAtTime(1, t0); s.envoi.gain.cancelScheduledValues(t0); s.envoi.gain.setValueAtTime(m * 0.16, t0);
    src.start(t, v[0] + debut, long * allure + 0.02); s.fin = t + long; s.niveau = niveau; s.env = env; s.src = src; src.onended = () => { src.disconnect(); env.disconnect(); };
    return t;
  }
  return { ctx, entree, volume, garde, pistes, oreille, ecoute, prendre, placer, distance, perte, jouer,
    /** Une piste gardée pour un bruit qui dure. */
    tenir() { const s = prendre(1, true); if (s) { s.tenue = true; s.fin = Infinity; s.sombre = 1; s.vol.gain.value = 0; } return s; },
    get prises() { const t = ctx.currentTime; let n = 0; for (const s of pistes) if (s.tenue || s.fin > t) n++; return n; } };
}

/** Réponse d'une petite ville de carton en plein air : cinq renvois mats de façades, puis une queue courte et sombre, différente à chaque oreille. */
function reponse(ctx) {
  const sr = ctx.sampleRate, n = Math.floor(sr * 1.3), b = ctx.createBuffer(2, n, sr); let g = 12345; const h = () => ((g = (g * 16807) % 2147483647) / 2147483647) * 2 - 1;
  for (let c = 0; c < 2; c++) {
    const x = b.getChannelData(c); let bas = 0;
    for (let i = 0; i < n; i++) { const t = i / sr, coupe = 0.08 + 0.35 * Math.exp(-t * 6); bas += coupe * (h() - bas); x[i] = bas * Math.exp(-t * 5.2) * Math.min(1, t / 0.03) * 0.5; }
    for (const [t, a] of c ? [[0.031, 0.5], [0.067, 0.34], [0.118, 0.26], [0.171, 0.16], [0.263, 0.1]] : [[0.026, 0.46], [0.074, 0.38], [0.109, 0.22], [0.187, 0.17], [0.241, 0.11]]) { const k = Math.floor(t * sr), l = Math.floor(0.0022 * sr); for (let i = 0; i < l; i++) x[k + i] += a * 0.5 * (0.5 - 0.5 * Math.cos(2 * Math.PI * i / l)) * (1 + 0.4 * h()); }
  }
  return b;
}
