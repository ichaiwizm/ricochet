import * as THREE from 'three';
import { rafale } from '../jardins/vent.js';
import { tour } from './atelier.js';
import { niveau, OISEAUX } from './houle.js';
import { coque, vol } from './formes.js';

function maille(donnees, facettes = false) {
  const b = Uint8Array.from(atob(donnees), c => c.charCodeAt(0)).buffer;
  const [n, faces] = new Uint32Array(b, 0, 2);
  const metres = Float32Array.from(new Int16Array(b, 8, 3*n), x => x*.001);
  const triangles = new Uint16Array(b, 8 + n*6, faces*3);
  const rgb = new Uint8Array(b, 8 + (n+faces)*6);
  const couleurs = new Float32Array(3*n), c = new THREE.Color();
  for (let i=0; i<rgb.length; i+=3) {
    c.setRGB(rgb[i]/255, rgb[i+1]/255, rgb[i+2]/255, THREE.SRGBColorSpace);
    c.toArray(couleurs, i);
  }
  let geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.BufferAttribute(metres,3));
  geo.setAttribute('color', new THREE.BufferAttribute(couleurs,3));
  geo.setIndex(new THREE.BufferAttribute(triangles,1));
  if (facettes) geo = geo.toNonIndexed();
  geo.computeVertexNormals();
  return geo;
}

function plier(geo, deformation) {
  const pts = geo.getAttribute('position').clone();
  for (let i = 0; i < pts.count; i++) {
    const [x,y,z] = deformation(pts.getX(i),pts.getY(i),pts.getZ(i));
    pts.setXYZ(i,x,y,z);
  }
  const autre = new THREE.BufferGeometry();
  autre.setAttribute('position',pts);
  autre.setIndex(geo.getIndex());
  autre.computeVertexNormals();
  (geo.morphAttributes.position ??= []).push(pts);
  (geo.morphAttributes.normal ??= []).push(autre.getAttribute('normal'));
}

function taillerLesVoiles() {
  const pts = [], couleurs = [], triangles = [], creux = [];
  const n = 8, pas = n+1;
  for (const foc of [false, true]) {
    const depart = pts.length/3;
    for (let j = 0; j <= n; j++) for (let i = 0; i <= n; i++) {
      const u = i/n, v = j/n;
      const pied = foc ? 3.08 - 2.24*u : .358 - 3.18*u;
      const tete = foc ? .669 - .096*u : .353 - .113*u;
      const h = foc ? 1.09 + .37*u : 1.59;
      const x = pied + v*(tete-pied) - .16*v*(1-v)*u;
      const y = h + v*((foc ? 7.24 : 7.71)-h);
      const ventre = Math.pow(1-v,.9) * Math.sin(Math.PI*u) * (foc ? .36 : .53);
      const blanc = new THREE.Color(foc ? 0xfffcf4 : 0xfff2d6);
      if (j === 0 || j === n) blanc.lerp(new THREE.Color(0xf6b181),.37);
      blanc.multiplyScalar(.94+.09*u);
      pts.push(x,y,0);
      couleurs.push(blanc.r,blanc.g,blanc.b);
      creux.push(ventre);
      if (i && j) {
        const k = depart + j*pas + i;
        triangles.push(k-pas-1,k-pas,k, k-pas-1,k,k-1);
      }
    }
  }
  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(pts,3));
  geo.setAttribute('color', new THREE.Float32BufferAttribute(couleurs,3));
  geo.setIndex(triangles);
  geo.computeVertexNormals();
  for (const signe of [-1,1]) {
    let i = 0;
    plier(geo, (x,y) => [x,y,signe*creux[i++]]);
  }
  return geo;
}

// Centre, rayons, durée du tour, position de départ et taille relative.
// Les petites unités restent dans la passe, les autres virent au large.
const routes = [
  [-44,109,9,19,129,-1.52,1.44],
  [-27,96,5,8,93,2.18,1.24],
  [-77,96,13,12,120,1.25,.97],
  [-97,14,25,32,151,.53,1.05],
  [-55,-58,17,28,143,2.38,.86],
  [-28,-103,14,16,131,-.19,.82],
];

