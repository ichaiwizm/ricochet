import * as THREE from 'three';
import { graine, Peinture, SOLEIL } from './atelier.js';
import { NIVEAU } from './houle.js';

const rad = Math.PI / 180;

// Azimut depuis +Z, distance, hauteur au-dessus de l’eau. Les extrémités
// descendent sous la ligne d’eau pour garder les passes dégagées.
const cotes = [
  [3, [[-64,305,-1],[-57,309,5],[-54,312,12],[-51,308,12],[-46,312,22],[-43,312,20],[-39,317,31],[-37,319,33],[-31,305,29],[-27,305,34],[-21,312,40],
    [-16,318,37],[-8,324,41],[4,332,44],[16,333,42],[29,325,57],[49,311,52],[69,302,33],[93,307,47],[114,292,46],[127,306,28],[140,301,37],[163,307,25],[169,310,30],[189,315,14],[207,311,12],[220,305,-1]]],
  [2, [[-51,224,-2],[-46,221,6],[-44,219,7],[-42,216,14],[-40,217,14],[-37,215,25],[-32,211,26],[-30,212,33],[-22,222,35],[-18,231,32],[-14,237,42],
    [-9,239,34],[-3,237,30],[8,228,39],[17,222,31],[43,206,38],[69,212,51],[98,196,26],
    [117,202,36],[136,215,45],[144,226,32],[160,231,23],[167,238,28],[185,229,19],[193,222,-2]]],
  [1, [[-39,157,-1],[-37,155,4],[-34,152,6],[-33,151,12],[-31,146,13],[-30,148,21],[-26,145,22],[-25,142,24],[-20,146,25],
    [-15,145,24],[-10,152,25],[-6,155,27],[2,160,29],[12,164,28],[24,158,35],[42,142,40],
    [61,144,31],[78,143,39],[100,142,37],[123,149,25],[140,152,36],[161,155,26],[167,162,20],[176,157,-1]]],
  [0, [[-20,112,-1],[-18,109,3],[-15,108,4],[-14,106,8],[-11,105,9],[-10,103,12],[-6,103,14],[-4,104,12],
    [-3,103,15],[0,105,15],[4,107,16],[7,111,19],[10,115,23],[17,116,26],[27,117,21],
    [38,111,32],[56,102,36],[75,100,33],[92,93,26],[109,98,30],[129,104,24],[145,110,15],[154,116,9],[158,112,-1]]],
  [1, [[-151,149,-1],[-147,143,5],[-140,144,10],[-135,141,16],[-127,136,18],
    [-120,140,21],[-116,141,13],[-112,140,8],[-107,143,4],[-105,145,-2]]],
  [3, [[-171,278,-1],[-161,271,17],[-145,263,29],[-132,258,37],[-126,252,31],[-118,250,27],[-107,254,15],[-102,266,16],[-95,270,-1]]],
];

// Le calcaire se fond progressivement dans le bleu de l’air entre les plans.
const palette = [
  [0x38558c, 0xa2a3ce, 0xffd1ab, 0x254f72, 0x91ab78],
  [0x4468a7, 0x889cd2, 0xffc7b9, 0x386493, 0x8aa9ac],
  [0x618bbc, 0x7fa2d1, 0xa2b9db, 0x6891b8, 0x749fc6],
  [0x85afe0, 0x91bced, 0xa2c7ee, 0x8db6de, 0x90bce7],
].map(tons => tons.map(c => new THREE.Color(c)));

