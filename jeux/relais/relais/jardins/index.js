import { Jardin, peintures, hasard, V } from './volume.js';
import { ancrer, pot } from './pots.js';
import { olivier } from './oliviers.js';
import { fleurir } from './fleurs.js';
import { guirlande } from './fanions.js';

// Le grand arbre à gauche encadre le départ. La jeune pousse à droite
// laisse la vue sur le phare. Les paliers et la rose des vents restent libres.
// Arbres [x, z, échelle de la jarre, échelle de pousse, hauteur de fourche].
// Fleurs [x, z, échelle de coupe, couleur]. Fils [x, z, x, z, flèche, ton].
export const planDuRelais = [
  {
    nom:'Les jarres du départ', graine:7731,
    arbres:[[2.38,-9.93,1.27,1.64,0.61], [-2.9,-12.48,1.06,1.1,0.22], [3.41,-6.8,1.03,1.11,0.56], [-2.15,-6.17,1.04,1.17,0.59]],
    fleurs:[[3.82,-17.8,1.04,'fuchsia'], [3.81,-10.51,0.92,'corail'], [-3.86,-5.24,0.83,'safran']],
    fils:[[3.52,-11.8,-3.15,-4.23,0.58,2]],
  },
  {
    nom:'Les oliviers du quai', graine:61439,
    arbres:[[3.79,-2.62,0.94,0.91,0.71], [-3.76,3.8,0.96,0.94,0.75]],
    fleurs:[[-3.73,5.02,0.84,'creme'], [3.82,7.86,1.06,'safran']],
  },
  {
    nom:'Le belvédère', graine:617,
    arbres:[[3.78,14.31,1.03,1.06,0.71], [-3.74,16.3,0.77,0.75,0.34]],
    fleurs:[[3.76,15.46,0.89,'fuchsia'], [-3.8,19.36,0.94,'corail']],
    fils:[[4.04,17.50,-4.02,20.50,0.43,5]],
  },
  {
    nom:'Les jardinières de la passerelle', graine:91821,
    arbres:[[3.77,28,1.01,0.97,0.71], [-3.79,39.6,0.97,0.95,0.72]],
    fleurs:[[-3.8,30.23,1.04,'safran'], [3.78,38.17,0.96,'creme']],
  },
  {
    nom:'Le jardin de la rose des vents', graine:5077,
    arbres:[[3.81,45.46,0.92,0.96,0.8], [-3.79,52.51,1.02,1.05,0.7]],
    fleurs:[[-3.79,46.24,1.04,'corail'], [3.79,52.06,1.06,'fuchsia']],
    fils:[[-4.03,51,4.07,53,0.48,0]],
  },
];

export function planter(scene, sol) {
  return planterSelonPlan(scene, sol, planDuRelais);
}

export function planterSelonPlan(scene, sol, plantations) {
  const ancrages = ancrer(), couleurs = peintures();
  function pied(x, z) {
    const y = sol(x,z);
    if (!Number.isFinite(y)) throw new Error('Un jardin du relais se trouve hors de la terrasse.');
    return new V(x,y,z);
  }
  for (const zone of plantations) {
    const jardin = new Jardin();
    const tirer = hasard(zone.graine);
    for (const [x,z,jarre,pousse,hauteur] of zone.arbres || []) {
      const terre = pot(jardin, ancrages, pied(x,z), jarre, false, tirer);
      olivier(jardin, terre, pousse, hauteur, tirer);
    }
    for (const [x,z,taille,ton] of zone.fleurs || []) {
      const terre = pot(jardin, ancrages, pied(x,z), taille, true, tirer);
      fleurir(jardin, terre, taille, ton, tirer);
    }
    for (const [x,z,x2,z2,fleche,ton] of zone.fils || [])
      guirlande(jardin, ancrages, pied(x,z), pied(x2,z2), fleche, ton, tirer);
    jardin.poser(scene, couleurs, zone.nom);
  }
  ancrages.poser(scene);
  return {bloque:ancrages.bloque, animer:couleurs.animer};
}
