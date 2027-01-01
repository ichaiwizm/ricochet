// Fabrication locale de timbres monophoniques. Les positions et les distances
// sont appliquées ensuite, indépendamment de la matière et du geste.
const HZ = 24000;
const TOUR = 2 * Math.PI;
const echantillons = s => Math.round(HZ * s);

export function hasard(graine) {
  let a = graine | 0 || 1;
  return () => {
    a ^= a << 13;
    a ^= a >>> 17;
    a ^= a << 5;
    return (a >>> 0) / 4294967296;
  };
}

// Différence de deux passe-bas. Ramener le bruit à la même énergie quelle
// que soit la largeur du filtre pour régler séparément grain et intensité.
function bande(r, bas, haut) {
  const a = 1 - Math.exp(-TOUR * bas / HZ), b = 1 - Math.exp(-TOUR * haut / HZ);
  const energie = a/(2-a) + b/(2-b) - 2*a*b/(a+b-a*b);
  const niveau = 0.62 / Math.sqrt(energie);
  let grave = 0, aigu = 0;
  return () => {
    const x = 2 * r() - 1;
    grave += a * (x - grave);
    aigu += b * (x - aigu);
    return (aigu - grave) * niveau;
  };
}

function empreinte(ctx, duree, graine) {
  const son = ctx.createBuffer(1, echantillons(duree), HZ);
  const sortie = son.getChannelData(0), r = hasard(graine);
  function ajouter(debut, longueur, onde) {
    const a = echantillons(debut), n = Math.min(echantillons(longueur), sortie.length - a);
    if (n < 2) return;
    for (let i = 0; i < n; ++i) sortie[a+i] += onde(i/HZ, i/(n-1));
  }
  function frotter(debut, longueur, bas, haut, force, attaque = 0.12) {
    const souffle = bande(r, bas, haut);
    ajouter(debut, longueur, (_, u) => {
      const t = u < attaque ? u / attaque : (1-u) / (1-attaque);
      return force * souffle() * t*t*(3-2*t);
    });
  }
  function vibrer(debut, frequence, perte, force) {
    const w = TOUR * frequence;
    ajouter(debut, 7*perte, t => force * Math.sin(w*t) * Math.exp(-t/perte) * Math.min(1, t*2200));
  }
  function grains(debut, longueur, nombre, force) {
    for (let i = 0; i < nombre; ++i) {
      const t = r();
      frotter(debut + longueur*t, 0.002 + 0.008*r(), 850+r()*1300, 4200+r()*3900,
        force * (1-t) * (0.25 + 0.75*r()));
    }
  }
  return { son, r, ajouter, frotter, vibrer, grains };
}

function pas(m, rapide, reception = false) {
  const { r, vibrer, frotter, grains } = m;
  // En course, attaque de l’avant-pied et déroulé raccourci. Les résonances
  // appartiennent à la semelle et à la dalle, l’allure change leur attaque.
  const roule = (rapide ? 0.023 : 0.051) * (0.8 + 0.4*r());
  const leve = rapide ? 0.117 : 0.208;
  const pointe = rapide ? 0.68 : 1;
  vibrer(0, 94, 0.023, 0.16 * pointe);
  vibrer(0.001, 226, 0.012, 0.092 * pointe);
  frotter(0, 0.053, 48, 390, 0.198 * pointe, 0.06);
  frotter(0.001, 0.024, 470, 3400, rapide ? 0.144 : 0.084);
  vibrer(roule, 148, 0.018, 0.139);
  vibrer(roule + 0.001, 472, 0.009, 0.054);
  frotter(roule, 0.084, 128, 1780, 0.148, 0.07);
  grains(roule, 0.035, 13, 0.076);
  if (reception) {
    vibrer(0.007, 69, 0.043, 0.2);
    frotter(0.02, 0.189, 79, 1100, 0.122);
    frotter(0.079, 0.242, 620, 4100, 0.064, 0.26);
  } else {
    frotter(leve, 0.073, 430, 3700, 0.038, 0.52);
    grains(leve + 0.021, 0.048, 8, 0.040);
  }
}

function boucle(m, debut, force) {
  // Petite boucle tenue contre la toile. Les partiels meurent avant le tissu.
  m.frotter(debut, 0.013, 1200, 7300, 0.18 * force);
  m.vibrer(debut, 1316, 0.011, 0.058 * force);
  m.vibrer(debut, 2982, 0.006, 0.042 * force);
  m.vibrer(debut, 5591, 0.004, 0.024 * force);
}

function etui(m, rendu) {
  const { r, vibrer, frotter, grains } = m;
  const prise = rendu ? 0.084 : 0.028;
  frotter(0, 0.178, 470, 3950, 0.103, 0.34);
  grains(0.018, 0.083, 18, 0.067);
  vibrer(prise, 386, 0.016, 0.092);
  vibrer(prise, 777, 0.008, 0.063);
  frotter(prise, 0.03, 170, 1970, 0.147);
  boucle(m, prise + 0.011, 1);
  boucle(m, prise + 0.042 + r()*0.02, rendu ? 0.76 : 0.42);
  frotter(prise + 0.054, 0.218, 350, 2360, 0.063, 0.47);
}

