// Une position en mètres par source. Les axes et les vecteurs avant et haut de
// l’écoute sont ceux de la caméra Three. Le panoramique reste dans Web Audio.
const AIR = 340.3;
const limite = x => Math.max(0, Math.min(1, x));
const lointain = (d, portee) => {
  const x = limite((portee - d) / (0.4 * portee));
  return x*x * (3 - 2*x);
};

function poser(noeud, axe, x, y, z) {
  noeud[axe + 'X'].value = x;
  noeud[axe + 'Y'].value = y;
  noeud[axe + 'Z'].value = z;
}

function placer(noeud, x, y, z) {
  if (noeud.positionX) poser(noeud, 'position', x, y, z);
  else noeud.setPosition(x, y, z);
}

export function espace(ctx) {
  const entree = ctx.createGain(), garde = ctx.createWaveShaper(), sortie = ctx.createGain();
  const courbe = new Float32Array(4097);
  for (let i = 0; i < courbe.length; ++i) {
    const x = i / 2048 - 1, a = Math.abs(x);
    courbe[i] = a < 0.62 ? x : Math.sign(x) * (0.62 + 0.31*Math.tanh((a-0.62)/0.31));
  }
  garde.curve = courbe;
  sortie.gain.value = 0;
  entree.connect(garde).connect(sortie).connect(ctx.destination);

  const oreille = { x: 0, y: 0, z: 0 };
  const distance = p => Math.hypot(p.x-oreille.x, p.y-oreille.y, p.z-oreille.z);
  const retard = p => distance(p) / AIR;
  function ecouter(camera) {
    const m = camera.matrixWorld.elements, l = ctx.listener;
    oreille.x = m[12]; oreille.y = m[13]; oreille.z = m[14];
    placer(l, m[12], m[13], m[14]);
    if (l.forwardX) {
      poser(l, 'forward', -m[8], -m[9], -m[10]);
      poser(l, 'up', m[4], m[5], m[6]);
    } else l.setOrientation(-m[8], -m[9], -m[10], m[4], m[5], m[6]);
  }

  function piste(precise) {
    const air = ctx.createBiquadFilter(), niveau = ctx.createGain(), point = ctx.createPanner();
    air.type = 'lowpass';
    air.Q.value = -3;
    point.panningModel = precise ? 'HRTF' : 'equalpower';
    point.distanceModel = 'inverse';
    point.rolloffFactor = 1;
    niveau.gain.value = 0;
    niveau.connect(air).connect(point).connect(entree);

    // L’atténuation en 1/r est appliquée une seule fois par le nœud spatial.
    // Les sources étendues ont un rayon intérieur où leur niveau reste stable.
    let dernier = -1;
    function situer(p, rayon) {
      placer(point, p.x, p.y, p.z);
      point.refDistance = rayon;
    }
    function regler(d, gain, douceur) {
      const t = ctx.currentTime;
      const coupure = Math.min(ctx.sampleRate * 0.45, 13600 / (1 + 0.051*d));
      if (douceur) {
        niveau.gain.setTargetAtTime(gain, t, douceur);
        if (Math.abs(d - dernier) < 0.32) return;
        air.frequency.setTargetAtTime(coupure, t, douceur);
      } else {
        niveau.gain.value = gain;
        air.frequency.value = coupure;
      }
      dernier = d;
    }
    return { niveau, situer, regler, source: null };
  }

  // Tous les impacts réutilisent ces voies. Laisser finir un son hors champ,
  // sans créer en permanence de nouveaux filtres de tête pour chaque pied.
  const voix = [], fonds = [];
  let facteur = 1;
  function rythme(valeur) {
    // Quand la personne s’arrête sur sa marque, les sons courts finissent
    // naturellement. Le menu est le seul à suspendre la sortie entière.
    if (!(valeur > 0) || valeur === facteur) return;
    facteur = valeur;
    for (const voie of [...voix, ...fonds]) {
      if (voie.source && voie.vitesse)
        voie.source.playbackRate.setTargetAtTime(voie.vitesse * facteur, ctx.currentTime, 0.012);
    }
  }
  function lancer(voie, son, vitesse, suivre) {
    const source = ctx.createBufferSource();
    source.buffer = son;
    voie.vitesse = suivre ? vitesse : 0;
    source.playbackRate.value = suivre ? vitesse * facteur : vitesse;
    source.connect(voie.niveau);
    voie.source = source;
    return source;
  }
  function jouer(son, p, gain, { vitesse = 1, rayon = 1, portee = 35, suivre = false } = {}) {
    const d = distance(p);
    if (!son || !Number.isFinite(d) || d >= portee || !(gain > 0)) return;
    let voie = voix.find(v => !v.source);
    if (!voie) {
      if (voix.length >= 12) return;
      voie = piste(true);
      voix.push(voie);
    }
    voie.situer(p, rayon);
    voie.regler(d, gain * lointain(d, portee), 0);
    const source = lancer(voie, son, vitesse, suivre);
    source.onended = () => {
      source.disconnect();
      voie.source = null;
    };
    source.start(ctx.currentTime + Math.max(0.003, d / AIR));
  }

  function continu(son, p, rayon, portee, vitesse, depart, suivre = false) {
    const voie = piste(false);
    const source = lancer(voie, son, vitesse, suivre);
    source.loop = true;
    voie.situer(p, rayon);
    fonds.push(voie);
    source.start(0, son.duration * depart);
    return (gain, position) => {
      if (position) {
        p = position;
        voie.situer(p, rayon);
      }
      const d = distance(p);
      voie.regler(d, gain * lointain(d, portee), 0.046);
    };
  }

  function volume(ouvert) {
    sortie.gain.setTargetAtTime(ouvert ? 0.76 : 0, ctx.currentTime, ouvert ? 0.035 : 0.008);
  }
  function fermer() {
    sortie.disconnect();
    for (const voie of [...voix, ...fonds]) {
      if (voie.source) {
        voie.source.onended = null;
        voie.source.stop();
        voie.source.disconnect();
        voie.source = null;
      }
      voie.niveau.disconnect();
    }
    entree.disconnect();
    garde.disconnect();
  }
  return { jouer, continu, ecouter, retard, rythme, volume, fermer };
}