function decouper(cote, plan, r) {
  const bords = [];
  let onde = r() * 8;
  for (let k = 1; k < cote.length; k++) {
    const [a, d, h] = cote[k-1], [b, e, y] = cote[k];
    const n = Math.ceil((b-a) * rad * d / [1.45, 2.1, 5, 9][plan]);
    for (let i = 0; i < n; i++) {
      const t = (i + (i ? .53*(r()-.5) : 0)) / n;
      const cap = (a + (b-a)*t)*rad;
      onde += .54 + .47 * r();
      const distance = d + (e-d)*t + 1.26*Math.sin(onde) + .89*Math.sin(.63*onde) + r();
      const erosion = (.45 + .22*plan) * (Math.sin(.44*onde) + .68*Math.sin(.17*onde));
      const altitude = h + (y-h)*t + erosion + (.75+.4*plan)*(r()-.5);
      bords.push({ cap, distance, altitude, onde });
    }
  }
  const [cap, distance, altitude] = cote[cote.length-1];
  bords.push({ cap: cap * rad, distance, altitude, onde });
  return bords;
}

// Sur les parois exposées à la mer, des aiguilles de calcaire coupent
// les strates. Leurs flancs ouest accrochent encore le soleil du soir.
function eperon(g, bas, haut, rayon, azimut, tons, r) {
  const [ombre, craie, ocre] = tons;
  const pointe = bas.clone().lerp(haut, .56 + .5*r());
  const pente = .52 + .32*r();
  const teinte = craie.clone().lerp(ocre, .24 + .48*r());
  const pied = [], tete = [];
  for (let i=0; i<5; i++) {
    const a = azimut + i*2*Math.PI/5;
    const dx = Math.sin(a)*rayon, dz = Math.cos(a)*rayon;
    pied.push(new THREE.Vector3(bas.x+dx, bas.y-rayon, bas.z+dz));
    tete.push(new THREE.Vector3(pointe.x+dx*pente, pointe.y+rayon*r()*.4, pointe.z+dz*pente));
  }
  for (let i=0; i<5; i++) {
    const j = (i+1)%5;
    const a = azimut + (i+.5)*2*Math.PI/5;
    const soleil = Math.max(0, Math.sin(a)*SOLEIL.x + Math.cos(a)*SOLEIL.z);
    const ton = ombre.clone().lerp(teinte, .1 + 1.18*soleil);
    const creux = ton.clone().lerp(ombre, .59);
    g.face(pied[i], pied[j], tete[j], creux, creux, ton);
    g.face(pied[i], tete[i], tete[j], creux, ton, ton);
    if (i>0 && i<4) g.face(tete[0], tete[i], tete[j], teinte);
  }
}

