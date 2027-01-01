import { tau, ligne, doux, arrondi, entre, poids, charniere, lerp } from './coupe.js';
import { pression } from './ferrures.js';

const { sin, cos, abs, max, PI } = Math;
const serge = 0x393e6c, ombre = 0x151b38, ourlet = 0x505680;

// Hauteur, demi-largeur, profondeurs devant et derrière, milieu en Z,
// puis éclat de la teinte.
const bassin = [
  [997,116,88,84,6,.64], [986,121,94,89,6,.77], [974,125,94,91,5,.82],
  [948,136,97,96,4,.85], [942,136,97,96,4,.75], [939,137,97,96,4,1],
  [906,154,104,108,0,.98], [879,163,105,114,-4,1], [858,165,104,115,-5,.99],
];

// Hauteur, distance à l’axe, largeur, profondeur avant et arrière,
// milieu en Z, intensité des plis et de la teinte.
const jambe = [
  [756,86,80,89,98,17,3,1], [691,87,82,89,92,21,3,1],
  [594,88,78,87,85,25,4,1], [552,86,75,82,77,31,5,.98],
  [527,85,73,77,72,35,3,.99], [508,85,73,75,68,37,2,1.02],
  [495,85,73,76,65,38,2,1.02], [481,85,74,74,68,37,3,.98],
  [460,86,75,75,72,34,4,.93], [439,87,77,75,75,31,5,.96],
  [390,89,80,76,82,23,5,1.02], [325,91,78,80,81,12,6,1],
  [263,92,79,79,77,6,8,1.02], [222,92,77,76,74,3,10,.94],
  [202,91,65,65,65,4,9,.92], [193,90,52,54,54,6,6,.76],
  [191,90,43,44,44,7,2,.81], [188,90,44,44,44,7,1,1.06],
  [182,90,44,44,44,7,1,1], [151,90,40,40,40,6,1,.95],
  [148,90,39,39,39,6,0,.79], [147,90,34,34,34,6,0,.56],
];

function patron(profil,y) {
  if (y>=profil[0][0]) return profil[0];
  for (let i=1;i<profil.length;i++) if (y>=profil[i][0]) {
    const haut=profil[i-1], bas=profil[i];
    return entre(haut,bas,(y-haut[0])/(bas[0]-haut[0]));
  }
  return profil.at(-1);
}

function hanche(x,y) {
  const part = doux(956,757,y) * doux(0,61,abs(x));
  return poids('hips',x>0?'rightUpperLeg':'leftUpperLeg',part);
}

function taille(y,a,e=0) {
  const [,r,f,b,z] = patron(bassin,y);
  const c = cos(a), l = sin(a);
  const pli = doux(954,854,y)*(2.6*sin(a*7+y*.052)+1.9*sin(a*11-y*.035));
  const h = y + (3*sin(3*a+.26)-4*c)*doux(996,852,y);
  return [(r+e+pli)*arrondi(l,.91),h,z+((c>0?f:b)+e+pli)*arrondi(c,.96)];
}

function siege(tissu,metal) {
  const rangs = bassin.map(([y,,,,,k])=>ligne(40,i=>{
    const a=i*tau/40;
    const p=taille(y,a);
    const teinte=y>=942 ? 0x292c50 : serge;
    return tissu.point(p,hanche(p[0],p[1]),teinte,k*(1-.09*abs(sin(a))));
  }));
  tissu.assembler(rangs,{inverse:true,bouts:false});
  tissu.fermer(rangs[0],false);
  const couture = (_,p) => hanche(p[0],p[1]);
  for (const s of [-1,1]) {
    // Bord de la poche italienne sous la veste et passants.
    const courbe = ligne(9,j=>taille(942-9*j,s*(.63+j*.095),2));
    tissu.cordon(courbe,2.1,couture,ombre);
    tissu.cordon(courbe.map(([x,y,z])=>[x,y+3,z]),1.2,couture,ourlet);
    for (const a of [.46,1.73,2.67]) {
      tissu.panneau(2,3,(u,v,e)=>{
        const p=taille(933+51*v,s*(a+(u-.5)*.117),.8+3*e+3*sin(PI*v));
        return [p,hanche(p[0],p[1]),serge,1.04];
      },s<0);
    }
    // Poches passepoilées au dos.
    tissu.panneau(7,2,(u,v,e)=>{
      const p=taille(881+14*v+10*u,s*(2.94-.68*u),.8+3.4*e);
      return [p,hanche(p[0],p[1]),v===0 ? ombre : ourlet,.91];
    },s>0);
  }
  const braguette = ligne(10,i=>taille(945-i*9, .145*doux(857,884,945-i*9),2.1));
  tissu.cordon(braguette,1.6,couture,ombre);
  metal.ferrure(pression,taille(956,.06,2.5),[1,0,0],[0,1,-.06],'hips',0xd99842,1.2);

  // Un même pont va du centre du dos au centre devant. Les deux jambes
  // partagent ses sommets. Le fond de culotte ne s’ouvre pas dans la foulée.
  const rive = rangs.at(-1);
  const arriere = tissu.sommets[rive[20]].p.toArray();
  const avant = tissu.sommets[rive[0]].p.toArray();
  const fond = ligne(7,i=>{
    const t=(i+1)/8;
    const p=entre(arriere,avant,t);
    p[0]=0;
    p[1]-=66*sin(PI*t)**1.17;
    const os=poids('hips',{leftUpperLeg:.5,rightUpperLeg:.5},.38*sin(PI*t));
    return tissu.point(p,os,serge,.68+.23*abs(2*t-1));
  });
  return s => ligne(21,i=>rive[(40+s*i)%40]).concat(fond);
}

