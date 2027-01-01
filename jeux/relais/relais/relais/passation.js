import * as THREE from 'three';
import { appuis } from '../courrier/appuis.js';
import { creerEtui } from '../courrier/index.js';
import { mainDuJoueur } from '../coursiere/mains/index.js';

const borne = x => Math.min(1,Math.max(0,x));
const doux = x => (x=borne(x), x*x*(3-2*x));

// Faire suivre le rangement à la main après la fin de la piste d’accessoire.
// Le coude reste dans le plan de flexion d’Ajian, sans modifier la
// longueur d’aucun os ou les rotations des phalanges.
function preparerBras(rig, cote, jambe=false) {
  const bras = rig.os[cote+(jambe?'UpperLeg':'UpperArm')], avant = rig.os[cote+(jambe?'LowerLeg':'LowerArm')];
  const poignet = rig.os[cote+(jambe?'Foot':'Hand')], angle = new THREE.Quaternion();
  const haut = new THREE.Vector3(), coude = haut.clone(), bas = haut.clone();
  const axe = haut.clone(), pli = haut.clone(), guide = haut.clone();
  const v1 = haut.clone(), v2 = haut.clone(), pivot = new THREE.Quaternion();
  const parent = pivot.clone(), local = pivot.clone();
  function pointer(os, de, vers) {
    if (de.lengthSq() < 1e-8 || vers.lengthSq() < 1e-8) return;
    pivot.setFromUnitVectors(de.normalize(),vers.normalize());
    os.parent.getWorldQuaternion(parent);
    local.copy(parent).invert().multiply(pivot).multiply(parent);
    os.quaternion.premultiply(local).normalize();
    os.updateWorldMatrix(false,true);
  }
  return function guider(cible, poids, conserverMain = false) {
    if (poids <= 0) return;
    if (conserverMain) poignet.getWorldQuaternion(angle);
    bras.getWorldPosition(haut);
    avant.getWorldPosition(coude);
    poignet.getWorldPosition(bas);
    const a = haut.distanceTo(coude), b = coude.distanceTo(bas);
    guide.copy(bas).lerp(cible, poids);
    axe.subVectors(guide,haut);
    const distance = THREE.MathUtils.clamp(axe.length(),Math.abs(a-b)+0.001,a+b-0.001);
    if (axe.lengthSq() < 1e-6) return;
    axe.normalize();
    pli.subVectors(coude,haut);
    pli.addScaledVector(axe,-pli.dot(axe));
    if (pli.lengthSq() < 0.00002) return;
    const longueur = (distance*distance+a*a-b*b)/(2*distance);
    const largeur = Math.sqrt(Math.max(0,a*a-longueur*longueur));
    v1.subVectors(coude,haut);
    v2.copy(axe).multiplyScalar(longueur).addScaledVector(pli.normalize(),largeur);
    pointer(bras,v1,v2);
    avant.getWorldPosition(coude);
    poignet.getWorldPosition(bas);
    pointer(avant,v1.subVectors(bas,coude),v2.subVectors(guide,coude));
    if (conserverMain) {
      avant.getWorldQuaternion(parent);
      poignet.quaternion.copy(parent.invert().multiply(angle)).normalize();
    }
  };
}

