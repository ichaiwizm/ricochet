import { espace } from './espace.js';
import { matieres } from './matieres.js';
import { rivage } from './rivage.js';

const borne = (x, a, b) => Math.min(b, Math.max(a, x));
const point = p => p && Number.isFinite(p.x) && Number.isFinite(p.y) && Number.isFinite(p.z);
const gestes = new Map([
  ['prendre', 1.15], ['rendre', 1.05], ['signe', 1.05], ['appui', 1.22],
  ['reception', 1.13], ['glisse', .93], ['sceau', .86], ['saut', 1.01], ['fin', 0.95],
]);

// Une occurrence se reconnaît à sa place ou au pas du joueur. Les tirages de
// l’ambiance ne changent pas la nature d’un impact lorsqu’on revoit le geste.
function couleur(position) {
  const x = Math.round(position.x * 13), y = Math.round(position.y * 13);
  const z = Math.round(position.z * 13);
  return Math.abs(x * 13 + y * 17 + z * 7);
}

export function sonoriser() {
  let ctx, oreille, banque, ambiance;
  let ferme = false, pause = false, coupe = false;
  let t = 0, partenaire = null, vitesse = 0;
  let distance = 0, phase = 0.53, numero = 0, repos = 0;
  let cameraCourante = null;

  function activer() {
    // Appelé dans le geste véritable. Un poste privé de sortie audio doit
    // pouvoir continuer sa partie sans charger de ressources de remplacement.
    if (ferme || pause) return;
    if (!ctx) {
      const Contexte = globalThis.AudioContext || globalThis.webkitAudioContext;
      if (!Contexte) return;
      try {
        ctx = new Contexte({ latencyHint: 'interactive' });
        oreille = espace(ctx);
        banque = matieres(ctx);
        ambiance = rivage(oreille, banque);
        if (cameraCourante) oreille.ecouter(cameraCourante);
        oreille.volume(!coupe);
      } catch (erreur) {
        ctx?.close().catch(() => {});
        ctx = oreille = banque = ambiance = null;
        console.warn('Création de la sortie audio interrompue.', erreur);
        return;
      }
    }
    if (ctx.state !== 'running') ctx.resume().catch(() => {});
  }

  function suspendre(oui) {
    if (ferme || pause === Boolean(oui)) return;
    pause = Boolean(oui);
    if (!ctx) return;
    // Le contexte fige aussi les transitoires déjà en vol. Si le menu
    // se referme avant la suspension effective, demander quand même la reprise.
    if (pause) ctx.suspend().catch(() => {});
    else ctx.resume().catch(() => {});
  }

  function muet(oui) {
    coupe = Boolean(oui);
    if (!ferme && oreille) oreille.volume(!coupe);
  }

  function jouer(nom, p, gain, suivre, indice) {
    if (!oreille || pause || coupe || ferme || !point(p)) return;
    // Dans chaque série de cinq appuis, décaler le premier timbre et changer
    // la permutation. Un retour à un pas garde la variante de sa prise.
    const choix = Number.isSafeInteger(indice) && indice >= 0 ? indice : couleur(p);
    const serie = Math.floor(choix / 5);
    const variante = (serie + (choix % 5) * (serie % 2 ? 3 : 2)) % 5;
    const niveau = gain * (0.90 + (choix * 7 % 11)*0.02);
    const hauteur = 0.978 + (choix * 5 % 9)*0.0055;
    oreille.jouer(banque.geste(nom, variante), p, niveau, { vitesse: hauteur, suivre });
  }

  function emettre(nom, position = partenaire, indice) {
    // La partenaire ne déclenche jamais ses pas à partir d’une horloge ou de
    // sa vitesse. Chacun provient d’un appui du pied dans la prise Ajian.
    if (nom === 'pas') {
      const force = 0.66 + 0.48 * borne(vitesse / 4.2, 0, 1);
      jouer(vitesse >= 2.5 ? 'course' : 'marche', position, force, true, indice);
    } else if (gestes.has(nom)) {
      jouer(nom, position, gestes.get(nom), nom !== 'prendre' && nom !== 'rendre', indice);
    }
  }

  function marcher(dt, camera, v, trajet) {
    const avance = trajet - distance;
    distance = trajet;
    // Une remise en place ne représente pas des pas à rattraper.
    if (avance < 0 || avance > 0.8) {
      phase = 0.53;
      numero = repos = 0;
      return;
    }
    if (avance < 0.00001 || v < 0.08) {
      repos += dt;
      if (repos > 0.35) phase = 0.53;
      return;
    }
    repos = 0;
    const course = borne((v - 1.65) / 3.2, 0, 1);
    phase += avance / (0.71 + 0.65 * course);
    if (phase < 1) return;
    phase %= 1;
    const m = camera.matrixWorld.elements, cote = numero % 2 ? 0.106 : -0.106;
    const pied = { x: m[12] + cote*m[0], y: m[13] - 1.53, z: m[14] + cote*m[2] };
    const force = (0.52 + 0.23 * course) * borne(v/1.35, 0.34, 1);
    jouer(course > 0.36 ? 'course' : 'marche', pied, force, false, 13 + numero++);
  }

  function animer(dt, camera, positionPartenaire, vitesseJoueur, distanceJoueur, vitessePartenaire, rythme) {
    if (ferme || pause || !camera || !Number.isFinite(dt) || dt < 0) return;
    t += dt;
    cameraCourante = camera;
    partenaire = point(positionPartenaire) ? positionPartenaire : null;
    vitesse = Number.isFinite(vitessePartenaire) ? Math.abs(vitessePartenaire) : 0;
    if (oreille) {
      oreille.ecouter(camera);
      if (Number.isFinite(rythme) && rythme > 0) oreille.rythme(borne(rythme, 0.125, 2));
      ambiance(t, partenaire, vitesse, rythme, !coupe);
    }
    if (Number.isFinite(distanceJoueur) && Number.isFinite(vitesseJoueur))
      marcher(dt, camera, vitesseJoueur, distanceJoueur);
  }

  function detruire() {
    if (ferme) return;
    ferme = true;
    oreille?.fermer();
    ctx?.close().catch(() => {});
    ctx = oreille = banque = ambiance = partenaire = cameraCourante = null;
  }

  return { activer, suspendre, muet, animer, emettre, detruire };
}
