import * as THREE from 'three';
import { Coupe, ligne, doux, vec, poids, lerp } from './coupe.js';
import { dos } from './veste.js';
import { anneau, boucle, fermoir, pression } from './ferrures.js';

const { sin, cos, abs, PI } = Math;
const petrole = 0x00618a, revers = 0x00304f, tranche = 0x00466b;
const passepoil = 0x137ba2, ivoire = 0xffe6af, laiton = 0xe7bc78;
const ancre = [167,962,48], angle=.98;

function forme(toile) {
  // Contour extérieur depuis le fond, bord roulé puis doublure sombre.
  // Le logement principal est ouvert. L’étui passe derrière le rabat.
  const profils = [
    [-165,99,36,13,tranche], [-162,108,46,16,tranche],
    [-155,112,50,16,0x005780], [-123,114,52,15,petrole],
    [-57,113,51,13,petrole], [-12,112,49,10,petrole],
    [-5,113,50,10,tranche], [-1,112,50,10,0x0b789c],
    [0,110,48,9,passepoil], [0,107,45,8,petrole],
    [-3,106,43,8,tranche], [-24,106,43,8,revers],
    [-141,105,42,10,0x001d37], [-150,99,36,12,0x001124],
  ];
  toile.assembler(profils.map(([y,w,d,r,c])=>ligne(20,i=>{
    const quart = Math.floor(i/5);
    const a=PI*.5*(quart+(i%5)/4);
    const x=(quart<2 ? 1 : -1)*(w-r)+r*sin(a);
    const z=(quart===0 || quart===3 ? 1 : -1)*(d-r)+r*cos(a);
    return toile.point([x,y,z],null,c);
  })));
}

function soufflets(toile,ferrures) {
  for (const s of [-1,1]) {
    const bord = (u,v,e) => [s*(111+4*e+3*sin(PI*v)),lerp(-145,-18,v),-s*32*(2*u-1)];
    toile.panneau(3,5,(u,v,e)=>[bord(u,v,e),null,tranche]);
    for (const u of [.05,.95]) toile.cordon(ligne(6,i=>bord(u,i/5,1)),2,null,passepoil);
    // Le passant en cuir remonte autour de la traverse inférieure de l’anneau.
    toile.panneau(2,4,(u,v,e)=>[
      [s*(112+6*e+2*sin(PI*v)),lerp(-54,5,v),-s*14.5*(2*u-1)],null,petrole]);
    const largeur = [0,0,-s], haut=[0,1,0];
    ferrures.ferrure(anneau,[s*115,8,0],largeur,haut,null,laiton);
    ferrures.ferrure(pression,[s*120,-41,0],largeur,haut,null,laiton);
  }
  // Panneau arrière doublé et petite ganse cousue sur son pourtour.
  toile.panneau(5,3,(u,v,e)=>[
    [186*(.5-u),lerp(-148,-21,v),-49-5*e-3*sin(PI*u)*sin(PI*v)],null,tranche]);
  toile.cordon([[-82,-134,-55],[-82,-42,-55],[-77,-36,-55],[77,-36,-55],
    [82,-42,-55],[82,-134,-55]],1.8,null,revers);
}

function rabat(toile,ferrures) {
  // La pochette de devant, avec son propre soufflet et un couvercle
  // doublé de toile claire. La poche du courrier reste accessible par le haut.
  function devant(u,v,e) {
    const bord=abs(2*u-1);
    const x=(u-.5)*(187-10*doux(.11,0,v));
    const y=lerp(-147+9*bord**8,-47,v);
    return [x,y,48+e*(19+3*cos((v-.5)*PI)-7*bord**8)];
  }
  toile.panneau(14,6,(u,v,e)=>[devant(u,v,e),null,e===0 ? revers : petrole,.86+.13*sin(PI*u)]);
  for (const u of [.03,.97]) toile.cordon(ligne(7,i=>devant(u,i/6,1)),1.6,null,tranche);
  toile.cordon(ligne(15,i=>devant(i/14,.035,1)),1.8,null,tranche);
  function dessus(u,v,e) {
    const bord=abs(2*u-1);
    const x=(u-.5)*(205-15*doux(.23,0,v));
    const y=lerp(-76+14*bord**6,-7,v);
    const z=71+e*7-24*doux(.73,1,v)+2*sin(PI*v)-5*bord**6;
    return [x,y,z];
  }
  toile.panneau(14,8,(u,v,e)=>[dessus(u,v,e),null,e===0 ? tranche : 0x036890,1-.08*abs(2*u-1)]);
  toile.panneau(14,1,(u,v,e)=>[dessus(u,v*.107,1+.32*e),null,ivoire]);
  toile.cordon(ligne(15,i=>dessus(i/14,.125,1)),1.05,null,tranche);
  for (const u of [.022,.978]) toile.cordon(ligne(8,i=>dessus(u,i/7,1)),1.5,null,passepoil);
  // Patte ivoire, passant doré et pression en retrait.
  toile.panneau(4,5,(u,v,e)=>{
    const x=(u-.5)*(25-6*doux(.19,0,v));
    const y=lerp(-112,-53,v);
    const z=68+12*doux(.34,.75,v)+6*e;
    return [[x,y,z],null,ivoire];
  });
  ferrures.ferrure(fermoir,[0,-72,86],[1,0,0],[0,1,.08],null,laiton,.88);
  ferrures.ferrure(pression,[0,-73,90],[1,0,0],[0,1,0],null,ivoire,.85);
  toile.cordon([[-11,-105,74],[11,-105,74]],1.25,null,0xd3a872,5);
}

