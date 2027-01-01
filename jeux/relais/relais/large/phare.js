import * as THREE from 'three';
import { graine, Peinture, SOLEIL, tour } from './atelier.js';
import { DIGUE, PHARE, NIVEAU } from './houle.js';

function enrochements(g, r) {
  const x = DIGUE.x-PHARE.x, z = DIGUE.z-PHARE.z;
  const { rayonX: rx, rayonZ: rz } = DIGUE;
  const coeur = new THREE.CylinderGeometry(.63, 1.15, 3.46, 13);
  coeur.scale(rx, 1, rz);
  g.ajouter(coeur, 0x8c7c75, x, .08, z);
  for (let j = 0; j < 3; j++) {
    const n = [35, 21, 14][j];
    const distance = [1, .77, .57][j];
    for (let i = 0; i < n; i++) {
      const cap = tour * (i + .35*r()) / n;
      const d = distance + .12*(r()-.5);
      const px = x + d * Math.sin(cap) * rx;
      const pz = z + d * Math.cos(cap) * rz;
      const l = (.84 + r()*.74) * (1+.24*j);
      const geo = new THREE.DodecahedronGeometry(l);
      geo.scale(.9 + r()*.75, .69 + .29*r(), .81 + r()*.44);
      const teinte = new THREE.Color(j ? 0xb69b87 : 0x897d80).lerp(new THREE.Color(0xffd0a6), r()*.78);
      // L’ombre de la tour court au nord de l’enrochement, derrière le soleil.
      const portee = -px*SOLEIL.x-pz*SOLEIL.z;
      const travers = Math.abs(px*SOLEIL.z - pz*SOLEIL.x);
      if (portee > 0 && travers < 1.35) teinte.multiplyScalar(.67);
      g.ajouter(geo, teinte, px, -.17 + j*.55 + .49*r(), pz, cap, r()*.55, .46*r());
    }
  }
}

export function allumerLePhare(scene) {
  const g = new Peinture(), r = graine(7851);
  enrochements(g, r);
  const blanc = 0xfff1d9, rouge = 0xf34529, fer = 0x394467, joint = 0x977867;
  const tourner = (y, haut, bas, sommet, c, n = 24) => {
    const geo = new THREE.CylinderGeometry(sommet, bas, haut, n);
    g.ajouter(geo, c, 0, y + haut*.5, 0);
  };
  const boite = (a, d, y, l, h, p, c) => {
    g.ajouter(new THREE.BoxGeometry(l, h, p), c, Math.sin(a)*d, y, Math.cos(a)*d, a);
  };
  // Assises du quai à joints décalés.
  tourner(.46, 2.37, 3.64, 3.54, joint);
  for (let j = 0; j < 3; j++) {
    for (let k = 0; k < 15; k++) {
      const t = new THREE.Color(0xc9ae9d).lerp(new THREE.Color(0xfde5c5), r()*.82);
      boite(tour*(k+j*.5)/15, 3.35, 1.58 + j*.497, 1.48, .479, .48, t);
    }
  }
  tourner(2.81,.16, 3.69,3.69,0xffe6c6, 15);
  tourner(2.97,.29, 2.37,2.28,0xd3bead);
  tourner(3.26,.14, 2.28,2.11,blanc);
  // Un seul anneau rouge, large, sur une tour légèrement conique.
  tourner(3.40, 3.58, 2.11, 1.833, blanc);
  tourner(6.98, 1.83, 1.833, 1.691, rouge);
  tourner(8.81, 1.63, 1.691, 1.565, blanc);
  tourner(10.44, .36, 1.58, 1.99, 0xdabcb0);
  tourner(10.80, .24, 2.01, 2.01, blanc);
  tourner(11.04, .47, 1.83, 1.83, rouge);
  tourner(11.51, .12, 1.86, 1.86, 0xb43628);
  for (const [a, y] of [[2.34,5.25], [5.5,5.25], [.87,9.54], [4.1,9.54]]) {
    const d = 2.11 - .0774*(y-3.40);
    boite(a,d-.035,y,.30,.79,.15,0xc0a49b);
    boite(a,d+.045,y,.177,.67,.032,fer);
    boite(a,d+.06,y-.38,.40,.093,.149,blanc);
  }
  boite(1.34,2,4.14,.91,1.56,.20,0xab908a);
  boite(1.34,2.1,4.1,.71,1.5,.068,0x344c6c);
  boite(1.34,2.12,4.95,1.07,.145,.38,blanc);
  // Lentille derrière la ferronnerie de la galerie.
  tourner(11.63,.69, 1.04,1.04,rouge);
  tourner(12.32,.11, 1.19,1.19,fer);
  tourner(12.43,.93, 1.01,1.01,0x80b9df,12);
  for (let k = 0; k < 12; k++) {
    const a = k*tour/12;
    boite(a,1.03,12.88,.085,1.01,.087,fer);
    boite(a,1.76,11.94,.075,.68,.076,fer);
  }
  const mainCourante = new THREE.TorusGeometry(1.76,.062,5,24);
  g.ajouter(mainCourante,fer,0,12.27,0,0,Math.PI*.5);
  tourner(13.34,.1, 1.32,1.32,fer);
  tourner(13.44,.78, 1.35,.17,rouge);
  tourner(14.22,.21,.057,.057,fer,8);
  g.ajouter(new THREE.IcosahedronGeometry(.15,1),0xbc5833,0,14.44,0);
  const phare = g.finir(scene, 'Phare de l’entrée du port', { eclaire: true });
  phare.position.set(PHARE.x, NIVEAU, PHARE.z);

  const lentille = new THREE.Mesh(new THREE.CylinderGeometry(1.006,1.006,.79,24,1,true,0,.49),
    new THREE.MeshBasicMaterial({ color: 0xfff4bc, fog: false, side: THREE.DoubleSide }));
  lentille.name = 'Reflet tournant de la lentille';
  // Le verre bleu est un dodécagone. La lentille affleure ses pans.
  lentille.position.y = 12.90;
  phare.add(lentille);
  const disque=document.createElement('canvas');
  disque.width=disque.height=128;
  const pinceau=disque.getContext('2d'),halo=pinceau.createRadialGradient(64,64,0,64,64,64);
  halo.addColorStop(0,'#ffffde');halo.addColorStop(.14,'#ffd36fed');
  halo.addColorStop(.4,'#ffb74266');halo.addColorStop(1,'#ff984500');
  pinceau.fillStyle=halo;pinceau.fillRect(0,0,128,128);
  const eclat=new THREE.Sprite(new THREE.SpriteMaterial({
    map:new THREE.CanvasTexture(disque),depthWrite:false,blending:THREE.AdditiveBlending,
  }));
  eclat.position.y=12.90;phare.add(eclat);
  return (t,signal) => {
    lentille.rotation.y=t*.77+1.42;
    eclat.visible=signal;
    eclat.scale.setScalar(12+4*Math.sin(t*4));
  };
}