function voilier(scene, corps, toile, route, trace) {
  const [cx,cz,rx,rz,duree,phase,taille] = route;
  const bateau = new THREE.Mesh(corps, new THREE.MeshLambertMaterial({
    vertexColors: true, emissive: 0x170f0c,
  }));
  const voiles = new THREE.Mesh(toile, new THREE.MeshLambertMaterial({
    vertexColors: true, side: THREE.DoubleSide, emissive: 0x96939a,
  }));
  bateau.name = 'Sloop à deux voiles';
  voiles.name = 'Foc et grand-voile';
  bateau.add(voiles);
  bateau.scale.setScalar(taille);
  scene.add(bateau);

  return t => {
    const a = phase + t*tour/duree;
    const x = cx + rx*Math.cos(a), z = cz + rz*Math.sin(a);
    const cap = Math.atan2(-rz*Math.cos(a),-rx*Math.sin(a));
    const dx = Math.cos(cap), dz = -Math.sin(cap);
    const sous = (avant, cote) => niveau(x+(dx*avant-dz*cote)*taille,
      z+(dz*avant+dx*cote)*taille, t);
    // Filtrer les petites rides à l’échelle de la carène. Les trois appuis
    // longitudinaux règlent le pilonnement. Les deux bords donnent le roulis.
    const nez = sous(2.26,0), poupe = sous(-2.26,0);
    const babord = sous(0,-.89), tribord = sous(0,.89);
    const eau = (nez+poupe+2*tribord+2*babord+3*sous(0,0))/9;
    const vent = .42*(-dz) + .91*dx;
    const poussee = Math.tanh(3.3*vent) * (.62 + .34*rafale(t,x,z) + .03*Math.sin(5.5*t+phase));
    const gite = .088*poussee + .68*Math.atan2(babord-tribord,1.78*taille);
    const tangage = Math.atan2(nez-poupe,4.52*taille);
    bateau.position.set(x,eau,z);
    bateau.rotation.set(gite,cap,tangage,'YZX');
    voiles.morphTargetInfluences[0] = Math.max(0,-poussee);
    voiles.morphTargetInfluences[1] = Math.max(0,poussee);
    trace.set(x,z,cap,taille);
  };
}

export function tracerLesVoiliers(scene) {
  const corps = maille(coque,true), toile = taillerLesVoiles();
  const traces = routes.map(() => new THREE.Vector4());
  const barres = routes.map((route,i) => voilier(scene,corps,toile,route,traces[i]));
  return { traces, animer(t) { for (const barrer of barres) barrer(t); } };
}

function envergure() {
  const geo = maille(vol);
  for (const a of [-.54,.66]) {
    plier(geo, (x,y,z) => {
      const portee = Math.abs(z);
      if (portee <= .108) return [x,y,z];
      // L’épaule entraîne le bras. La main plie au bord des rémiges.
      const bras = Math.min(.32, portee-.108);
      const main = Math.max(0,portee-.428);
      const angle = a * THREE.MathUtils.smoothstep(portee,.108,.23);
      const poignet = angle - .21;
      const largeur = .108 + bras*Math.cos(angle) + main*Math.cos(poignet) - y*Math.sin(angle);
      const hauteur = bras*Math.sin(angle) + main*Math.sin(poignet) + y*Math.cos(angle);
      return [x, hauteur, Math.sign(z)*largeur];
    });
  }
  return geo;
}

// Les oiseaux changent de hauteur en sortie de virage. Les battements
// interviennent par séries décalées, entre de longs passages en vol plané.
export function suivreLesGoelands(scene) {
  const forme = envergure();
  const mat = new THREE.MeshLambertMaterial({ vertexColors: true });
  const vols = [
    [0,14,19,17,.4,1.1], [0,15,20,17.4,.08,.33], [0,20,25,22,2.29,-1.7],
    [1,15,20,21,3.81,2.43], [1,16,18,19.5,4.54,.6], [1,23,26,26,.25,-2.36],
  ];
  const groupe = vols.map(([zone, rx, rz, duree, phase, h]) => {
    const o = new THREE.Mesh(forme,mat);
    o.name = 'Goéland en vol';
    scene.add(o);
    const centre = OISEAUX[zone], w = tour/duree;
    return t => {
      const angle = phase + w*t, s = Math.sin(angle), c = Math.cos(angle);
      const x = centre.x + rx*c, z = centre.z + rz*s;
      const y = centre.y + h + 1.6*Math.sin(angle+phase) + .64*Math.cos(2*angle);
      const vx = -rx*w*s, vz = rz*w*c;
      const vy = w*(1.6*Math.cos(angle+phase)-1.28*Math.sin(2*angle));
      const vitesse = Math.hypot(vx,vz);
      const inclinaison = Math.atan2(rx*rz*w*w*w,9.81*vitesse);
      o.position.set(x,y,z);
      o.rotation.set(inclinaison,Math.atan2(-vz,vx),Math.atan2(vy,vitesse),'YZX');
      const reprise = THREE.MathUtils.smoothstep(Math.sin(t*.84 + phase*8),.32,.90);
      const aile = reprise * Math.sin(t*18.6 + phase*6) + .096*Math.sin(2.32*t+phase);
      o.morphTargetInfluences[0] = Math.min(1,Math.max(0,-aile));
      o.morphTargetInfluences[1] = Math.min(1,Math.max(0,aile));
    };
  });
  return t => { for (const voler of groupe) voler(t); };
}
