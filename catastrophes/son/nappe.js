/* Un bruit qui dure, sans boucle : des miettes de vraies prises prises au hasard, qui se recouvrent. Rien ne revient deux fois pareil.
   Une couche = { f: famille ou [familles], grain: [court, long], recouvre, allure: [bas, haut], gain, filtre?: { type, f, q } }. */
const AVANCE = 0.14;   // secondes préparées d'avance : une image en retard ne fait pas de trou

export function nappe(table, mat, modele) {
  const { ctx } = table, { r } = mat, couches = modele.couches.map(m => {
    const sortie = ctx.createGain(); sortie.gain.value = m.gain ?? 1; let entree = sortie, filtre = null;
    if (m.filtre) { filtre = ctx.createBiquadFilter(); filtre.type = m.filtre.type; filtre.frequency.value = m.filtre.f; filtre.Q.value = m.filtre.q ?? 1; filtre.connect(sortie); entree = filtre; }
    return { m, sortie, entree, filtre, familles: [].concat(m.f), prochain: 0, allure: 1, vif: 1, pose: m.gain ?? 1 };
  });
  const n = {
    p: [0, 0, 0], cible: 0, niveau: 0, monte: modele.monte ?? 0.15, tombe: modele.tombe ?? 0.6, piste: null, couches, choisir: null,
    regler(i, { gain, f, q, allure, vif }) {
      const c = couches[i], t = ctx.currentTime;
      if (gain !== undefined && Math.abs(gain - c.pose) > 0.01 * (c.pose + 0.01)) { c.pose = gain; c.sortie.gain.setTargetAtTime(gain, t, 0.06); }
      if (f !== undefined && c.filtre && Math.abs(f - (c.hz ?? 0)) > 0.008 * f) { c.hz = f; c.filtre.frequency.setTargetAtTime(f, t, 0.05); }
      if (q !== undefined && c.filtre) c.filtre.Q.value = q;
      if (allure !== undefined) c.allure = allure; if (vif !== undefined) c.vif = vif;
    },
    avancer(dt) {
      const t = ctx.currentTime, k = 1 - Math.exp(-dt / (n.cible > n.niveau ? n.monte : n.tombe)); n.niveau += (n.cible - n.niveau) * k;
      if (n.niveau < 0.002 && n.cible < 0.002) { if (n.piste) lacher(); return; }
      if (!n.piste) { n.piste = table.tenir(); if (!n.piste) return; for (const c of couches) { c.sortie.connect(n.piste.vol); c.prochain = t; } n.piste.vol.gain.cancelScheduledValues(t); n.piste.vol.gain.setValueAtTime(0, t); n.piste.envoi.gain.setValueAtTime((modele.salle ?? 0.25) * 0.16, t); n.dit = -1; n.ou = 1e9; n.piste.sombre = modele.sombre ?? 1; }
      if (Math.abs(n.niveau - n.dit) > 0.02 * n.niveau) { n.dit = n.niveau; n.piste.vol.gain.setTargetAtTime(n.niveau, t, 0.03); }
      const d = table.distance(n.p), ecart = Math.abs(d - n.ou) + Math.hypot(n.p[0] - n.piste.p[0], n.p[1] - n.piste.p[1], n.p[2] - n.piste.p[2]);
      if (ecart > 0.15) { table.placer(n.piste, n.p, n.ou > 1e8 ? 0 : 0.04); n.ou = d; }
      for (const c of couches) { if (c.prochain < t - 0.3) c.prochain = t; for (let g = 0; c.prochain < t + AVANCE && g < 12; g++) miette(c); }
    },
    taire() { n.cible = 0; }, couper() { n.cible = n.niveau = 0; if (n.piste) lacher(); },
  };
  function miette(c) {
    const m = c.m, f = n.choisir?.(c) ?? r.parmi(c.familles), v = mat.tirer(f), t = Math.max(ctx.currentTime + 0.003, c.prochain);
    const allure = c.allure * r.entre(...(m.allure ?? [0.92, 1.08])); let long = r.entre(...m.grain); if (!v) { c.prochain = t + long; return; }
    long = Math.min(long, v[1] / allure * 0.98); const debut = r() * Math.max(0, v[1] - long * allure), fondu = long * (m.sec ? 0.12 : 0.45), g = r.entre(0.7, 1.15);
    const src = ctx.createBufferSource(), env = ctx.createGain(), e = env.gain; src.buffer = mat.sons[f].b; src.playbackRate.value = allure;
    e.setValueAtTime(0, t); e.linearRampToValueAtTime(g, t + fondu); e.setValueAtTime(g, t + long - fondu); e.linearRampToValueAtTime(0, t + long);
    src.connect(env).connect(c.entree); src.start(t, v[0] + debut, long * allure + 0.01); src.onended = () => { src.disconnect(); env.disconnect(); };
    c.prochain = t + long / (m.recouvre * c.vif) * r.entre(0.65, 1.35);
  }
  function lacher() { const s = n.piste, t = ctx.currentTime; n.piste = null; s.vol.gain.cancelScheduledValues(t); s.vol.gain.setTargetAtTime(0, t, 0.02); for (const c of couches) { const o = c.sortie; setTimeout(() => { if (n.piste !== s) try { o.disconnect(s.vol); } catch {} }, 200); } s.tenue = false; s.fin = t + 0.2; s.niveau = 0; s.env = { gain: { cancelScheduledValues() {}, setTargetAtTime() {} } }; s.src = { stop() {} }; }
  return n;
}
