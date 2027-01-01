import { tau, ligne, doux, arrondi, entre, poids, charniere, lerp } from './coupe.js';
import { tirette, pression } from './ferrures.js';

const peau = 0xbc6443, coton = 0xffe6bc;
const safran = 0xffb916, doublure = 0xaf4b0d, bord = 0xffd24f;
const {sin,cos,abs,max,min,pow} = Math;

export function dos(x,y) {
  const centre = poids(poids('hips','spine',doux(939,1108,y)),'chest',doux(1090,1210,y));
  const suiveur = x<0 ? 'leftShoulder' : 'rightShoulder';
  return poids(centre,suiveur,.62*doux(50,149,abs(x))*doux(1198,1313,y));
}

// hauteur, demi-largeur, profondeur devant et au dos, centre, demi-ouverture.
// L’ouverture s’élargit au-dessus de la poitrine pour laisser voir le sous-pull.
const veste = [
  [965,121,90,85,6,.145], [969,128,95,89,6,.145],
  [974,130,97,90,6,.145], [997,128,97,89,6,.148],
  [1002,130,99,91,6,.155], [1005,134,103,93,6,.16],
  [1015,143,108,101,6,.165], [1036,142,111,102,7,.17],
  [1060,134,110,97,9,.175], [1088,132,110,95,9,.18],
  [1144,139,123,98,12,.19], [1186,147,128,99,13,.236],
  [1222,151,117,98,14,.31], [1255,152,101,92,15,.403],
  [1285,149,87,84,15,.49], [1304,129,78,77,14,.627],
  [1322,97,68,67,13,.79],
];

function patron(y) {
  if (y<=veste[0][0]) return veste[0];
  for (let i=1;i<veste.length;i++) if (veste[i][0]>=y) {
    const haut = veste[i], bas = veste[i-1];
    return entre(bas,haut,(y-bas[0])/(haut[0]-bas[0]));
  }
  return veste.at(-1);
}

function surface(y,a,e=0) {
  const [,r,f,b,z] = patron(y), dev = cos(a), cote = sin(a);
  // Les grands plis naissent sous les aisselles et de la ceinture élastique.
  const ampleur = doux(967,1020,y)*doux(1170,1015,y);
  const aisselle = doux(1120,1260,y)*doux(1330,1260,y)*pow(abs(cote),4);
  const ride = (2.9*sin(a*8+y*.045) + 2.4*sin(a*13-y*.022))*ampleur
    + aisselle*(4*sin(11*a+y*.053)-3);
  const hauteur = y + 2.2*sin(3*a+.3) - 6*doux(1075,965,y)*max(0,-dev)
    + 3.8*ampleur*cos(5*a) - 8*aisselle;
  return [(r+ride+e)*arrondi(cote,.92), hauteur,
    z+((dev>0?f:b)+ride+e)*arrondi(dev,.92)];
}

function sousPull(corps,tissu) {
  // Du trapèze à la ligne sous l’oreille. Le menton vient recouvrir le haut.
  const cou = [
    [1230,104,75,15,.78], [1266,113,70,14,.96], [1288,116,63,12,.98],
    [1301,117,56,11,.96], [1321,86,52,10,.91], [1333,61,49,11,.96],
    [1348,49,45,11,.92], [1375,43,44,13,.87], [1390,46,48,13,.83],
    [1411,47,49,14,.72], [1445,43,44,17,.74],
  ];
  corps.assembler(cou.map(([y,rx,rz,z,k]) => ligne(24,i=>{
    const a = i*tau/24;
    const os = poids(poids('chest','neck',doux(1310,1364,y)),'head',.55*doux(1388,1445,y));
    return corps.point([rx*sin(a),y,z+rz*cos(a)],os,peau,k);
  })));
  const rangs = [
    [908,109,79,6,0,.68], [966,117,86,6,0,.78], [1012,109,84,9,0,.97],
    [1085,111,85,11,0,1], [1152,121,104,13,0,1], [1189,127,111,14,0,1],
    [1226,126,97,16,0,1], [1264,123,82,16,12,.99],
    [1301,107,75,15,37,.98], [1328,78,74,14,60,1.04],
    [1328,72,71,14,61,.96], [1322,69,67,14,62,.68],
    [1309,58,47,13,51,.55],
  ];
  const tissuDos = rangs.map(([y,rx,rz,z,d,k]) => ligne(28,i=>{
    const a = tau*i/28, x = sin(a)*rx, h = y-d*pow(max(0,cos(a)),3);
    return tissu.point([x,h,z+cos(a)*rz],dos(x,h),coton,k);
  }));
  tissu.assembler(tissuDos,{bouts:false});
  // Le bord rentré se termine sous le trapèze, à l’intérieur du cou.
}