function embout(s) {
  const x = 115*s;
  return [ancre[0]+x*cos(angle),ancre[1]+11,ancre[2]-x*sin(angle),sin(angle),0,cos(angle),15,1];
}

function bretelle({tissu,metal}) {
  // Centre, direction du travers, demi-largeur et fraction entraînée par le
  // sac. La sangle ne reste pas en l’air lorsque la cuisse chasse la besace.
  const ruban = [
    embout(-1), [99,991,133,.86,.24,.46,15,.8], [91,1012,122,.89,.41,.26,17,.47],
    [78,1046,114,.88,.48,.06,19,.14], [59,1076,118,.86,.52,-.13],
    [36,1109,130,.81,.59,-.13], [22,1127,136,.79,.61,-.09],
    [9,1145,140,.8,.60,-.04], [-4,1162,144,.8,.6,-.04],
    [-22,1183,145,.76,.65,.02], [-46,1211,137,.78,.62,.06],
    [-68,1234,125,.78,.62,.07], [-89,1255,114,.82,.59,.06],
    [-109,1279,102,.83,.5,.08], [-124,1302,89,.87,.41,.04],
    [-133,1321,67,.95,.32,.1], [-136,1332,43,.98,.17,.1],
    [-135,1337,20,1,.1,.05], [-130,1331,-12,1,.18,.1],
    [-119,1318,-40,.98,.25,.05], [-102,1297,-59,.92,.44,-.04],
    [-78,1270,-70,.83,.56,-.1], [-48,1239,-81,.76,.65,-.12],
    [-18,1206,-87,.74,.68,-.08], [16,1171,-90,.75,.66,.01],
    [49,1136,-88,.76,.65,.08], [85,1098,-74,.77,.63,.1],
    [118,1064,-64,.79,.62,.18], [158,1029,-54,.84,.55,.3,19,.36],
    [195,1007,-49,.85,.39,.45,18,.62], [220,986,-48,.85,.19,.52,16,.91],
    embout(1),
  ];
  const reperes = ruban.map(([x,y,z,a,b,c,r=19.5,part=0],i)=>{
    const voisin = j=>vec(ruban[Math.min(ruban.length-1,Math.max(0,j))].slice(0,3));
    const sens=voisin(i+1).sub(voisin(i-1)).normalize();
    const face=vec([a,b,c]).cross(sens).normalize();
    const travers=sens.clone().cross(face).normalize();
    const p=vec([x,y,z]);
    return {p,face,travers,sens,r,part};
  });
  function section(i,u,d) {
    const {p,face,travers,r}=reperes[i];
    return p.clone().addScaledVector(travers,(2*u-1)*r).addScaledVector(face,d).toArray();
  }
  function attache(i,p) {
    return poids(dos(p[0],p[1]),'besace',reperes[i].part);
  }
  tissu.panneau(4,reperes.length-1,(u,v,e)=>{
    const i=Math.round(v*(reperes.length-1));
    const p=section(i,u,e*6-3+1.4*sin(PI*u));
    return [p,attache(i,p),e===0 ? revers : petrole,.87+.16*sin(PI*u)];
  });
  for (const u of [.038,.962]) {
    tissu.cordon(reperes.map((_,i)=>section(i,u,3.2)),1.35,attache,tranche);
    tissu.cordon(reperes.map((_,i)=>section(i,u>.5 ? .908 : .092,3.7)),.84,attache,passepoil,5);
  }
  const i=7, p=section(i,.5,6);
  const {travers,sens}=reperes[i];
  metal.ferrure(boucle,p,travers.toArray(),sens.toArray(),attache(i,p),laiton);
  // Extrémité doublée qui repart sous la boucle.
  tissu.panneau(3,2,(u,v,e)=>{
    const j=5+Math.round(2*v);
    const q=section(j,.04+.92*u,3.1+3.1*e);
    return [q,attache(j,q),0x026d94];
  });
}

export function bandouliere(rig,ateliers) {
  const os = new THREE.Bone();
  os.name = 'besace';
  os.position.set(ancre[0]/1000,ancre[1]/1000-.91,ancre[2]/1000);
  os.rotation.set(0,angle,0,'YXZ');
  rig.os.hips.add(os);
  const poche = new THREE.Object3D();
  poche.name = 'poche';
  os.add(poche);
  const toile=new Coupe(), ferrures=new Coupe();
  forme(toile);
  soufflets(toile,ferrures);
  rabat(toile,ferrures);
  toile.confectionner('Besace et pochette à rabat',os,null,.55,.78);
  ferrures.confectionner('Passants et fermoir',os,null,.77,.39,.35);
  bretelle(ateliers);
  const pas = new THREE.Vector3();
  function animer(t,vitesse) {
    // Réponse instantanée à la cuisse. Le ralenti et le retour en arrière
    // conservent le même appui et la même orientation de l’ouverture.
    pas.set(0,-1,0).applyQuaternion(rig.os.rightUpperLeg.quaternion);
    const levee = doux(.03,.93,pas.z);
    const amplitude = doux(.08,3.6,vitesse);
    const ecart = doux(.04,.62,pas.x);
    os.rotation.x = -.21*levee-.13*ecart-.032*amplitude*(1+sin(11*t));
    os.rotation.z = .052*pas.z+.023*amplitude*cos(11*t+.62);
    os.position.x = ancre[0]/1000+.011*levee+.013*ecart;
    os.position.y = ancre[1]/1000-.91+.014*levee+.003*amplitude*sin(11*t);
  }
  return { os,poche,animer };
}
