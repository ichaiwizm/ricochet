import { baliser } from './terrasses/balisage.js';
import { course, tournee, solDuQuartier } from './relais/parcours.js';
import * as THREE from 'three';
import { chargerPrises } from './ressources.js';
import { creerPartenaire } from './coursiere/index.js';
import { pleinSoleil, contacts } from './lumiere/index.js';
import { extraireSol } from './terrains/index.js';
import { batirTerrasses } from './terrasses/index.js';
import { planter } from './jardins/index.js';
import { batirVillage } from './village/index.js';
import { ouvrirLeLarge } from './large/index.js';
import { sonoriser } from './bruits/index.js';
import { partition } from './relais/partition.js';
import { preparerMouvement } from './relais/mouvement.js';
import { passation } from './relais/passation.js';
import { organiser } from './relais/partie.js';
import { presenter } from './relais/indications.js';

const toile = document.getElementById('toile');
const avis = document.getElementById('avis');
const visite = document.documentElement.dataset.activite === 'observation';
const hote = etat => {
  if (visite) window.webkit?.messageHandlers?.ricochet?.postMessage({etat});
};

function echec(erreur) {
  console.error(erreur);
  avis.textContent = 'Le port n’a pas pu s’ouvrir. Vérifie que le navigateur accepte WebGL 2 ou rouvre le jeu.';
  avis.hidden = false;
  document.getElementById('gestes').hidden = true;
  if (visite) hote('erreur');
}

