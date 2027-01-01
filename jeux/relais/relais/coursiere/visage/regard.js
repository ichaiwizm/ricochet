import * as THREE from 'three';
import { borne, doux, entre, expressions, nuance, poser } from './volume.js';
import { peau } from './portrait.js';

// Un disque d’iris brun sur la cornée. La texture ne contient aucune
// expression. La découpe de l’œil est faite par le relief des paupières.
const ETENDUE = 76;
const ETENDUE_PROJETEE = ETENDUE * 1.23;
function iris() {
  const n = 192, pixels = new Uint8Array(n*n*4);
  for (let j=0; j<n; j++) for (let i=0; i<n; i++) {
    const x = ETENDUE*((i+.5)/n-.5), y = ETENDUE*((j+.5)/n-.5);
    const distance = Math.hypot(x,y*.96), theta = Math.atan2(y,x);
    const profondeur = .5-y/26;
    const ambre = .08*Math.sin(16*theta)+.055*Math.cos(23*theta+.2*distance);
    let teinte = nuance(0x371b1d,0xc96a22,profondeur+ambre);
    teinte = nuance(teinte,0xe68c32,.75*doux(-4,-9,y)*doux(11,8,distance));
    teinte = nuance(teinte,0x2b1517,doux(9.8,11.9,distance));
    teinte = nuance(teinte,0x1d0f15,doux(7.5,6.6,distance));
    teinte = nuance(teinte,0xfff3dc,doux(11.9,12.6,distance));
    teinte = nuance(teinte,0xfffbef,doux(3.28,2.56,Math.hypot(x+3.85,y-4.8)));
    teinte = nuance(teinte,0xffdfb8,doux(1.43,.75,Math.hypot(x-4.1,y+4.9)));
    const o = 4*(j*n+i);
    teinte.convertLinearToSRGB();
    pixels[o] = Math.round(teinte.r*255);
    pixels[o+1] = Math.round(teinte.g*255);
    pixels[o+2] = Math.round(teinte.b*255);
    pixels[o+3] = 255;
  }
  const carte = new THREE.DataTexture(pixels,n,n,THREE.RGBAFormat);
  carte.colorSpace = THREE.SRGBColorSpace;
  carte.magFilter = THREE.LinearFilter;
  carte.minFilter = THREE.LinearMipmapLinearFilter;
  carte.generateMipmaps = true;
  carte.needsUpdate = true;
  return carte;
}

// t croît du canal lacrymal à la tempe. Le bord suit le galbe de l’œil,
// même lors du clignement. La joue remonte un peu la paupière inférieure.
function fente(s, t, joie, fermeture) {
  const x = s*(37.8 + 24.7*t);
  const a = 58+3.25*t;
  const r = Math.pow(Math.max(0,1-t*t),.75);
  const bas = a - (10.5-2.1*joie)*r;
  const haut = a + (15.6 - 1.32*t - 1.4*joie)*r;
  const joint = a - (3.4 - 1.6*joie)*r;
  return { x, a, r, bas:entre(bas,joint,fermeture), haut:entre(haut,joint,fermeture) };
}

function cornee(x,y,joie) {
  const t = (Math.abs(x)-37.8)/24.7;
  const v = (y-58-3.25*t)/22;
  const relief = Math.max(0, 1-t*t - v*v);
  return peau(x,y,joie) + .98 + 17*(Math.sqrt(.31+.69*relief) - Math.sqrt(.31)) + 1.2*relief;
}

function dessinYeux(lot,joie,fermeture) {
  for (const s of [-1,1]) {
    lot.surface(30,10,(u,v)=>{
      const {x,bas,haut} = fente(s,2*u-1,joie,fermeture);
      const y = entre(bas,haut,v);
      return [x,y,cornee(x,y,joie),.5,.5];
    },(u,v)=>{
      const ton = nuance(0xfffdfb,0xb87c6a,.83*(2*u-1)**6);
      return nuance(ton,0x996357,.66*v**4);
    },{inverser:s<0});
  }
}