function galbe(s,y,a,e=0) {
  const [,x,r,f,b,z,intensite] = patron(jambe,y);
  const c=cos(a), l=sin(a);
  // Deux grands plis obliques se croisent près de la cheville et meurent
  // sous la patte de poche. Des arêtes plus fines courent sur leur envers.
  const pli = 1.36*intensite*(.48*sin(4*a+s*.73+y*.027)+.31*cos(7*a-y*.031)+.21*sin(10*a+y*.056));
  const creux = doux(417,262,y)*doux(192,244,y);
  const hauteur = y + creux*(13*sin(3*a+s*.54)+8*cos(4*a+y*.022))
    + 3*sin(2*a+.41)*doux(160,287,y);
  const ampleur = doux(196,281,y)*doux(743,627,y);
  const cote = ampleur*(5+7*max(0,l));
  return [s*(x+(r+e+pli+cote)*arrondi(l,.91)),hauteur,
    z+((c>0?f:b)+e+pli+8*ampleur)*arrondi(c,.91)];
}

function plaquer(tissu,metal,s,cuisse) {
  // Le soufflet se replie sur les côtés. Les bords extérieurs et le rabat
  // suivent la courbure de la jambe sur toute leur longueur.
  function poche(u,v,e) {
    const angle = 1.17+(u-.5)*1.57*(1-.09*doux(.11,0,v));
    const y = 568+164*v+7*(u-.5)+6*doux(.14,0,v)*abs(u*2-1);
    const marge = -1+e*(18+5*sin(PI*v)+8*doux(0,.1,u)*doux(1,.9,u)
      - 4.5*doux(.14,0,abs(.5-u)));
    return galbe(s,y,angle,marge);
  }
  tissu.panneau(12,5,(u,v,e)=>[poche(u,v,e),cuisse,serge,
    e===0 ? .57 : .88+.14*sin(PI*u)-.12*doux(.12,0,abs(.5-u))],s<0);
  const pied=ligne(13,i=>poche(i/12,.05,1));
  tissu.cordon(pied,1.35,cuisse,ourlet);
  for (const u of [.035,.965])
    tissu.cordon(ligne(6,i=>poche(u,i/5,1)),1.24,cuisse,ourlet);
  function rabat(u,v,e) {
    const a=1.17+(u-.5)*1.66;
    const y=692+53*v+7*(u-.5)+7*(1-v)*abs(2*u-1);
    const d=lerp(32,-.8,v**2.5)+(5.5+3.8*v**2.5)*e;
    return galbe(s,y,a,d);
  }
  tissu.panneau(11,4,(u,v,e)=>[rabat(u,v,e),cuisse,0x3e426e,
    e===0 ? .57 : .94+.11*sin(PI*u)],s<0);
  tissu.cordon(ligne(12,i=>rabat(i/11,.06,1)),1.7,cuisse,ombre);
  tissu.panneau(2,3,(u,v,e)=>[rabat(.81+.085*u,.012+.35*v,1+.33*e),cuisse,0xe68825],s<0);
  metal.ferrure(pression,rabat(.5,.3,1.15),[.39,0,-.92*s],[0,1,0],cuisse,0x272d50,.94);
}

function patte({tissu,metal},s,fourche) {
  const cote = s===1 ? 'right' : 'left';
  const cuisse=cote+'UpperLeg', tibia=cote+'LowerLeg', rotule=cote+'PliGenou';
  const n=28;
  // Le méridien avant de la cuisse tombe quatre colonnes après l’entrejambe.
  const tour = i=>(i-4)*tau/n;
  const attache = (y,a) => charniere(cuisse,tibia,rotule,495-y,cos(a));
  const anneaux = jambe.map(([y,,,,,,,k])=>ligne(n,i=>{
    const a=tour(i);
    const p=galbe(s,y,a);
    const eclat = 1-.25*max(0,-sin(a))**2-.09*max(0,-cos(a))**3;
    return tissu.point(p,attache(p[1],a),y<193 ? 0x30345a : serge,k*eclat);
  }));
  const raccords = [.32,.68].map(t=>ligne(n,i=>{
    const source=tissu.sommets[fourche[i]];
    const cible=tissu.sommets[anneaux[0][i]];
    const p=entre(source.p.toArray(),cible.p.toArray(),t);
    const a=tour(i);
    p[0]+=s*sin(PI*t)*3.2*sin(a);
    p[2]+=sin(PI*t)*(6.2*cos(a)+2.4*sin(6*a-.74*s+t*2));
    const os=poids(source.os,cuisse,t);
    return tissu.point(p,os,serge,.98-.21*max(0,-sin(a))**2);
  }));
  tissu.assembler([fourche,...raccords,...anneaux],{inverse:s>0,bouts:false});
  tissu.fermer(anneaux.at(-1),s>0);
  const couture = jambe.slice(0,16).map(([y])=>galbe(s,y,1.8,1.4));
  tissu.cordon(couture,1.6,(_,p)=>attache(p[1],1.8),ombre);
  for (let i=0;i<16;i++) {
    const a=i*tau/16;
    tissu.cordon([galbe(s,151,a,1),galbe(s,183,a,1)],1.5,tibia,ourlet,5);
  }
  plaquer(tissu,metal,s,cuisse);
}

export function cargo(ateliers) {
  const fourche = siege(ateliers.tissu,ateliers.metal);
  for (const s of [-1,1]) patte(ateliers,s,fourche(s));
}
