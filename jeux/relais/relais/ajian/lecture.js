// Les limites suivent celles du lecteur de prises exportées par Ajian Motion 6.5.
import { repos } from './repos.js';

const MAX_OCTETS = 32 * 1024 * 1024;
const decoder = new TextDecoder('utf-8', { fatal: true });
const objet = v => v !== null && typeof v === 'object' && !Array.isArray(v);
const borne = x => Number.isFinite(x) && Math.abs(x) < 1000;

function exiger(condition, message) {
  if (!condition) throw new Error('Ajian Motion · ' + message);
}

function verifierImages(n) {
  exiger(Number.isInteger(n) && n >= 2 && n <= 7500, 'Nombre d’images invalide.');
}

function verifierQuaternions(rotations, unite) {
  for (let i = 0; i < rotations.length; i += 4) {
    const norme = Math.hypot(rotations[i], rotations[i + 1], rotations[i + 2], rotations[i + 3]);
    exiger(Math.abs(norme / unite - 1) <= 0.011, 'Rotation invalide dans la prise.');
  }
}

// Les poses et les accessoires partagent cette représentation. Les accessoires
// ont chacun leur nombre d’images et la même durée totale que le corps.
function pisteJSON(lignes, articulations, echelles = null) {
  exiger(Array.isArray(lignes), 'Trajectoire manquante.');
  const images = lignes.length;
  verifierImages(images);
  const largeur = 4 * articulations;
  const positions = new Float32Array(3 * images);
  const rotations = new Float32Array(largeur * images);
  const tailles = echelles === null ? null : new Float32Array(3 * images);
  if (tailles) exiger(Array.isArray(echelles) && echelles.length === images, 'Échelles incomplètes.');
  for (let i = 0; i < images; i++) {
    const ligne = lignes[i];
    exiger(Array.isArray(ligne) && ligne.length === 3 + largeur && ligne.every(borne),
      'Pose incomplète ou valeur hors limites.');
    for (let j = 0; j < 3; j++) positions[i * 3 + j] = ligne[j];
    for (let j = 0; j < largeur; j++) rotations[i * largeur + j] = ligne[j + 3];
    if (tailles) {
      const v = echelles[i];
      exiger(Array.isArray(v) && v.length === 3 && v.every(borne), 'Échelle invalide.');
      tailles.set(v, 3 * i);
    }
  }
  verifierQuaternions(rotations, 1);
  return { images, positions, rotations, tailles };
}

function prise(meta, corps, accessoires) {
  exiger(objet(meta) && !('grid' in meta) && Number.isFinite(meta.duration)
    && meta.duration > 0 && meta.duration <= 120, 'Durée invalide ou poses clés non reconstruites.');
  return {
    ...corps, duree: meta.duration, accessoires,
    preset: meta.preset, controller: meta.controller, settings: meta.settings,
    events: meta.events ?? [], stride: meta.stride, kitchen: meta.kitchen,
  };
}

function ajouter(accessoires, nom, forme, piste) {
  exiger(typeof nom === 'string' && nom.length > 0 && !(nom in accessoires) && objet(forme),
    'Nom ou description d’accessoire invalide.');
  const { shape, parameter, parts, grid } = forme;
  accessoires[nom] = { ...piste, shape, parameter, parts, grid };
}

function depuisJSON(doc) {
  exiger(objet(doc) && objet(doc.props ?? {}), 'Prise ou liste d’accessoires invalide.');
  const corps = pisteJSON(doc.poses, repos.length);
  const accessoires = Object.create(null);
  for (const [nom, forme] of Object.entries(doc.props ?? {})) {
    exiger(objet(forme), 'Description d’accessoire invalide.');
    ajouter(accessoires, nom, forme, pisteJSON(forme.xyz_xyzw, 1, forme.scale));
  }
  return prise(doc, corps, accessoires);
}

// AJM1 est écrit par outils/ajian/convertir/prise.py. Les deux plateformes
// lisent les tableaux petit-boutistes directement dans le bloc, sans copie.
function depuisBloc(bloc) {
  const entete = new DataView(bloc);
  exiger(bloc.byteLength >= 16 && entete.getUint32(8, true) === repos.length, 'Squelette incompatible.');
  const fin = bloc.byteLength - entete.getUint32(12, true);
  exiger(fin >= 16 && fin % 4 === 0, 'Taille du bloc invalide.');
  const meta = JSON.parse(decoder.decode(new Uint8Array(bloc, fin)));
  exiger(objet(meta) && Array.isArray(meta.props), 'Données de prise invalides.');
  let curseur = 16;

  function lireTableau(Type, nombre) {
    const suite = curseur + Type.BYTES_PER_ELEMENT * nombre;
    exiger(suite <= fin, 'Prise tronquée.');
    const vue = new Type(bloc, curseur, nombre);
    curseur = suite;
    return vue;
  }

  function piste(images, articulations, echelles) {
    verifierImages(images);
    const positions = lireTableau(Float32Array, 3 * images);
    const rotations = lireTableau(Int16Array, 4 * articulations * images);
    const tailles = echelles ? lireTableau(Float32Array, 3 * images) : null;
    exiger(positions.every(borne) && (!tailles || tailles.every(borne)), 'Position ou échelle invalide.');
    verifierQuaternions(rotations, 32767);
    return { images, positions, rotations, tailles };
  }

  const corps = piste(entete.getUint32(4, true), repos.length, false);
  const accessoires = Object.create(null);
  for (const item of meta.props) {
    exiger(Array.isArray(item) && item.length === 4 && typeof item[2] === 'boolean',
      'Piste d’accessoire invalide.');
    const [nom, images, echelles, forme] = item;
    ajouter(accessoires, nom, forme, piste(images, 1, echelles));
  }
  exiger(curseur === fin, 'Données supplémentaires dans la prise.');
  return prise(meta, corps, accessoires);
}

/** Accepte le JSON d’Ajian déjà décodé ou les octets du fichier JSON ou AJM1. */
export function lire(source) {
  if (!(source instanceof ArrayBuffer)) return depuisJSON(source);
  exiger(source.byteLength <= MAX_OCTETS, 'Le fichier dépasse 32 Mio.');
  if (source.byteLength >= 4 && new DataView(source).getUint32(0) === 0x414a4d31) {
    return depuisBloc(source);
  }
  return depuisJSON(JSON.parse(decoder.decode(source)));
}

export async function charger(url, signal) {
  const reponse = await fetch(url, { signal });
  exiger(reponse.ok, 'Impossible de charger ' + url + ' (' + reponse.status + ').');
  exiger(Number(reponse.headers.get('Content-Length')) <= MAX_OCTETS, 'Le fichier dépasse 32 Mio.');
  return lire(await reponse.arrayBuffer());
}
