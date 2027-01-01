import * as THREE from 'three';
import { Volume, borne, doux, entre, nuance, poser, tau } from './volume.js';
import { palette } from './visiere.js';

// Une masse continue jusqu’à la nuque. Sous la frange, le bord rentre
// dans le front. Au dos, il s’enroule sous les mèches les plus basses.
function calotte(lot) {
  lot.surface(48,22,(u,v)=>{
    const a = tau*u, ca = Math.cos(a), sa = Math.sin(a);
    const depart = -1.02 + 1.47*doux(-.27,.68,ca) + .045*sa;
    const remonte = doux(0,.091,v);
    const b = entre(depart,Math.PI*.4999,borne((v-.091)/.909));
    const front = doux(0,.66,ca);
    const r = Math.cos(b)*entre(.26+.47*front,1,remonte);
    const x = sa*r*115;
    const z = -12 + ca*r*(ca>0 ? 123 : 129);
    const y = 64 + Math.sin(b)*130 + (1-remonte)*entre(27,-7,front);
    return [x,y,z];
  },(u,v,[x,y,z])=>{
    const f = doux(-32,160,y);
    const c = nuance(0x26171e,0x542719,f);
    return nuance(c,0x653422,Math.max(0,.18+.12*Math.sin(10*tau*u))*f);
  },{boucle:true});
}