function manteau(tissu,metal) {
  const colonnes=48;
  const etoffe = (marge,interieur) => veste.map(([y,,,,,ouverture],j)=>ligne(colonnes+1,i=>{
    const a = lerp(ouverture,tau-ouverture,i/colonnes);
    const p = surface(y,a,marge);
    const ceinture = j<=4;
    const teinte = interieur ? doublure : ceinture ? 0xe18011 : safran;
    const cote = abs(sin(a));
    const nuance = (ceinture ? [.68,.93,1.08,1,.76][j] : j===5 ? .82 : 1)
      * (1-.12*cote**5) * (1-.06*doux(1200,1310,y)*max(0,-cos(a)))
      * (1-.1*doux(1050,1007,y)*max(0,cos(7*a+.5)));
    return tissu.point(p,dos(p[0],p[1]),teinte,nuance);
  }));
  const exterieur = etoffe(0,false), interieur = etoffe(-5,true);
  tissu.assembler(exterieur,{ouvert:true});
  tissu.assembler(interieur,{ouvert:true,inverse:true});
  tissu.coudre(interieur[0],exterieur[0],false);
  tissu.coudre(interieur.at(-1),exterieur.at(-1),false,true);
  for (const i of [0,colonnes])
    tissu.coudre(interieur.map(r=>r[i]),exterieur.map(r=>r[i]),false,i===0);
  const suivre = (_,p) => dos(p[0],p[1]);
  // Les deux bords déroulés ont une ganse sombre, un liseré et leur revers.
  for (const s of [-1,1]) {
    const ganses = veste.filter(r=>r[0]<1300);
    const ruban = (d,marge) => ganses.map(([y,,,,,a]) => surface(y,s*(a+d),marge));
    tissu.cordon(ruban(.022,1),3.7,suivre,0xbb5c0d);
    tissu.cordon(ruban(.051,2),1.6,suivre,bord);
    tissu.cordon(ruban(.004,2.4),1.15,suivre,0xffcf78);
    const poche = ligne(9,j => surface(1035+j*8.6,s*(.63+j*.039),2.8));
    tissu.cordon(poche,4.6,suivre,0xc96a0d);
    tissu.cordon(poche.map(([x,y,z])=>[x,y+3,z+1]),2.8,suivre,0xffaf29);
    const couture = ligne(13,i => surface(1014+i*17.6,s*(1.55-.09*sin(i/12*Math.PI)),1.6));
    tissu.cordon(couture,1.2,suivre,0xdd780c);
  }
  const glissiere = surface(1003,patron(1003)[5]+.017,6);
  metal.ferrure(tirette,[glissiere[0]+1,glissiere[1]-9,glissiere[2]+2],
    [1,-.22,-.13],[.22,1,-.03],dos(glissiere[0],glissiere[1]),0xffdb94);
  // Côtes fines du bord élastique. Les sources de cette trame sont les mêmes
  // que celles de la veste, y compris dans le creux des hanches.
  for (let i=0;i<46;i++) {
    const a = lerp(.22,tau-.22,i/45);
    tissu.cordon([surface(972,a,1.1),surface(997,a,1.1)],1.35,suivre,0xf09316,5);
  }
  // Empiècement dorsal en pointe douce sous la couture d’épaule.
  const empiecement = ligne(25,i=>{
    const a = lerp(1.95,tau-1.95,i/24);
    return surface(1205+42*abs(sin(a))**1.5,a,1.6);
  });
  tissu.cordon(empiecement,3.8,suivre,0xd97509);
  tissu.cordon(empiecement.map(([x,y,z])=>[x,y+3,z-1]),2.1,suivre,0xffb52b);

  // Écusson rond et relief de l’enveloppe. Épouser la poitrine au lieu
  // d’appliquer un dessin plan sur le blouson.
  function badge(x,y,d) { return surface(1171+y,.565+x/133,d); }
  const anneaux = [[26,1,0xd6790e],[26,4,0xe89b35],[24,5,0xffe4ad],
    [21.5,5.6,0xffd18a],[20.7,5.9,0xffebb9],[1,6.1,0xffe1ad]];
  tissu.assembler(anneaux.map(([r,e,c])=>ligne(22,i=>{
    const a=tau*i/22, p = badge(r*cos(a),r*sin(a),e);
    return tissu.point(p,dos(p[0],p[1]),c);
  })));
  tissu.cordon([[-12,6],[0,-3],[12,6]].map(([x,y])=>badge(x,y,7)),1.35,suivre,0xe6a348);
}