function dessinPaupieres(lot,joie,fermeture) {
  for (const s of [-1,1]) {
    for (const hautDeLoeil of [false,true]) {
      const signe = hautDeLoeil ? 1 : -1;
      lot.surface(30,7,(u,v)=>{
        const t = 2*u-1;
        const {x,a,r,haut,bas} = fente(s,t,joie,fermeture);
        const contact = hautDeLoeil ? haut : bas;
        const y = entre(contact, a+signe*(.45+(hautDeLoeil?24:16)*r), v);
        const z = entre(cornee(x,y,joie)+.52,peau(x,y,joie)-.37,doux(.17,1,v))
          + r*1.35*Math.sin(v*Math.PI);
        return [x,y,z];
      },(u,v,[x,y])=>{
        const ton = hautDeLoeil ? nuance(0x8d3c2d,0xc46344,doux(.06,.73,v))
          : nuance(0xb55237,0xd66a48,doux(.02,.85,v));
        return nuance(ton,0xdd6841,.3*doux(44,34,y));
      },{inverser:s*signe<0});

      // Le bourrelet qui borde l’ouverture donne son épaisseur à la paupière.
      const cil = [];
      for (let i=0; i<=24; i++) {
        const t = i/12-1;
        const {x,haut,bas,r} = fente(s,t,joie,fermeture);
        const y = hautDeLoeil ? haut + .48*r : bas - .1*r;
        const l = hautDeLoeil ? (2.53+.88*t)*(.32+.68*r) : (.56+.34*t)*(.2+.8*r);
        cil.push([x,y,cornee(x,y,joie)+1.08,l,l*.67]);
      }
      if (hautDeLoeil) {
        const y = cil[cil.length-1][1];
        cil.push([64.9*s,y+1.9,peau(64.9,y+1.9,joie)+2.25,1.66,1.04],
          [68.7*s,y+6-.87*fermeture,peau(68.7,y+6,joie)+1.9,.04,.05]);
      }
      lot.trait(cil, [s*.15,0,1], hautDeLoeil ? 0x28141a : 0x71322b,{faces:7,pas:1});
    }

    // Arcade épaisse vers le nez. Le sourcil droit se lève le premier.
    const courbe = [];
    for (const [x,y,l] of [[13,81,1.5],[18,82,4.2],[32,86,4.9],[44,88,4.2],
      [54,87,3.55],[65,82,1.84],[71,76,.14]]) {
      const levee = (1-doux(32,71,x)) * ((s>0 ? 5.2 : 1.8)*joie-.9*fermeture);
      const h = y + levee + (s>0 ? .8 : -.3);
      courbe.push([s*x,h,peau(x,h,joie)+1.7,l,l*.53]);
    }
    lot.trait(courbe,[.18*s,0,1],(u,v)=>
      nuance(0x361b1a,0x56291b,.63*Math.sin(v*Math.PI)*doux(.05,.4,u)),{faces:9});
  }
}

const poses = [[0,0],[1,0],[0,.5],[1,.5],[0,1],[1,1]];

function ouvrir(piece,joie,fermeture) {
  const m = piece.morphTargetInfluences;
  const mi = 1-Math.abs(2*fermeture-1);
  const fin = Math.max(0,2*fermeture-1);
  m[0] = joie * (1-mi-fin);
  m[1] = (1-joie)*mi;
  m[2] = joie*mi;
  m[3] = (1-joie)*fin;
  m[4] = joie*fin;
}

function clignement(t) {
  const instant = t%23.37;
  for (const depart of [2.83,6.14,10.87,11.27,14.55,20.18]) {
    const d = instant - depart;
    if (d>=0 && d<.209) return doux(0,.067,d)*(1-doux(.082,.209,d));
  }
  return 0;
}

export function regard(parent) {
  const carte = iris();
  const globe = poser(parent,expressions(dessinYeux,poses),'Yeux noisette',{
    map:carte, roughness:.85, emissiveMap:carte, emissive:0xffffff,
    emissiveIntensity:.17,
  },false);
  const cadre = poser(parent,expressions(dessinPaupieres,poses),'Paupières et sourcils',
    { roughness:.82, emissive:0x230804, emissiveIntensity:.3 },false);
  const local = new THREE.Vector3();
  const { uv, position } = globe.geometry.attributes;
  const posesYeux = globe.geometry.morphAttributes.position;
  uv.setUsage(THREE.DynamicDrawUsage);
  let dernierX, dernierY, derniereConvergence, derniereJoie, dernierBattement;

  return (t,cible,joie) => {
    const battement = Math.max(.085*joie,clignement(t));
    ouvrir(globe,joie,battement);
    ouvrir(cadre,joie,battement);
    // À la fermeture il ne doit rester que le trait des cils.
    globe.visible = battement < .994;
    if (!globe.visible) return;
    let dx = 0, dy = 0, convergence = 0;
    if (cible) {
      // La cible du joueur reste en mètres. Revenir au regard de course si
      // elle sort du champ, même si la tête a tourné dans une reprise.
      parent.worldToLocal(local.copy(cible));
      const x = local.x, y = local.y-.058, z = local.z-.096;
      const devant = doux(.24,.74,z / Math.max(.001,Math.hypot(x,y,z)));
      const distance = Math.max(.3,z);
      dx = devant*borne(x/distance*20,-6.8,6.8);
      dy = devant*borne(y/distance*23,-5,5);
      convergence = devant*Math.min(1.4,.86/distance);
      // Très bref regard vers les mains lorsqu’elles entrent dans le champ.
      const phase = t%8.36;
      dy -= devant * joie * 4.1*doux(3.14,3.23,phase)*(1-doux(3.63,3.74,phase));
    }
    if (dx===dernierX && dy===dernierY && convergence===derniereConvergence &&
        joie===derniereJoie && battement===dernierBattement) return;
    dernierX=dx; dernierY=dy; derniereConvergence=convergence;
    derniereJoie=joie; dernierBattement=battement;
    // Les coordonnées de la cornée suivent le globe et non le bord mobile
    // de la paupière. L’iris garde sa taille pendant la fermeture.
    for (let i=0; i<uv.count; i++) {
      const x = position.getX(i);
      const s = x<0 ? -1 : 1;
      const base = position.getY(i);
      let y = base;
      for (let k=0;k<posesYeux.length;k++) {
        y += (posesYeux[k].getY(i)-base)*globe.morphTargetInfluences[k];
      }
      uv.setXY(i,.5+(x*1000-s*(37.8-convergence)-dx)/ETENDUE_PROJETEE,
        .5+(y*1000-60.4-dy)/ETENDUE_PROJETEE);
    }
    uv.needsUpdate = true;
  };
}
