// L’apparence change sans modifier les prises ni le rôle.
import { Vector3 } from 'three';
import { squelette } from '../ajian/index.js';
import { habiller } from './corps/index.js';
import { coiffer } from './visage/index.js';
import { mains } from './mains/index.js';

export async function creerPartenaire() {
  const rig = squelette();
  const [corps, visage] = await Promise.all([habiller(rig), coiffer(rig), mains(rig)]);
  const groupe = rig.racine;
  // Le bassin transporte les maillages loin du repère de liaison. La boîte
  // de repos ne permet donc pas de décider si la peau est encore visible.
  groupe.traverse(o => {
    if (o.isSkinnedMesh) o.frustumCulled = false;
  });
  const regard = new Vector3();
  function actualiser(t, vitesse, cible, sourire) {
    corps.plier();
    visage.animer(t, cible ? regard.copy(cible) : null, sourire, vitesse);
    groupe.updateMatrixWorld(true);
  }
  return {groupe, rig, poche:corps.poche, ajusterSac:corps.ajusterSac, actualiser};
}