function col(tissu,metal) {
  // Trajet de l’envers vers l’extérieur du grand col. Les deux pointes
  // dégagent le menton. Le roulé a un chant et une doublure ocre.
  const sections = [
    [1250,95,80,.59,0,0xbf610b], [1296,89,74,.66,0,0xcf680c],
    [1322,86,75,.695,0,0xdd760d], [1364,101,85,.78,11,0xee900f],
    [1371,111,91,.79,15,0xffb52c], [1371,115,94,.79,15,0xffc64b],
    [1368,117,96,.79,15,0xffb931], [1357,114,94,.76,12,0xffa818],
    [1324,105,90,.63,0,0xf49312], [1298,106,88,.58,0,0xe8850d],
    [1260,108,89,.54,0,0xd9760b],
  ];
  const n=32;
  const rangs=sections.map(([y,r,d,ouverture,pointe,couleur])=>ligne(n+1,i=>{
    const a=lerp(ouverture,tau-ouverture,i/n);
    const extremite = Math.pow(abs(i*2/n-1),5);
    const revers = doux(1296,1371,y);
    const h=y+16*revers+pointe*extremite - 5*max(0,-cos(a)) - (1-doux(1300,1360,y))*39*extremite;
    const x=(r+23*revers)*sin(a), z=12+(d+9*revers)*cos(a)+extremite*31;
    return tissu.point([x,h,z],dos(x,min(h,1300)),couleur);
  }));
  tissu.assembler(rangs,{ouvert:true,inverse:true});
  tissu.fermer(rangs.map(r=>r[0]),true);
  tissu.fermer(rangs.map(r=>r[n]),false);
  const p = surface(1264,-.511,5);
  metal.ferrure(pression,p,[1,0,.34],[0,1,-.42],dos(p[0],p[1]),0xffcf76);
}

function manche(corps,tissu,s) {
  const cote = s===1 ? 'right' : 'left';
  const epaule = cote+'Shoulder', bras = cote+'UpperArm', avant = cote+'LowerArm';
  const depart = [116*s,1281,17], coude = [224*s,1074,17], poignet = [354*s,919,19];
  const l = Math.hypot(108,207), d = Math.hypot(130,155,2);
  function attache(t,a) {
    const pli = charniere(bras,avant,cote+'PliCoude',t-l,-cos(a));
    const sommet = poids(poids('chest',epaule,.75),pli,doux(-46,69,t));
    return poids(sommet,cote+'Hand',.5*doux(l+d-29,l+d,t));
  }
  function section(t,a,r,f,plis=0) {
    const [x,y,z] = t<l ? entre(depart,coude,t/l) : entre(coude,poignet,(t-l)/d);
    const pente = lerp(Math.atan2(108,207),Math.atan2(130,155),doux(l-37,l+32,t));
    const k=1.36*plis*(.52*sin(5*a+t*.038)+.3*sin(9*a-t*.018)+.18*cos(12*a+t*.021));
    const u=(r+k)*sin(a);
    return [x+s*u*cos(pente),y+u*sin(pente),z+(f+k)*cos(a)];
  }
  const nu = [[l+16,31,34],[l+44,36,37],[l+78,35,34],[l+115,32,28],
    [l+145,28,23],[l+d-25,24.5,20],[l+d-10,24.6,19.5],[l+d,25,19.5],[l+d+7,23,17]];
  corps.assembler(nu.map(([t,r,f])=>ligne(18,i=>{
    const a = tau*i/18;
    return corps.point(section(t,a,r,f),attache(t,a),peau,lerp(.79,1,doux(308,359,t)));
  })),{inverse:s>0});
  const tissuManche = [
    [-53,20,30,0,.82],[-39,44,53,0,.9],[-21,60,66,1,.94],[1,69,76,1,1],
    [35,75,78,2,1.04],[69,74,74,2,1],[78,73,71,2,.98],[82,71,69,2,.89],
    [88,72,70,2,1],[119,71,68,2,1],[161,66,66,4,.98],[192,70,67,6,1],
    [213,67,64,5,.96],[225,63,60,4,.93],[l,64,61,5,.93],[244,63,62,7,.96],
    [265,73,66,8,.99],[286,74,69,9,1],[302,66,65,8,.98],[311,56,56,4,.87],
    [313,49,50,2,.76],[316,51,50,1,1],[321,51,49,1,1.06],[344,46,45,1,.91],
    [348,45,44,0,1.04],[348,39,39,0,.77],[342,35,34,0,.65],
  ];
  const rangs = tissuManche.map(([t,r,f,plis,k]) => ligne(20,i=>{
    const a=tau*i/20;
    const devers = t<311 ? doux(105,245,t)*doux(313,257,t)*(sin(a*2+.38)*4+cos(a)*4) : 0;
    const p=section(t+devers,a,r,f,plis);
    const teinte = t>=313 ? 0xe9880d : safran;
    return tissu.point(p,attache(t+devers,a),teinte,k*(1-.21*max(0,-sin(a)))*(1+.12*cos(3*a+.015*t)));
  }));
  tissu.assembler(rangs,{inverse:s>0});
  for (let i=0;i<20;i++) {
    const a=i*tau/20;
    const brin=[section(320,a,51,49),section(344,a,46,45)];
    tissu.cordon(brin,1.5,avant,0xffa523,5);
  }
  const couture = ligne(21,i=>section(81,i*tau/20,72,70,1));
  tissu.cordon(couture,1.5,bras,0xffb332);
}

export function blouson({corps,tissu,metal}) {
  sousPull(corps,tissu);
  manteau(tissu,metal);
  col(tissu,metal);
  for (const s of [-1,1]) manche(corps,tissu,s);
}