function aile(m) {
  const { r, ajouter, frotter } = m;
  const rauque = bande(r, 55, 180);
  function cri(debut, duree, base) {
    let phase = 0;
    const tremble = (32 + 11*r()) * TOUR;
    frotter(debut, duree, 1140, 3640, 0.14);
    ajouter(debut, duree, (t, u) => {
      const souffle = rauque();
      const inflexion = 0.43 * (1 - Math.exp(-u*21)) - 0.55 * u*u;
      const hz = base * (0.82 + inflexion + 0.02*Math.sin(t*tremble) + souffle*0.043);
      phase += hz * TOUR/HZ;
      const appel = Math.sin(phase) + 0.42*Math.sin(2*phase)
        + 0.29*Math.sin(3*phase + 0.3) + 0.12*Math.sin(5*phase);
      return appel * (0.37 + souffle*0.115) * Math.min(1, u*13) * (1-u*u);
    });
  }
  const duree = 0.33 + 0.29*r();
  cri(0, duree, 994 + 152*r());
  if (r() < 0.65) cri(duree + 0.16, 0.18 + 0.13*r(), 889 + 134*r());
}

// Durée de la source en secondes et gestes élémentaires qui la composent.
const GESTES = new Map([
  ['marche', [0.32, m => pas(m, false)]],
  ['course', [0.21, m => pas(m, true)]],
  ['reception', [0.36, m => pas(m, true, true)]],
  ['prendre', [0.34, m => etui(m, false)]],
  ['rendre', [0.39, m => etui(m, true)]],
  ['signe', [0.37, m => {
    m.frotter(0, 0.16, 455, 3150, 0.085, 0.54);
    m.frotter(0.132, 0.221, 316, 3680, 0.093, 0.45);
    m.grains(0.18, 0.056, 11, 0.029);
  }]],
  ['appui', [0.23, m => {
    m.frotter(0, 0.038, 165, 2660, 0.245, 0.06);
    m.vibrer(0.003, 214, 0.016, 0.191);
    m.vibrer(0.004, 616, 0.009, 0.09);
    m.frotter(0.042, 0.172, 350, 3506, 0.069, 0.28);
    m.grains(0.013, 0.031, 11, 0.083);
  }]],
  ['glisse', [.78, m => {
    m.frotter(0, .66, 94, 1220, .132, .20);
    m.frotter(.055, .58, 640, 3800, .068, .29);
    m.grains(.046, .54, 46, .062);
    boucle(m,.58,.21);
  }]],
  ['sceau', [.31, m => {
    m.frotter(0,.068,330,2680,.082);
    m.vibrer(.021,1080,.052,.08);
    m.grains(.019,.074,6,.053);
  }]],
  ['saut', [0.29, m => {
    m.frotter(0, 0.077, 137, 2400, 0.181);
    m.grains(0.009, 0.06, 21, 0.117);
    m.frotter(0.03, 0.24, 255, 3080, 0.071, 0.31);
    boucle(m, 0.075, 0.41);
  }]],
  ['fin', [0.45, m => {
    // Le rabat et l’attache du sac, sans signal musical.
    m.frotter(0, 0.23, 240, 2780, 0.10, 0.43);
    m.vibrer(0.097, 182, 0.022, 0.094);
    boucle(m, 0.143, 0.81);
    boucle(m, 0.166, 0.49);
    m.frotter(0.194, 0.232, 660, 3220, 0.043, 0.23);
  }]],
  ['goeland', [1.12, aile]],
]);

// Sous la modulation de la vague ou du vent, de petits événements irréguliers
// donnent à chaque matière sa propre attaque. Leur fin précède le raccord.
function bulles({ ajouter, r }) {
  for (let i = 0; i < 215; ++i) {
    const frequence = 810 + 3530 * r(), force = 0.1 + 0.39*r();
    ajouter(r()*3.73, 0.006 + 0.018*r(), (t, u) =>
      force * Math.sin(TOUR * frequence*t*(1 + 0.14*u)) * Math.min(1, u*39) * (1-u)**3);
  }
}

function feuilles({ frotter, grains, r }) {
  for (let i = 0; i < 63; ++i) {
    const t = r()*3.62;
    frotter(t, 0.021 + 0.081*r(), 700, 4900, 0.25 + 0.54*r(), 0.35);
    grains(t, 0.08, 7, 0.49);
  }
}

function plis({ frotter, r }) {
  for (let i = 0; i < 17; ++i) {
    const t = r()*3.51;
    frotter(t, 0.05 + 0.11*r(), 104, 720, 0.91, 0.17);
    frotter(t + 0.07, 0.029 + 0.053*r(), 460, 2610, 0.34);
  }
}

const SOUFFLES = {
  eau: [95, 690, 24170],
  ecume: [575, 4900, 61571, bulles],
  feuillage: [1080, 6700, 8875, feuilles],
  toile: [205, 1570, 7357, plis],
  vetement: [375, 2410, 3167],
};

export function matieres(ctx) {
  const cache = new Map();
  function geste(nom, variante) {
    const fiche = GESTES.get(nom);
    if (!fiche) return null;
    const cle = nom + variante;
    if (!cache.has(cle)) {
      let graine = 0x4814c9;
      for (let i = 0; i < cle.length; i++) graine = Math.imul(graine ^ cle.charCodeAt(i), 16777619);
      const m = empreinte(ctx, fiche[0], graine);
      fiche[1](m);
      cache.set(cle, m.son);
    }
    return cache.get(cle);
  }
  function souffle(nom) {
    // Les vitesses et les départs varient selon le lieu. Le filtre est amorcé
    // avant la boucle et le bord raccordé par fondu à énergie constante.
    const [bas, haut, graine, details] = SOUFFLES[nom];
    const m = empreinte(ctx, 3.783, graine);
    const x = m.son.getChannelData(0), bruit = bande(m.r, bas, haut);
    const fondu = echantillons(0.094);
    for (let i = 0; i < x.length; ++i) x[i] = bruit();
    for (let i = 0; i < fondu; ++i) {
      const a = i * Math.PI / (2 * fondu);
      x[i] = Math.sin(a) * x[i] + Math.cos(a) * bruit();
    }
    details?.(m);
    return m.son;
  }
  return { geste, souffle };
}
