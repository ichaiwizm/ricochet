// Squelette portable Ajian Motion 6.5. Le lieu place racine librement.
// Toutes les positions de la prise s’expriment dans ce repère, en mètres.
import * as THREE from 'three';
import { repos } from './repos.js';
export { lire, charger } from './lecture.js';

export function squelette() {
  const racine = new THREE.Group();
  const os = Object.create(null);
  const articulations = [];
  for (const [nom, parent, x, y, z] of repos) {
    const articulation = new THREE.Bone();
    articulation.name = nom;
    articulation.position.set(x, y, z);
    if (parent < 0) {
      racine.add(articulation);
    } else {
      const [, , px, py, pz] = repos[parent];
      articulation.position.set(x - px, y - py, z - pz);
      articulations[parent].add(articulation);
    }
    os[nom] = articulation;
    articulations.push(articulation);
  }
  // Les matrices inverses doivent correspondre à la pose en A, avant la
  // première animation et avant toute translation du personnage dans le lieu.
  racine.updateMatrixWorld(true);
  return { racine, os, squelette: new THREE.Skeleton(articulations) };
}

// La dernière image est à la fin exacte de la prise, sans retour au début.
// Aucun état de lecture ne dépend du sens ou de la vitesse de défilement.
function instant(clip, temps, piste = clip) {
  if (!Number.isFinite(temps)) throw new TypeError('Ajian Motion · Temps invalide.');
  return THREE.MathUtils.clamp(temps / clip.duree, 0, 1) * (piste.images - 1);
}

function vecteur(tableau, t, cible) {
  const a = 3 * Math.floor(t), b = 3 * Math.ceil(t);
  const v = t - Math.floor(t), u = 1 - v;
  return cible.set(
    tableau[a] * u + tableau[b] * v,
    tableau[a + 1] * u + tableau[b + 1] * v,
    tableau[a + 2] * u + tableau[b + 2] * v,
  );
}

// Un quaternion AJM1 a quatre entiers signés de norme 32767, celui du JSON
// quatre flottants de norme 1. La normalisation donne le même repère et le
// slerp de Three choisit le chemin court, même quand les signes sont opposés.
const debut = new THREE.Quaternion(), fin = new THREE.Quaternion();
function rotation(piste, t, articulation, nombre) {
  const i = Math.floor(t), a = (i * nombre + articulation) * 4;
  debut.fromArray(piste.rotations, a).normalize();
  if (t === i) return debut;
  fin.fromArray(piste.rotations, a + 4 * nombre).normalize();
  return debut.slerp(fin, t - i);
}

export function bassin(clip, temps, cible = new THREE.Vector3()) {
  return vecteur(clip.positions, instant(clip, temps), cible);
}

export function orientation(clip, temps, cible = new THREE.Quaternion()) {
  return cible.copy(rotation(clip, instant(clip, temps), 0, repos.length));
}

/** Écrit la pose du support de l’objet, dans le même repère que le bassin. */
export function accessoire(clip, nom, temps, cible = new THREE.Group()) {
  const piste = clip.accessoires[nom];
  if (!piste) return null;
  const t = instant(clip, temps, piste);
  vecteur(piste.positions, t, cible.position);
  cible.quaternion.copy(rotation(piste, t, 0, 1));
  // Dans Ajian 6.5, l’échelle de l’accessoire indique sa visibilité.
  if (piste.tailles) cible.visible = vecteur(piste.tailles, t, temporaire).x >= 0.5;
  else cible.visible = true;
  return cible;
}

export function poser(rig, clip, temps) {
  const t = instant(clip, temps);
  const os = rig.squelette.bones;
  vecteur(clip.positions, t, os[0].position);
  for (let i = 0; i < repos.length; i++) {
    os[i].quaternion.copy(rotation(clip, t, i, repos.length));
  }
  return rig;
}

const temporaire = new THREE.Vector3(), aFondre = new THREE.Quaternion();

/** Mélange les deux poses locales, bassin compris. Le jeu aligne leurs racines. */
export function melanger(rig, clipA, tA, clipB, tB, poidsB) {
  if (!Number.isFinite(poidsB)) throw new TypeError('Ajian Motion · Poids de transition invalide.');
  if (poidsB <= 0) return poser(rig, clipA, tA);
  if (poidsB >= 1) return poser(rig, clipB, tB);
  const a = instant(clipA, tA), b = instant(clipB, tB);
  const os = rig.squelette.bones;
  vecteur(clipA.positions, a, os[0].position).lerp(vecteur(clipB.positions, b, temporaire), poidsB);
  for (let i = 0; i < repos.length; i++) {
    aFondre.copy(rotation(clipA, a, i, repos.length));
    os[i].quaternion.copy(aFondre.slerp(rotation(clipB, b, i, repos.length), poidsB));
  }
  return rig;
}