export async function passation(scene, camera, partenaire, montage, regles) {
  const { suite, reperes } = montage;
  const { rig, poche } = partenaire;
  const etui = await creerEtui();
  const main = await mainDuJoueur();
  main.traverse(o => { o.castShadow = false; });
  scene.add(etui,main);
  const ancre = new THREE.Object3D();
  const arrivee = new THREE.Vector3(), prise = arrivee.clone(), destination = arrivee.clone();
  const orientation = new THREE.Quaternion(), versLaMain = orientation.clone();
  const inclinaison = new THREE.Euler(0,0,0,'YXZ');
  // Dans la source, les deux paumes encadrent une boîte. Réduire la portée
  // pour que le majeur passe sous la virole et le pouce devant le fût.
  const bras = ['left','right'].map((cote,i) => {
    const {Hand, MiddleProximal, MiddleIntermediate, ThumbDistal} = appuis[cote];
    const cible = new THREE.Vector3(
      (i ? 1 : -1)*(appuis.demiLongueur+0.012)+Hand[0]-MiddleProximal[0],
      -0.041+Hand[1]-MiddleIntermediate[1],
      0.032+Hand[2]-ThumbDistal[2],
    );
    return {guider:preparerBras(rig,cote), cible};
  });
  const pieds=['left','right'].map(cote=>preparerBras(rig,cote,true));
  const axe=new THREE.Vector3(0,1,0), rotation=new THREE.Quaternion();
  function offrir(t) {
    // Pied avancé et corps de trois quarts. Les semelles restent à la cote
    // de la prise, même lorsque le bassin descend pour élargir les appuis.
    const {hips,spine}=rig.os;
    hips.position.y-=.056;
    hips.quaternion.premultiply(rotation.setFromAxisAngle(axe,1.01));
    spine.rotateX(-.07);
    spine.rotateZ(-.109);
    pieds[0](prise.set(.267,.076,-12.69),1,true);
    pieds[1](prise.set(-.232,.076,-12.338),1,true);
    bras[1].guider(prise.set(-.332,.804,-12.4),1);
    ancre.position.set(.181,1.147+.009*Math.sin(t*2.7),-13.068);
    ancre.rotateY(-.32);
    ancre.rotateZ(.10);
  }
  const porter = new THREE.Object3D();
  const tFin = reperes[regles.retour].fin;
  const debRangement = tFin-0.62, finRangement = tFin+0.25;

  function dansLaPoche(t) {
    const u = borne((t-debRangement)/(finRangement-debRangement));
    poche.getWorldPosition(arrivee);
    poche.getWorldQuaternion(orientation);
    const haut = destination.set(0,1,0).applyQuaternion(orientation);
    ancre.position.lerp(arrivee, doux(u/0.85));
    ancre.position.addScaledVector(haut, 0.064*Math.sin(u*Math.PI)-0.098*doux((u-0.67)/0.33));
    ancre.quaternion.slerp(orientation,doux(u/0.77));
    prise.set(0.066,0.038,-0.064).applyQuaternion(ancre.quaternion).add(ancre.position);
    prise.addScaledVector(haut,0.10*doux((u-0.69)/0.31));
    bras[1].guider(prise,doux(u/0.35)*(1-doux((t-finRangement+0.08)/0.41)));
  }
  function tenir(t, distance, vitesse, transfert, entrer,elan) {
    // Porteur en coordonnées caméra. La distance parcourue règle le balancement.
    const allonge = transfert === null ? 0 : Math.sin(Math.PI * transfert);
    const h = Math.tan(camera.fov*Math.PI/360)*0.50;
    const amplitude = Math.min(1, vitesse*0.42);
    const balancement = amplitude * 0.007;
    const dx = Math.min(0.213, h*camera.aspect*0.49);
    porter.position.set(
      dx-0.11*allonge + balancement*Math.sin(distance*3.4),
      -h*0.66 + elan*.023 + 0.084*allonge + balancement*Math.sin(distance*6.8+0.9) + 0.002*Math.sin(t*2.7),
      -0.49 - 0.11*allonge
    );
    inclinaison.set(-0.2-0.1*allonge-elan*.19, -0.39+0.18*allonge, -0.16 + balancement*3*Math.sin(distance*3.4));
    porter.quaternion.setFromEuler(inclinaison);
    porter.position.applyMatrix4(camera.matrixWorld);
    porter.quaternion.premultiply(camera.quaternion);
    main.serrer(transfert === null ? 1 : entrer
      ? doux((transfert-0.40)/0.20) : 1-doux((transfert-0.35)/0.21));

  }

  // Unique étui du début à la fin. La pose du monde et celle du joueur se
  // rejoignent avant le changement de porteur. Aucun changement de parent.
  function actualiser({phase, progression, temps, montre, t, distance, vitesse, vy=0, glisse=0, retombee=0}) {
    const transfert = phase === 'prendre' || phase === 'rendre';
    const porte = phase === 'course' || phase === 'retour';
    const reprise = phase === 'reprise';
    const remis = phase === 'merci' || phase === 'fin';
    main.visible = transfert || porte;
    etui.visible = (!reprise || montre) && (!remis || temps < finRangement);
    if (!etui.visible && !(remis && temps < finRangement+0.35)) return;
    const i = phase === 'offre' || phase === 'prendre' || reprise || (phase !== 'rendre' && temps < reperes[regles.retour].debut) ? regles.offre : regles.retour;
    suite.objet(i, regles.accessoire, temps, ancre);
    ancre.position.add(destination.set(0,appuis.hauteur,0).applyQuaternion(ancre.quaternion));
    if(phase==='offre') {
      offrir(t);
    }
    // Lâcher après la prise, puis retrouver ces mêmes appuis à la remise.
    const premier = i === regles.offre;
    const poids = premier ? (reprise ? 1 : 1-doux((temps-montage.debut)/0.35)) :
      doux((temps-reperes[regles.retour].debut)/0.47)*(1-doux((temps-debRangement)/0.31));
    if (poids > 0) {
      for (const {guider,cible} of bras) {
        if(phase==="offre" && guider===bras[1].guider) continue;
        prise.copy(cible).applyQuaternion(ancre.quaternion).add(ancre.position);
        guider(prise,poids,true);
      }
    }
    if (remis && temps >= debRangement) dansLaPoche(temps);
    if (main.visible) tenir(t,distance,vitesse,transfert ? progression : null,phase === 'prendre',porte ? Math.tanh(vy*.17+glisse*2-retombee*9) : 0);
    let u = porte ? 1 : 0;
    if (transfert) u = phase === 'prendre' ? doux((progression-0.56)/0.44) : 1-doux((progression-.52)/.48);
    etui.position.copy(ancre.position).lerp(porter.position, u);
    etui.quaternion.copy(ancre.quaternion).slerp(versLaMain.copy(porter.quaternion),u);
    if (transfert) etui.position.y += 0.043 * 4*u*(1-u);
    if (main.visible) {
      // La même prise, du contact aux doigts qui se desserrent. Seule la main
      // vide peut quitter le repère du tube pour sortir du champ.
      main.position.copy(etui.position);
      main.quaternion.copy(etui.quaternion);
      if (transfert) {
        const libre = phase === 'prendre' ? 1-doux(progression/0.40) : doux((progression-0.83)/0.17);
        main.position.add(destination.set(0.075,-0.23,0.12).applyQuaternion(camera.quaternion).multiplyScalar(libre));
      }
    }
  }
  return { actualiser, etui, main, rangement:finRangement-0.14 };
}