// Une boucle épaisse à la racine se divise en pointes décalées. Les
// mèches suivent le même épi, à droite du sommet, et changent de section
// au-dessus de l’oreille. Leurs pointes seules suivent la foulée.
function meches(lot) {
  function boucle(points, face, reflet, souplesse = 1, fin = false) {
    lot.trait(points,face,(u,t)=>{
      const a = tau*(u+.045*Math.sin(t*Math.PI));
      const sommet = .5+.5*Math.cos(a);
      const brun = nuance(0x1d1018,0x49201a,.94*sommet);
      const lustre = Math.pow(.5+.5*Math.cos(a-.58),8);
      return nuance(brun,reflet,(.15*sommet+.82*lustre)*(.54+.46*Math.sin(Math.PI*t)));
    },{faces:fin ? 7 : 11,pas:fin ? 3 : 4,libre:(u,v)=>souplesse*doux(.23,1,v)});
  }

  // La silhouette arrière tient la lecture de la course. Deux étages de
  // cheveux partent de la raie et se séparent au-dessus de la veste.
  for (const [fin,largeur,bas,portee,ton] of [
    [-115,27,-10,91,0x63301e],[-86,37,-31,127,0x743c26],
    [-47,37,-48,143,0x5d2b1d],[8,43,-42,147,0x6a3121],
    [54,38,-27,146,0x743626],[90,30,-15,125,0x57251d],
    [112,24,1,87,0x763823],
  ]) {
    const s = Math.sign(fin), z = -portee;
    boucle([[18,179,-26,4,4],
      [fin*.18+11,159,-64,largeur*.79,15],
      [fin*.41,123,z*.83,largeur,20],
      [fin*.69,74,z*.97,largeur*1.12,19],
      [fin,31,z*.94,largeur*.9,21],
      [fin+8*s,bas+12,z*.8,largeur*.52,12],
      [fin-4*s,bas,z*.66,.2,.16]],
    t=>[fin*.006*t,.92*(1-t),-.6-t*.4],ton,.68);
  }

  // Volutes latérales larges, pointe rentrée près de la joue, contre-
  // courbes plus fines vers l’extérieur et petites racines relevées.
  for (const s of [-1,1]) {
    const lat = (points, direction, couleur, libre = 1, fin = false) => {
      boucle(points.map(([x,y,z,l,h])=>[x*s,y,z,l,h]),
        [s*direction[0],direction[1],direction[2]],couleur,libre,fin);
    };
    const decaler = s<0 ? 10 : 0;
    lat([[56,116,43,9,7],[95,97,32,28,21],[114,71,7,33,23],
      [133+decaler,48,-17,27,19],[132+decaler,14,-38,22,17],
      [117+decaler,-9,-48,15,12],[113,-24,-55,.25,.24]], [.68,.04,.84],0x773621,1.05);
    lat([[83,121,-13,4,5],[106,95,-38,27,18],[132,74,-58,30,22],
      [147+decaler,53,-80,20,16],[150+decaler,27,-101,10,9],
      [142+decaler,11,-119,.2,.2]],[.92,.1,-.38],0x713421,.85);
    lat([[78,101,47,5,4],[101,89,43,15,11],[124,78,33,15,10],
      [155+decaler,83,12,8,7],[166+decaler,94,-8,.15,.12]],
    [.31,0,1],0x88492b,.9);
    lat([[79,87,47,6,6],[97,65,41,14,12],[104,40,44,12,10],
      [98,18,56,9,8],[91,10,63,.15,.1]],
    [.57,0,1],0x6a301f,.42);
    lat([[106,68,6,5,5],[129,54,23,9,6],[145+decaler,42,19,6,5],
      [153+decaler,30,6,3,2],[151+decaler,21,-4,.12,.1]],
    [.32,0,1],0x713723,1,true);
    lat([[107,51,-37,3,2],[126,21,-47,13,9],
      [124,3,-74,10,9],[111,-15,-103,6,4],[100,-14,-115,.14,.12]],
    [.84,.18,-.4],0x783822,1.1);
  }

  // Pointes libres à contre-courbe. Les mèches basses reviennent vers
  // la nuque tandis que celles du haut dépassent la ligne de la visière.
  boucle([[-55,158,-3,7,5],[-101,148,-12,14,9],[-140,144,-22,9,7],
    [-159,159,-31,5,4],[-159,177,-40,.12,.08]],[-.25,.78,.85],0x985132,.99);
  boucle([[-75,122,8,4,3],[-110,119,10,10,7],[-145,126,5,6,5],
    [-164,121,1,3,2],[-173,112,-4,.14,.12]],[-.15,.42,1],0x894627,1.22,true);
  boucle([[92,121,18,8,5],[117,107,27,13,9],[135,97,32,8,5],
    [149,101,28,4,3],[157,110,24,.12,.09]],[.44,.68,1],0x9a502a,.91);
  boucle([[106,68,34,8,4],[131,41,38,10,6],[133,12,29,6,4],
    [122,-8,20,3,2],[103,-21,9,.13,.08]],[.76,0,1],0x8e4527,.85);

  // Un pan déporté par le vent et deux pointes plus courtes cassent
  // le bord rond du carré. Laisser de l’air entre les pointes.
  boucle([[-55,143,-27,8,7],[-93,112,-30,27,19],[-125,88,-44,27,23],
    [-151,77,-54,19,15],[-175,61,-56,13,9],[-185,33,-42,6,5],
    [-181,16,-39,.14,.12]],[-.42,.48,1],0x8e4828,1.26);
  boucle([[-99,84,7,5,4],[-116,55,2,20,16],[-146,29,9,22,14],
    [-161,5,3,13,8],[-155,-11,0,6,4],[-142,-17,-4,.18,.12]],
    [-.14,.42,1],0x7d3720,1.13);
  boucle([[-87,108,-1,3,2],[-135,90,-20,11,8],[-172,87,-23,8,4],
    [-193,73,-25,2,2],[-200,51,-28,.14,.12]],[-.07,0,1],0xa95d31,1.26,true);
  boucle([[79,87,32,8,5],[101,72,48,18,14],[115,53,56,17,11],
    [123,31,53,10,8],[119,10,45,5,4],[108,-5,38,.16,.13]],
    [.43,.1,1],0x8c4122,.74);

  // Une ample vague traverse le sommet. Derrière la palette, les
  // extrémités fines se relèvent dans le vent.
  boucle([[32,156,40,13,7],[15,188,28,28,15],[-24,191,0,36,17],
    [-68,171,-19,35,18],[-119,130,-39,30,20],
    [-156,121,-55,13,11],[-166,130,-60,.16,.12]],
  t=>[-.3,1-.75*t,.75],0x773d29,.72);
  boucle([[35,156,3,9,5],[-5,186,-40,21,10],[-45,173,-76,22,14],
    [-88,147,-87,20,14],[-119,140,-92,12,9],[-141,147,-105,.1,.1]],
  [-.52,1,-.44],0x693822,.75);
  boucle([[27,150,44,9,8],[44,182,32,24,14],[73,169,23,25,17],
    [94,133,1,24,17],[118,108,-20,18,13],[148,106,-35,.1,.14]],
  [.7,.73,.28],0x7d3e2a,.68);
  boucle([[20,164,45,2,2],[0,198,33,11,8],[-31,209,22,9,6],
    [-67,202,15,4,3],[-87,181,14,.18,.18]],
  [0,0,1],0x81452d,.7,true);
  boucle([[12,177,6,2,2],[22,202,-14,8,5],[45,208,-30,6,5],
    [68,194,-43,.08,.08]],[.01,.22,1],0x733821,.68,true);

  // La frange est glissée sous le bandeau. Une pointe plus courte laisse
  // libre l’arc du sourcil qui se lève.
  boucle([[16,146,68,7,5],[-14,129,88,18,9],[-41,119,89,19,10],
    [-75,97,77,20,12],[-89,70,62,11,8],[-88,41,59,.1,.08]],
  [-.26,0,1],0x7f3a24,.34);
  boucle([[-13,142,72,5,4],[-14,121,94,15,9],[-5,110,100,10,7],
    [-4,95,103,4.7,4.3],[-10,86,102,.1,.1]],
  [.1,0,1],0x6d321f,.2);
  boucle([[21,145,67,6,5],[24,124,91,13,9],[20,104,101,8,6],
    [9,95,105,.12,.15]],[0,0,1],0x673223,.22);
  boucle([[22,139,74,7,6],[50,116,82,17,11],[80,100,76,15,11],
    [102,84,66,8,6],[119,87,60,.13,.12]],[.44,0,1],0x773a24,.37);
  boucle([[69,111,66,4,4],[86,88,62,10,7],[91,64,61,6,5],
    [86,44,64,.1,.1]], [.51,0,1],0x6c2c1f,.32);
  boucle([[-43,119,92,2,2],[-61,102,92,4,3],[-71,80,85,2.4,2],
    [-67,69,82,.08,.07]],[-.31,0,1],0x88472b,.44,true);
}

