// Le moteur, les roues et les chocs, fabriqués par le navigateur. Aucun enregistrement.
export function creerSon(reglages) {
  let a, sortie, moteur, souffle, roule, bruit, freins; const niveau = () => reglages.son ? reglages.volume : 0;
  function ouvrir() {
    if (a) { a.resume(); return; } a = new AudioContext; sortie = a.createGain(); sortie.gain.value = niveau(); const c = a.createDynamicsCompressor(); sortie.connect(c).connect(a.destination);
    bruit = a.createBuffer(1, a.sampleRate * 2, a.sampleRate); const d = bruit.getChannelData(0); for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    const boucle = (type, f, q) => { const s = a.createBufferSource(), x = a.createBiquadFilter(), g = a.createGain(); s.buffer = bruit; s.loop = true; x.type = type; x.frequency.value = f; x.Q.value = q; g.gain.value = 0; s.connect(x).connect(g).connect(sortie); s.start(); return { x, g }; };
    // Un diesel : des coups graves et réguliers, un peu inégaux, étouffés par le capot.
    const onde = a.createPeriodicWave(new Float32Array([0, .5, .9, .35, .7, .22, .3, .12, .2, .08]), new Float32Array(10)), g = a.createGain(), f = a.createBiquadFilter(); f.type = "lowpass"; f.frequency.value = 500; g.gain.value = .0; const os = [1, 1.007].map(k => { const o = a.createOscillator(); o.setPeriodicWave(onde); o.connect(f); o.start(); return { o, k }; }); f.connect(g).connect(sortie); moteur = { os, f, g };
    souffle = boucle("bandpass", 900, .7); roule = boucle("lowpass", 260, .4); freins = boucle("bandpass", 2300, 5);
  }
  const coup = (f, duree, force, type = "lowpass", q = 1) => { const s = a.createBufferSource(), x = a.createBiquadFilter(), g = a.createGain(), t = a.currentTime; s.buffer = bruit; x.type = type; x.Q.value = q; x.frequency.setValueAtTime(f, t); x.frequency.exponentialRampToValueAtTime(Math.max(50, f * .35), t + duree); g.gain.setValueAtTime(force, t); g.gain.exponentialRampToValueAtTime(.0008, t + duree); s.connect(x).connect(g).connect(sortie); s.start(t, Math.random() * 1.5, duree + .02); };
  const note = (f, t0, duree, force) => { const o = a.createOscillator(), g = a.createGain(), t = a.currentTime + t0; o.type = "triangle"; o.frequency.value = f; g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(force, t + .012); g.gain.exponentialRampToValueAtTime(.0008, t + duree); o.connect(g).connect(sortie); o.start(t); o.stop(t + duree + .02); };
  let dernier = 0;
  return {
    ouvrir, suspendre: () => a?.suspend(), reprendre: () => a?.resume(), regler: () => sortie?.gain.setTargetAtTime(niveau(), a.currentTime, .03),
    suivre(b, gaz, frein) { if (!a) return; const t = a.currentTime, r = Math.max(600, b.regime), v = Math.abs(b.v), vers = (p, x, k = .05) => p.setTargetAtTime(x, t, k); for (const { o, k } of moteur.os) vers(o.frequency, r / 60 * 1.5 * k); vers(moteur.f.frequency, 240 + r * .22 + gaz * 420); vers(moteur.g.gain, .1 + .13 * gaz + r * .00003); vers(souffle.g.gain, .006 + gaz * .02); vers(souffle.x.frequency, 500 + r * .5); vers(roule.g.gain, b.sol ? Math.min(.34, v * .022) : 0); vers(roule.x.frequency, 160 + v * 22); vers(freins.g.gain, frein && v > 3 && b.sol ? .012 : 0); },
    choc(casse, v, x, y) { if (!a) return; if (casse) { coup(700, .22, .8); coup(2600, .16, .3, "bandpass", .8); coup(180, .16, .9); return; } if (a.currentTime - dernier < .035 || v < 1) return; dernier = a.currentTime; const k = Math.min(1, v / 7), m = x === 1 || y === 1, p = x === 2 || y === 2; p ? coup(m ? 420 : 260, .09, .34 * k) : m ? (coup(190, .25, .9 * k), coup(1500, .1, .2 * k, "bandpass", 2)) : coup(600, .12, .25 * k); },
    fin(bien) { if (!a) return; (bien ? [392, 523, 659, 784] : [330, 277, 220]).forEach((f, i) => note(f, i * .13, bien && i === 3 ? .8 : .34, .22)); },
  };
}
