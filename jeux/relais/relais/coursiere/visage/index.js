import * as THREE from 'three';
import { borne, doux } from './volume.js';
import { visage } from './portrait.js';
import { regard } from './regard.js';
import { coiffe } from './coiffure.js';

/**
 * Visage pour le squelette portable Ajian, avant local +Z, os head.
 * Seul l’os déplace le crâne. Les expressions suivent l’horloge de la
 * scène, sans dépendre de la pose ni de l’image qui viennent de passer.
 */
export function coiffer(rig) {
  const tete = new THREE.Group();
  tete.name = 'Visage et visière';
  rig.os.head.add(tete);
  tete.scale.set(1.055,1.04,1.045);
  tete.position.y = -.004;
  const direction = new THREE.Vector3();
  const sourire = visage(tete);
  const yeux = regard(tete);
  const cheveux = coiffe(tete);

  function animer(t, cible = null, expression = 0, vitesse = 0) {
    const joie = borne(expression);
    // L’os conserve la prise. La tête seule accompagne le regard,
    // dans son repère au repos, sans accumuler une rotation par image.
    let cap = 0, site = 0, penchant = 0;
    if (cible) {
      rig.os.head.worldToLocal(direction.copy(cible));
      direction.y -= .06;
      direction.normalize();
      const devant = doux(.18,.72,direction.z);
      cap = devant*borne(.68*Math.atan2(direction.x,direction.z),-.47,.47);
      site = -devant*borne(.7*Math.asin(direction.y),-.21,.24);
      penchant = devant*joie*(-.176+.054*Math.sin(2.4*t));
    }
    tete.rotation.set(site,cap,penchant,'YXZ');
    sourire(joie);
    yeux(t,cible,joie);
    cheveux(t,vitesse);
  }
  animer(0);
  return { animer };
}