function hauteurBandeau(cosinus,v) {
  const front = .5+.5*cosinus;
  return 69 + 48*front + v*(23+11*front);
}

function rayonBandeau(y) {
  return Math.sqrt(Math.max(.05,1-((y-64)/130)**2));
}

// Dans la nuque, les mèches sont retenues par le bandeau. Une fois
// libérées sous le galon, elles reprennent leur volume et leur mouvement.
function attacherCheveux(lot) {
  for (let i=0; i<lot.libres.length; i++) {
    const x = 1000*lot.xyz[3*i], y = 1000*lot.xyz[3*i+1], z = 1000*lot.xyz[3*i+2]+12;
    if (z>=0) {
      // La visière plonge vers les tempes. Maintenir les racines
      // sous le bandeau, puis libérer les mèches sous le rebord.
      const flanc = (x/100)**2;
      const pression = doux(106-16*flanc,124-16*flanc,y)*(1-doux(140,167,y))
        * (1-doux(93,110,Math.abs(x)));
      lot.xyz[3*i+2] = .001*entre(z-12,Math.min(z-12,88-43*flanc),pression);
      lot.libres[i] *= 1-pression;
      continue;
    }
    const r = Math.hypot(x/115,z/129), c = z/129/r;
    const bas = hauteurBandeau(c,0), haut = hauteurBandeau(c,1);
    const appui = doux(-.42,-.75,c)*doux(bas-24,bas-5,y)*(1-doux(haut+5,haut+24,y));
    const f = entre(1,Math.min(1,rayonBandeau(y)/r),appui);
    lot.xyz[3*i] *= f;
    lot.xyz[3*i+2] = .001*(z*f-12);
    lot.libres[i] *= 1-appui;
  }
}