async function lancer() {
  const ressources = new AbortController();
  const {signal} = ressources;
  const scene = new THREE.Scene();
  const {rendu,camera,ajuster,eclairer} = pleinSoleil(scene,toile);
  const banque = await chargerPrises(signal);
  const [montage,partenaire] = await Promise.all([
    preparerMouvement(banque,partition),creerPartenaire(),
  ]);
  const {groupe,rig} = partenaire;
  scene.add(groupe);
  const trajet = montage.reperes[partition.parcours];
  const emprises = extraireSol(await banque.charger(trajet.id),trajet);
  const appui = emprises.obstacles.find(o => o.genre === 'appui');
  if (!appui) throw new Error('Il manque le muret du relais.');
  const toits=new THREE.Group(), quartier=new THREE.Group(), baie=new THREE.Group();
  scene.add(toits,quartier,baie);
  const terrasses = await batirTerrasses(toits,emprises);
  const {sol,vide} = terrasses;
  const balisage = visite ? null : baliser(scene,sol,course);
  const [jardins,mer,colis] = await Promise.all([
    planter(toits,sol), ouvrirLeLarge(baie),passation(scene,camera,partenaire,montage,partition),
    batirVillage(quartier),
  ]);
  // Laisser un chenal entre le ponton et la façade la plus avancée de la criée.
  const recul=7-new THREE.Box3().setFromObject(quartier).min.x;
  let secteur=tournee[0];
  const appuis = contacts(scene,rig,(x,z)=>solDuQuartier(secteur,sol,x,z));
  const son = sonoriser();
  const survol = (x,z) => Math.max(terrasses.survol(x,z), sol(x,z-0.12)+0.23, sol(x,z+0.12)+0.23);
  const partie = organiser({camera,toile,montage,regles:partition,rig,sol,parapet:terrasses.retour,visite,son,
    survol, eviter:jardins.bloque, appui, vide});
  const aide = presenter({toile, phases:montage.phases, action:partie.action, visite});
  const cible = rig.os.hips.position;
  let dernier = 0, t = 0, anime = 0, image = 0, interrompu = false;
  let cache = false, menu = Boolean(window.ricochetEntrees?.ouvert);
  let pret = false, ferme = false, premierGeste = false;
  const controle = new URLSearchParams(location.search).has('images-espacees');
  let prochainDessin = 0;
  function dessiner(dt) {
    t += dt;
    ajuster();
    const etat = partie.avancer(dt);
    const {temps, phase, vitesse, distance, rythme} = etat;
    secteur=tournee[etat.etape]||tournee[0];
    toits.visible=!secteur.marche&&!secteur.ponton;
    quartier.position.set(secteur.ponton?recul:0,secteur.ponton?6:0,secteur.marche?6:0);
    baie.position.y=secteur.ponton?7.3:secteur.marche?3:0;
    const allure = Math.min(7.5,montage.suite.allure(temps));
    const regarde = etat.reaction>0 || phase === 'offre' || phase === 'rendre' || phase === 'fin';
    anime += dt*(regarde ? 1 : Math.max(.25,rythme));
    const expressions = phase === 'reprise' ? temps : anime;
    // Alma accuse réception par un signe de l'avant-bras. La prise Ajian
    // rétablit la pose à chaque image. Ne pas modifier l'appui du muret.
    if(phase==='course' && etat.reaction>0 && Math.abs(cible.z-appui.z)>2.8) {
      const poids=Math.sin(Math.PI*Math.min(1,etat.reaction/(etat.flash>0 ? .65 : .95)));
      rig.os.rightUpperArm.rotateZ(.65*poids);
      rig.os.rightLowerArm.rotateZ(1.48*poids);
      rig.os.head.rotateY(.58*poids);
    }
    partenaire.ajusterSac(temps,allure);
    colis.actualiser({...etat,t});
    // Au ralenti, cheveux et bretelle suivent le temps de la prise.
    // Lors d’une reprise, le curseur retrouve exactement la même expression.
    partenaire.actualiser(expressions,allure,
      regarde && camera.position.distanceToSquared(cible) < 14 ? camera.position : null,
      phase === "fin" ? .62 + .28*Math.sin(t*2) : regarde || etat.montre ? .93 : .15);
    appuis();
    eclairer(cible);
    terrasses.animer(t);
    balisage?.(t,etat,cible,camera);
    jardins.animer(t);
    mer.animer(t,camera,etat.etape===3 ? 1 : 0,etat.postes===3);
    son.animer(dt,camera,cible,etat.glisse || etat.appui===false ? 0 : vitesse,distance,allure,rythme);
    montage.jouerBruits(rig,son.emettre,appui);
    aide.afficher(etat);
    if(!pret && !visite) {
      // Préparer la main et le timbre pendant le chargement, dans un seul
      // pixel aussitôt recouvert. Aucun temps de course ne se déroule ici.
      const masques=[];
      scene.traverse(o=>{
        if((o.isSprite || o===colis.main) && !o.visible) {
          masques.push(o);o.visible=true;
        }
      });
      balisage.preparer(true);
      rendu.setScissor(0,0,1,1);
      rendu.setScissorTest(true);
      rendu.render(scene, camera);
      rendu.setScissorTest(false);
      balisage.preparer(false);
      for(const o of masques)o.visible=false;
    }
    // En controle logiciel, seules les images sont espacees. Les gestes,
    // les collisions et le chronometre gardent toutes leurs mises a jour.
    if (!controle || t >= prochainDessin) {
      rendu.render(scene,camera);
      prochainDessin = t + 0.6;
    }
  }
  function frame(ms) {
    if (interrompu || ferme) return;
    const dt = dernier ? Math.max(0,Math.min(0.08,(ms-dernier)*0.001)) : 0;
    dernier = ms;
    try {
      dessiner(dt);
      if (!pret) {
        pret = true;
        avis.hidden = true;
        hote('pret');
      }
    } catch (erreur) {
      fermer(); echec(erreur); return;
    }
    if (!interrompu) image = requestAnimationFrame(frame);
  }
  function pause() {
    const arret = cache || menu || document.hidden;
    if (ferme || arret === interrompu) return;
    interrompu = arret; dernier = 0;
    partie.suspendre(arret);
    son.suspendre(arret);
    if (arret) cancelAnimationFrame(image);
    else image = requestAnimationFrame(frame);
  }
  function geste() {
    if (interrompu || ferme) return;
    son.activer();
    if (pret && !premierGeste) { premierGeste = true; hote('geste'); }
  }
  function fermer() {
    if (ferme) return;
    ferme = true;
    cancelAnimationFrame(image);
    ressources.abort();
    partie.detruire(); son.detruire(); aide.detruire(); banque.vider();
    rendu.dispose();
  }
  for (const nom of ['pointerdown','keydown','wheel'])
    window.addEventListener(nom,geste,{capture:true,passive:true,signal});
  addEventListener('ricochet-menu',e => { menu = Boolean(e.detail); pause(); },{signal});
  addEventListener('pagehide',e => { if (!e.persisted) fermer(); },{signal});
  document.addEventListener('visibilitychange',pause,{signal});
  window.__scene = {
    pause(oui) { cache = Boolean(oui); pause(); },
    recentrer() { partie.action('recentrer'); },
    nuit() {},
  };
  if (menu || document.hidden) pause();
  else image = requestAnimationFrame(frame);
}

lancer().catch(echec);
