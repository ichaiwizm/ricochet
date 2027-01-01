import { borne, doux, entre, expressions, nuance, poser, tau } from './volume.js';

// Coupe de profil. Chaque ligne donne hauteur, demi-largeur, pointe du
// visage, arrière du crâne puis aplatissement des pommettes. La mâchoire
// rejoint le cou derrière le menton. Le nez reste solidaire de la peau.
const crane = [
  [-58, .01, 59, 58.98, 0],
  [-56, 16, 73, 37, .08],
  [-52, 27, 82, 16, .15],
  [-46, 38, 88, -7, .18],
  [-35, 54, 91, -34, .24],
  [-23, 67, 93, -50, .26],
  [-10, 78, 96, -64, .29],
  [  6, 86, 97, -79, .29],
  [ 22, 92, 96, -91, .30],
  [ 36, 95, 96, -99, .32],
  [ 58, 96, 95,-107, .33],
  [ 74, 95, 95,-110, .31],
  [ 88, 96, 98,-109, .29],
  [107, 96, 98,-105, .25],
  [130, 91, 93, -97, .21],
  [150, 79, 83, -84, .16],
  [166, 59, 63, -61, .10],
  [177, 37, 39, -38, .04],
  [183, 15, 17, -16, 0],
  [184, .01, .01,-.01, 0],
];

function coupe(y) {
  let i = 1;
  while (i < crane.length-1 && y > crane[i][0]) i++;
  const a = crane[Math.max(i-2,0)], b = crane[i-1];
  const c = crane[i], d = crane[Math.min(i+1, crane.length-1)];
  const h = c[0] - b[0], u = borne((y-b[0])/h);
  function valeur(k) {
    const m = h * (c[k] - a[k]) / (c[0] - a[0]);
    const n = h * (d[k] - b[k]) / (d[0] - b[0]);
    return entre(b[k], c[k], u*u*(3-2*u)) + u*(1-u)*((1-u)*m - u*n);
  }
  return [valeur(1), valeur(2), valeur(3), valeur(4)];
}

function tache(x, y, cx, cy, l, h) {
  return Math.exp(-(((x-cx)/l)**2 + ((y-cy)/h)**2));
}

function surface(x, y, cosinus, profil, joie) {
  const [, avant, arriere, plat] = profil;
  const z = .5 * (avant + arriere + (avant-arriere)*cosinus*
    (1+plat*Math.max(0,1-cosinus*cosinus)*(cosinus>0 ? 1 : .15)));
  if (cosinus <= 0) return z;
  const q = Math.abs(x);
  const relief =
    3.7*tache(q,y,39,84,29,12) - 5.2*tache(q,y,39,58,27,17)
    + (5.4+joie*2.8)*tache(q,y,54,23+5*joie,25,17)
    - 1.8*tache(q,y,68,-7,14,18)
    + 9.5*tache(q,y,0,49,10,35) + 18.5*tache(q,y,0,26,11,10)
    + 8.5*tache(q,y,12,21,6,6) + 3.7*tache(q,y,0,16,3,5)
    + 1.6*tache(q,y,4,9,2.9,6)
    + 2.5*tache(q,y,0,-6,25,11)
    - 2.5*tache(q,y,0,-28,18,4)
    + 2.4*tache(q,y,0,-40,21,7)
    - joie*2.4*tache(q,y,38,3,5,6);
  return z + doux(.08,.55,cosinus)*relief;
}

// Même surface analytique pour les lèvres, les paupières et les taches de rousseur.
export function peau(x, y, joie = 0) {
  const profil = coupe(y);
  return surface(x,y,Math.sqrt(Math.max(0,1-(x/profil[0])**2)),profil,joie);
}

function teinte(x, y, z) {
  const q = Math.abs(x), face = doux(4,58,z);
  let c = nuance(0xbc6443,0x874432,.58*doux(8,-49,y));
  c = nuance(c,0xe48754,face*(.72-.35*doux(38,89,q)));
  c = nuance(c,0xe86942,face*(.88*tache(q,y,52,29,30,17)+.61*tache(q,y,3,23,19,12)));
  c = nuance(c,0xffad6e,face*(.57*tache(q,y,0,31,9,6)+.28*tache(q,y,44,37,18,6)));
  c = nuance(c,0x883b30,face*(.44*tache(q,y,37,68,31,21)+.52*tache(q,y,7,17,14,4)));
  c = nuance(c,0xa34b38,face*(.62*tache(q,y,3,-26,20,6)+.58*doux(98,144,y)));
  return c;
}