function casquette(lot) {
  // Le bandeau suit le haut du crâne. Ses coutures de bord ont leur
  // propre relief afin qu’on lise aussi le revers depuis le bas.
  function profil(a,v,retrait=0) {
    const f = Math.cos(a), y = hauteurBandeau(f,v), r = rayonBandeau(y);
    return [Math.sin(a)*(115*r+5-retrait),y,-12+Math.cos(a)*(r*(f>0 ? 123:129)+6-retrait)];
  }
  lot.surface(64,7,(u,v)=>profil(tau*u,v),
    (_u,v)=>nuance(0xe98012,0xffbb25,doux(.0,.44,v)),{boucle:true});
  for (const bord of [0,1]) {
    lot.surface(64,1,(u,v)=>profil(tau*u,bord,9*v),
      bord ? 0xffc33e : 0xb95712,{boucle:true,inverser:bord===0});
  }
  for (const v of [.02,.98]) {
    const bord = [];
    for (let i=0;i<=56;i++) bord.push([...profil(i*tau/56,v),1.85,2.1]);
    lot.trait(bord,[0,1,0],v<.5 ? 0xb95712 : 0xffc33e,{faces:7,pas:1});
  }

  // Palette épaisse produite par Sculta. Garder la couleur chaude de
  // l’envers, même quand on voit la coursière du bas des marches.
  const base = lot.xyz.length/3, dessus = new Float32Array(palette.sommets.length);
  for (const [i,j,k] of palette.faces) {
    const a = palette.sommets[i], b = palette.sommets[j], c = palette.sommets[k];
    const y = (b[2]-a[2])*(c[0]-a[0]) - (b[0]-a[0])*(c[2]-a[2]);
    for (const n of [i,j,k]) dessus[n] += y;
    lot.indices.push(base+i,base+j,base+k);
  }
  for (const [i,p] of palette.sommets.entries()) lot.point(p,dessus[i]>0?0xffb414:0xd77910);
  lot.trait(palette.chant.map(p=>[...p,2.7,2.71]),[0,1,0],0xffc73c,{faces:8,pas:1});
  lot.trait(palette.couture.map(([x,y,z])=>[x,y+2.42,z,.68,.52]),
    [0,1,0],0xe88816,{faces:6,pas:1});
  // Petite surpiqûre en forme d’aile, rappel du courrier.
  for (const s of [-1,1]) {
    const fil = [[0,138,1.25],[5,143,2.2],[15,144,.29]].map(([x,y,r])=>{
      const a = s*x/102;
      const v = (y-117)/34;
      const p = profil(a,v);
      return [p[0],p[1],p[2]+1.6,r,r];
    });
    lot.trait(fil,[0,0,1],0xffebae);
  }
}

export function coiffe(parent) {
  const chapeau = new Volume();
  casquette(chapeau);
  poser(parent,chapeau.construire(),'Visière safran',{roughness:.72});

  const lot = new Volume();
  calotte(lot);
  meches(lot);
  attacherCheveux(lot);
  // Garder le galon ajusté au crâne. Gonfler les mèches libres
  // autour des tempes et dans la nuque, sans élargir la frange.
  for (let i=0; i<lot.libres.length; i++) {
    const j = 3*i, x = lot.xyz[j], y = lot.xyz[j+1];
    const libre = doux(.079,.14,Math.abs(x))*doux(.146,.065,y);
    lot.xyz[j] *= 1+.115*libre;
    lot.xyz[j+1] -= .015*libre;
    lot.xyz[j+2] += .021*libre*doux(-.085,.06,lot.xyz[j+2]);
  }
  const geometrie = lot.construire();
  const mouvements = [[],[],[]];
  for (let i=0;i<lot.libres.length;i++) {
    const f = lot.libres[i], x = lot.xyz[3*i], z = lot.xyz[3*i+2];
    const amplitude = f * (.89+.15*Math.sin(27*x+9*z));
    mouvements[0].push(.009*amplitude,0,0);
    mouvements[1].push(0,0,.011*amplitude);
    mouvements[2].push(.0015*amplitude*Math.sign(x),.008*amplitude,.001*amplitude);
  }
  geometrie.morphTargetsRelative = true;
  geometrie.morphAttributes.position = mouvements.map(a=>new THREE.Float32BufferAttribute(a,3));
  const boucles = poser(parent,geometrie,'Carré châtain et mèches au vent',{roughness:.76});
  return (t,vitesse) => {
    const allure = borne(vitesse/4.2);
    parent.updateWorldMatrix(true,false);
    const e = parent.matrixWorld.elements;
    const vent = .36+.14*Math.sin(2.13*t)+.06*Math.sin(5.36*t+.7);
    const m = boucles.morphTargetInfluences;
    m[0] = vent*(.4*e[0]+.9*e[2]) + .13*allure*Math.sin(10.24*t+.3);
    m[1] = vent*(.4*e[8]+.9*e[10]) - .96*allure;
    m[2] = .12*Math.sin(3.14*t-.14)+allure*(.53+.46*Math.sin(19.72*t-.35));
  };
}