function dresser(scene, plan, cote, r) {
  const g = new Peinture(), roche = graine(1972+plan);
  const cime = new THREE.IcosahedronGeometry(1);
  const positions = cime.getAttribute('position');
  const sommet = new THREE.Vector3(), teinte = new THREE.Color();
  const [ombre, craie, ocre, maquis, herbe] = palette[plan];
  const bords = decouper(cote, plan, r);
  // L’épaisseur des bancs suit la même inflexion sur plusieurs pans.
  const marches = plan >= 2 ? [[0,0],[.8,.29],[1,.55],[.95,1.24]]
    : [[0,0],[.14,.085],[.30,.11],[.325,.28],[.54,.30],[.57,.45],[.82,.48],[.845,.63],[1,.66],[1.015,.75],[1.02,1.33]];
  const brume = new THREE.Color(0x87baff);
  const colonnes = bords.map(({ cap, distance, altitude, onde }) => {
    const h = Math.max(.01, altitude + 2.4) * (.96 + .037*Math.sin(onde*.31));
    return marches.map(([fraction, talus], i) => {
      const pli = .07 * Math.sin(.33*onde) + .022*Math.cos(.51*onde);
      const y = NIVEAU - 2.4 + (fraction + pli*4*fraction*(1-fraction)) * h;
      // Des contreforts traversent plusieurs couches de roche. Les bancs
      // se rejoignent dans les ravines au lieu de cerner toute la baie.
      const faille = Math.sin(.65*onde) * Math.sin(.21*onde);
      const corniche = plan < 2 ? .07*Math.sin(onde*.18+i*.9) +
        .12*faille + .036*Math.cos(onde*1.93+i*.33) : 0;
      const d = distance + (talus-.44+corniche) * h + .85 * r();
      const a = cap + (.26*r() + .022*h*fraction) / distance;
      return new THREE.Vector3(Math.sin(a)*d, y, Math.cos(a)*d);
    });
  });
  const a = new THREE.Vector3(), b = new THREE.Vector3();
  for (let i = 1; i < colonnes.length; i++) {
    const gauche = colonnes[i-1], droite = colonnes[i];
    const fracture = r(), buissons = r();
    for (let j = 1; j < marches.length; j++) {
      const p = gauche[j-1], q = gauche[j], u = droite[j], v = droite[j-1];
      const n = a.subVectors(q,p).cross(b.subVectors(v,p)).normalize();
      const eclat = Math.max(0, n.dot(SOLEIL));
      const clair = .045 + .12*r() + .34*fracture + .41*eclat;
      let c = ombre.clone().lerp(craie, clair).lerp(ocre, eclat * eclat * .88);
      if (j === 1) c.lerp(ombre, .48);
      if (plan < 2 && j >= 3 && j < 9) {
        if (j % 2) c.lerp(ocre, (.05 + .53*eclat)*fracture);
        else c.lerp(ombre, .30);
      }
      if (plan < 2 && (j >= 9 || (j % 2 && j > 1 && buissons + .25*Math.sin(i*.7+j) > .67))) {
        c = maquis.clone().lerp(herbe, .44*buissons + .46*eclat);
      }
      // L’air marin est le plus dense à la base des falaises.
      c.lerp(brume, plan < 2 ? .06 + .07*plan + .29*Math.exp(-Math.max(0,p.y-NIVEAU)*.27) : .15);
      const haut = c.clone().lerp(ocre, .10*eclat);
      const bas = c.clone().lerp(ombre, (.18 + .34*r()) * (1-plan*.25));
      g.face(p,q,u,bas,haut,haut);
      g.face(p,u,v,bas,c,bas);
    }
    if (plan >= 2 || gauche[9].y < NIVEAU+3) continue;
    if (Math.sin(i*.61) + roche() > .31) {
      for (const banc of [1,3,5,7]) {
        if (roche() < .32) continue;
        eperon(g, gauche[banc], gauche[banc+1], .58 + roche()*1.14, roche()*6.28, palette[plan], roche);
      }
    }
    // Le maquis se rassemble par bouquets sur les replats et laisse la
    // pierre nue aux pointes. Les arbres partagent le maillage de la falaise.
    const couvert = buissons + .31*Math.sin(i*.31) + .16*Math.cos(i*.79);
    for (const banc of [5, 9]) {
      if (couvert < (banc === 5 ? .87 : .39)) continue;
      const pied = gauche[banc], k = (.36 + .83*r())*(banc === 5 ? .53 : 1);
      const feuillage = maquis.clone().lerp(herbe, .08 + .39*r());
      for (let l = 0; l < 3; l++) {
        const p = pied.clone().lerp(droite[banc], l*.38);
        const largeur = k*(.74 + .78*r());
        const hauteur = l === 1 && couvert > 1 && banc === 9 ? 2.45*k : k*(.36 + .48*r());
        const angle = r()*3, cos = Math.cos(angle), sin = Math.sin(angle);
        for (let n=0; n<positions.count; n++) {
          const x = positions.getX(n), y = positions.getY(n), z = positions.getZ(n);
          sommet.set(p.x + largeur*(x*cos-z*sin), p.y + hauteur*(y+.56), p.z + largeur*(z*cos+x*sin));
          teinte.copy(feuillage).lerp(herbe, .23*(1+y));
          g.sommet(sommet, teinte);
        }
        feuillage.lerp(herbe, .24);
      }
    }
  }
  cime.dispose();
  g.finir(scene, 'Falaises et maquis · plan ' + (plan + 1), { side: THREE.DoubleSide });
}

export function tracerLesCaps(scene) {
  const r = graine(712);
  for (const [plan, cote] of cotes) dresser(scene, plan, cote, r);
}
