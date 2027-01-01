// Tenue d’Alma. Construire une fois, puis appeler animer après la pose Ajian.
import * as THREE from 'three';
import { Coupe } from './coupe.js';
import { blouson } from './veste.js';
import { cargo } from './cargo.js';
import { baskets } from './baskets.js';
import { bandouliere } from './bandouliere.js';

function articuler(rig,sac) {
  // Les guides ne font pas partie des pistes Ajian. Un guide partage le
  // centre du coude ou du genou et garde le volume extérieur à mi-flexion.
  const guides=[];
  const os=rig.squelette.bones.slice();
  const inverses=rig.squelette.boneInverses.slice();
  for (const cote of ['left','right']) {
    for (const [partie,pli] of [['LowerArm','PliCoude'],['LowerLeg','PliGenou']]) {
      const articulation=rig.os[cote+partie];
      const guide=new THREE.Bone();
      guide.name=cote+pli;
      guide.position.copy(articulation.position);
      articulation.parent.add(guide);
      guides.push([guide,articulation]);
      os.push(guide);
      inverses.push(inverses[os.indexOf(articulation)].clone());
    }
  }
  // Les bouts de la bretelle viennent exactement aux anneaux de la besace.
  // Son inverse de repos est exprimée dans le repère du personnage.
  sac.updateMatrix();
  os.push(sac);
  inverses.push(sac.matrix.clone().invert().multiply(inverses[os.indexOf(rig.os.hips)]));
  const squelette = new THREE.Skeleton(os,inverses);
  function plier() {
    for (const [guide,articulation] of guides)
      guide.quaternion.identity().slerp(articulation.quaternion,.5);
  }
  return {squelette,plier};
}

export function habiller(rig) {
  const ateliers={corps:new Coupe(),tissu:new Coupe(),metal:new Coupe()};
  blouson(ateliers);
  cargo(ateliers);
  baskets(ateliers);
  const sac=bandouliere(rig,ateliers);
  const {squelette,plier}=articuler(rig,sac.os);
  ateliers.corps.confectionner('Cou, avant-bras et chevilles',rig.racine,squelette,.12,.76);
  ateliers.tissu.confectionner('Blouson, cargo, baskets et bandoulière',rig.racine,squelette,.72,.81);
  ateliers.metal.confectionner('Boucle de réglage, tirette et œillets',rig.racine,squelette,.76,.36,.33);
  function animer(t=0,vitesse=0) {
    sac.animer(t,vitesse);
    plier();
  }
  return {animer,poche:sac.poche,ajusterSac:sac.animer,plier};
}