function dessinPeau(lot, joie) {
  // Densité accrue au milieu du visage, en particulier autour des ailes du nez.
  const anneaux = [];
  for (let i=1; i<crane.length; i++) {
    const bas = crane[i-1][0], haut = crane[i][0];
    const n = Math.ceil((haut-bas) / (bas >= 6 && bas < 36 ? 1.65 : bas < 110 ? 3.5 : 6));
    for (let k=0; k<n; k++) {
      const y = entre(bas,haut,k/n);
      anneaux.push([y,coupe(y)]);
    }
  }
  anneaux.push([184,coupe(184)]);
  lot.surface(104,anneaux.length-1,(u,v)=>{
    const a = tau*(u-.5), b = a-.52*Math.sin(a);
    const [y,profil] = anneaux[Math.round(v*(anneaux.length-1))];
    const x = profil[0]*Math.sin(b);
    return [x,y,surface(x,y,Math.cos(b),profil,joie)];
  },(_u,_v,[x,y,z])=>teinte(x,y,z),{boucle:true});

  // Quelques taches de tailles irrégulières, traversant le haut du nez.
  const grains = [
    [-65,33,1.15],[-61,28,.79],[-56,35,1.46],[-53,30,.8],[-47,36,.9],
    [-43,28,1.27],[-37,32,.65],[-31,36,.95],[-29,30,.66],[-17,34,.97],
    [-7,36,.64],[5,34,.81],[13,40,.82],[25,33,1.05],[31,39,.63],
    [36,29,.83],[40,36,1.13],[46,31,.7],[50,37,1.44],[55,28,1.05],
    [59,34,.77],[65,31,1.3],[68,37,.58],
  ];
  for (const [cx,cy,r] of grains) {
    lot.surface(8,1,(u,v)=>{
      const x = cx + r*(1-v)*Math.cos(tau*u);
      const y = cy + r*(1-v)*.87*Math.sin(tau*u);
      return [x,y,peau(x,y,joie)+.38];
    },nuance(0xc26441,0x8c3c28,.42*r),{boucle:true});
  }
  for (const cote of [-1,1]) {
    lot.surface(16,3,(u,v)=>{
      const x = cote*(9.4 + (1-v)*3.94*Math.cos(tau*u));
      const y = 18.4 + (Math.abs(x)-9.4)*.26 + 1.64*Math.sin(tau*u)*(1-v);
      return [x,y,peau(x,y,joie)+.54];
    },(_u,v)=>nuance(0x9e442f,0x5c241f,doux(0,.52,v)),
    {boucle:true,inverser:cote<0});
    oreille(lot,cote);
  }
}

function oreille(lot,cote) {
  function local(u,v,w) {
    return [cote*(95+.74*u+.68*w+.13*v),28+v,-1-.68*u+.74*w];
  }
  // Hélix et conque sont tournés vers le profil, de sorte que l’oreille
  // reste lisible depuis la nuque. Le lobe s’amincit en bas.
  lot.surface(22,16,(u,v)=>{
    const b = Math.PI*(v-.5);
    const a = tau*u;
    const r = Math.cos(b);
    const x = (19+4*Math.sin(b))*Math.sin(a)*r;
    const y = 27.5*Math.sin(b);
    const z = 10.2*Math.cos(a)*r - Math.max(0,Math.cos(a))*6*tache(x,y,3,4,9,18);
    return local(x,y,z);
  },(u,v)=>nuance(0xc86946,0x91342c,Math.max(0,Math.cos(u*tau))*.8*Math.sin(v*Math.PI)),
  {boucle:true,inverser:cote<0});
  const normal = [.68*cote,0,.74];
  function pli(points, c) {
    lot.trait(points.map(([x,y,z,r])=>[...local(x,y,z),r,r*.86]),normal,c);
  }
  pli([[-6,5,7,.2],[-8,14,7,2.4],[-1,22,6,3.8],[11,22,4,3.7],
    [18,13,3,3.5],[16,-3,4,3.2],[11,-15,4,2.8],[6,-20,4,.1]],0xd8744c);
  pli([[3,-11,5,.1],[7,2,6,2.2],[6,9,6,2.4],[-1,12,7,.1]],0xb7583d);
}

