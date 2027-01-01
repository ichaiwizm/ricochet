// Une séquence est indépendante du corps qui la joue, du décor et de l’horloge.
// Une ancre fixe le repère du clip entier, y compris les objets qui l’accompagnent.
import { Quaternion, Vector3 } from 'three';
import { accessoire, bassin, melanger, orientation, poser } from './index.js';

const haut = new Vector3(0, 1, 0);
const bornes = (t, a, b) => Math.min(b, Math.max(a, t));
const axe = angle => new Quaternion().setFromAxisAngle(haut, angle * Math.PI / 180);
const valide = (ok, texte) => {
  if (!ok) throw new Error('Séquence Ajian · ' + texte);
};
const secondes = (plan, t) => plan.de + bornes(t - plan.debut, 0, plan.fin - plan.debut);

function racine(plan, t, cible) {
  return bassin(plan.clip, secondes(plan, t), cible).applyQuaternion(plan.angle).add(plan.position);
}

function composer(liste, clips) {
  const segments = [];
  let fixe = false;
  for (const [i, fiche] of liste.entries()) {
    const avant = segments[i - 1];
    const clip = clips[i];
    const { id, de = 0, a = clip.duree, cap = 0, fondu = 0, origine } = fiche;
    valide([de, a, cap, fondu].every(Number.isFinite) && de >= 0 && a > de && a <= clip.duree,
      'Vérifier la durée de ' + id + '.');
    valide(fondu >= 0 && fondu < a - de &&
      (avant ? fondu < avant.fin - avant.debut - avant.fondu : fondu === 0),
      'Les fondus se chevauchent sur ' + id + '.');
    const debut = avant ? avant.fin - fondu : 0;
    const plan = { id, clip, de, a, debut, fin: debut + (a - de), cap, angle: axe(cap), position: new Vector3(), fondu };
    if (avant) {
      // Au milieu du fondu, aligner la trajectoire horizontale du bassin.
      // L’altitude reste celle de la surface. Les variations de hauteur du bassin sont conservées.
      const centre = debut + fondu / 2;
      const ecart = racine(avant, centre, new Vector3()).sub(racine(plan, centre, new Vector3()));
      ecart.y = avant.position.y;
      plan.position.copy(ecart);
    }
    if (origine !== undefined) {
      valide(Array.isArray(origine) && origine.length === 3 && origine.every(Number.isFinite),
        'Origine attendue en mètres pour ' + id + '.');
      // On peut fixer le franchissement à son obstacle sans avoir à calculer
      // le départ de toute la course d’élan qui vient avant.
      if (!fixe && avant) {
        const translation = new Vector3().fromArray(origine).sub(plan.position);
        for (const precedent of segments) precedent.position.add(translation);
      }
      fixe = true;
      plan.position.fromArray(origine);
    }
    segments.push(plan);
  }
  return segments;
}

// Les prises à l’échelle emploient des instants seuls. Les autres ont des
// couples [nom, seconde] ou un dictionnaire vide. Garder l’indice d’origine
// pour pouvoir associer un son ou un contact sans dépendre de la langue.
function marquer(segments) {
  const liste = [];
  segments.forEach((s, indice) => {
    if (!Array.isArray(s.clip.events)) return;
    s.clip.events.forEach((evenement, numero) => {
      const [nom, t] = Array.isArray(evenement) ? evenement : [null, evenement];
      if (!Number.isFinite(t) || t < s.de || t > s.a) return;
      const temps = bornes(s.debut + (t - s.de), s.debut, s.fin);
      liste.push(Object.freeze({ indice, id:s.id, numero, nom:typeof nom === 'string' ? nom : null, temps }));
    });
  });
  return Object.freeze(liste.sort((a,b) => a.temps - b.temps));
}

/** Charger un tableau de fiches { id, de?, a?, origine?:[x,y,z], cap?:degrés, fondu?:secondes }. */
export async function enchainer(banque, liste) {
  valide(Array.isArray(liste) && liste.length > 0 && liste.length <= 128, 'Il faut de 1 à 128 gestes.');
  for (const f of liste) {
    valide(f && typeof f.id === 'string' && Object.hasOwn(banque.fiches, f.id) &&
      Object.keys(f).every(k => ['id', 'de', 'a', 'origine', 'cap', 'fondu'].includes(k)),
      'Geste inconnu ou paramètre inattendu.');
  }
  const clips = await Promise.all(liste.map(f => banque.charger(f.id)));
  const segments = composer(liste, clips);
  const duree = segments.at(-1).fin;
  const p = new Vector3(), q = new Quaternion();
  const reperes = segments.map(s => Object.freeze({
    id:s.id, debut:s.debut, fin:s.fin, de:s.de, a:s.a, cap:s.cap,
    origine:Object.freeze(s.position.toArray()),
  }));
  const evenements = marquer(segments);
  function temps(t) {
    valide(Number.isFinite(t), 'Instant invalide.');
    return bornes(t, 0, duree);
  }
  function appliquer(rig, instant) {
    const t = temps(instant);
    let i = segments.length - 1;
    while (i > 0 && segments[i].debut > t) i--;
    const b = segments[i], tb = secondes(b, t);
    // Le placement du lieu se met sur un groupe parent, toujours libre de tourner et de se déplacer.
    const h = rig.os.hips;
    if (b.fondu > 0 && t < b.debut + b.fondu) {
      const a = segments[i-1], ta = secondes(a, t);
      const u = (t - b.debut) / b.fondu;
      const w = u*u*(3 - 2*u);
      melanger(rig, a.clip, ta, b.clip, tb, w);
      // Mélanger dans le même espace. Un virage n’entraîne pas le corps sur un arc autour de l’origine.
      racine(a, t, h.position).lerp(racine(b, t, p), w);
      orientation(a.clip, ta, h.quaternion).premultiply(a.angle);
      h.quaternion.slerp(orientation(b.clip, tb, q).premultiply(b.angle), w);
    } else {
      poser(rig, b.clip, tb);
      h.position.applyQuaternion(b.angle).add(b.position);
      h.quaternion.premultiply(b.angle);
    }
    return i;
  }
  // Support placé à côté de hips, sous rig.racine. Les objets appartiennent à leur prise.
  // C’est au scénario de gérer le moment du lâcher ou du passage à une autre main.
  function objet(indice, nom, instant, cible) {
    const s = segments[indice];
    if (!Number.isInteger(indice) || !s) return null;
    const support = accessoire(s.clip, nom, secondes(s, temps(instant)), cible);
    if (!support) return null;
    support.position.applyQuaternion(s.angle).add(s.position);
    support.quaternion.premultiply(s.angle);
    return support;
  }
  // Dériver la vitesse dans le temps de la prise, quel que soit le sens
  // de lecture. En arrêt sur image, la tenue garde son élan du même instant.
  const amont = new Vector3(), aval = new Vector3();
  function trajectoire(t,cible) {
    let i = segments.length-1;
    while (i > 0 && segments[i].debut > t) i--;
    const b = segments[i];
    if (b.fondu > 0 && t < b.debut+b.fondu) {
      const u = (t-b.debut)/b.fondu;
      return racine(segments[i-1], t,cible).lerp(racine(b,t,p),u*u*(3-2*u));
    }
    return racine(b,t,cible);
  }
  function allure(instant) {
    const t = temps(instant), a = Math.max(0,t-0.045), b = Math.min(duree,t+0.045);
    trajectoire(a,amont); trajectoire(b,aval);
    return Math.hypot(amont.x-aval.x,amont.z-aval.z)/(b-a);
  }
  return { duree, reperes:Object.freeze(reperes), evenements, appliquer, objet, allure };
}