function dessinerBouche(lot, joie) {
  const largeur = 25.8 + 12.6*joie;
  const ouverture = 1.18 + 16.4*joie;
  function profil(t) {
    const q = Math.abs(t), plein = (1-t*t)**.77;
    const arc = -10.7 + (.5 + 13.4*joie)*t*t + joie*(.96*t - .8);
    const h = plein * ouverture;
    const haut = arc + h*.42 - .65*Math.exp(-((q/.18)**2));
    return { x:t*largeur, plein, haut, bas:haut-h };
  }
  // Fond sombre, bande de dents sans séparation et creux rosé de la langue.
  lot.surface(42,5,(u,v)=>{
    const {x,plein,bas,haut} = profil(2*u-1);
    const y = entre(bas,haut,v);
    return [x,y,peau(x,y,joie)+.62+.54*plein];
  },(_u,v)=>nuance(0x6a2220,0x36111a,v));
  lot.surface(40,4,(u,v)=>{
    const t = (2*u-1)*.86;
    const {x,plein,haut} = profil(t);
    const y = haut - joie*ouverture*(.62-.24*t*t)*plein*(1-v);
    return [x,y,peau(x,y,joie)+.83+plein*(1.9+.3*Math.sin(v*Math.PI))];
  },(u,v)=>nuance(0xfff8e4,0xd78b68,.42*v*v+.86*(2*u-1)**4));
  lot.surface(20,3,(u,v)=>{
    const t = (2*u-1)*.53;
    const {x,bas} = profil(t);
    const y = bas + joie*3.1*v*(1-(2*u-1)**2);
    return [x,y,peau(x,y,joie)+1.4];
  },0x9e3532);
  // Deux bourrelets suivent les coins en creux. La lèvre haute dessine
  // un arc de Cupidon, la lèvre basse se retourne sous le sourire.
  for (const hautDeLevre of [false,true]) {
    lot.surface(42,8,(u,v)=>{
      const t = 2*u-1, q = Math.abs(t);
      const {x,haut,bas,plein} = profil(t);
      const epaisseur = hautDeLevre
        ? 4.3 + 1.85*Math.exp(-(((q-.21)/.14)**2))
        : 6.7 - 1.2*joie;
      const y = hautDeLevre ? haut + epaisseur*plein*v : bas - epaisseur*plein*(1-v);
      const bord = hautDeLevre ? 1-v : v;
      const z = peau(x,y,joie)+.52+plein*(3.25*bord + 3.08*Math.sin(bord*Math.PI));
      return [x,y,z];
    }, (u,v)=>{
      const ton = hautDeLevre
        ? nuance(0x81312a,0xc26045,v*v)
        : nuance(0xa63727,0xe47256,Math.sin(v*Math.PI));
      return nuance(ton,0x67271e,doux(.68,1,Math.abs(2*u-1)));
    });
  }
  for (const s of [-1,1]) {
    const {x,haut} = profil(s);
    lot.trait([[-2,-.9,.05],[0,0,1.27],[1.6,1.6,1.03],[1.3,4,.03]].map(([dx,dy,r])=>{
      const a = x+s*dx, b = haut + dy*(.26+.74*joie);
      return [a,b,peau(a,b,joie)+.68,r,.41*r];
    }),[0,0,1],0x7e3425,{faces:6});
  }
}

export function visage(parent) {
  const peauAnimee = poser(parent,expressions(dessinPeau,[[0],[1]]),'Pommettes et oreilles',
    { roughness:.84, emissive:0x230804, emissiveIntensity:.3 });
  const bouche = poser(parent,expressions(dessinerBouche,[[0],[.5],[1]]),'Sourire',
    { roughness:.69 },false);
  return joie => {
    peauAnimee.morphTargetInfluences[0] = joie;
    bouche.morphTargetInfluences[0] = 1-Math.abs(2*joie-1);
    bouche.morphTargetInfluences[1] = Math.max(0,2*joie-1);
  };
}
