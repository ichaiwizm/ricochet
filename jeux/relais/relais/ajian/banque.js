// Les intitulés et les références d’origine sont des données. Seul l’identifiant
// du geste peut désigner un fichier, toujours dans le dossier de l’index.
import { lire } from './lecture.js';

const objet = v => v !== null && typeof v === 'object' && !Array.isArray(v);
const texte = v => typeof v === 'string' && v.trim().length > 0;
const empreinte = v => typeof v === 'string' && /^[a-f0-9]{64}$/.test(v);

function exiger(condition, message) {
  if (!condition) throw new Error('Banque Ajian · ' + message);
}

function catalogue(index) {
  exiger(objet(index) && index.version === 1 && index.source === 'Ajian Motion 6.5.0'
    && index.squelette === 'ajian-51', 'Version ou squelette non pris en charge.');
  exiger(objet(index.prises) && Object.keys(index.prises).length, 'Sélection vide ou illisible.');
  const fiches = Object.create(null);
  for (const [id, fiche] of Object.entries(index.prises)) {
    exiger(/^[a-z0-9][a-z0-9_-]*$/.test(id) && objet(fiche) && fiche.fichier === id + '.ajm',
      'Identifiant ou fichier de mouvement invalide.');
    exiger(texte(fiche.nom) && texte(fiche.reference)
      && ['prise', 'exemple', 'scene', 'route'].includes(fiche.origine)
      && empreinte(fiche.sha256) && empreinte(fiche.sourceSha256),
      'Provenance incomplète pour ' + id + '.');
    exiger(Number.isInteger(fiche.images) && fiche.images >= 2 && fiche.images <= 7500
      && Number.isFinite(fiche.secondes) && fiche.secondes > 0 && fiche.secondes <= 120,
      'Nombre d’images ou durée invalide pour ' + id + '.');
    exiger(Array.isArray(fiche.objets) && fiche.objets.every(texte)
      && new Set(fiche.objets).size === fiche.objets.length, 'Accessoires invalides pour ' + id + '.');
    fiches[id] = Object.freeze({ ...fiche, id, objets: Object.freeze(fiche.objets) });
  }
  return Object.freeze(fiches);
}

async function recuperer(url, signal, limite) {
  const reponse = await fetch(url.href, { signal, redirect: 'error' });
  exiger(reponse.ok && !reponse.redirected, 'Fichier local absent ou déplacé, ' + url.pathname);
  exiger(Number(reponse.headers.get('Content-Length')) <= limite, 'Fichier trop volumineux.');
  const bloc = await reponse.arrayBuffer();
  exiger(bloc.byteLength <= limite, 'Fichier trop volumineux.');
  return bloc;
}

async function mouvement(obtenir, fiche, signal) {
  const bloc = await obtenir(fiche.fichier);
  exiger(bloc instanceof ArrayBuffer && bloc.byteLength <= 32 * 1024 * 1024, 'Taille de prise invalide.');
  const erreur = 'Le mouvement ' + fiche.id + ' ne correspond pas à sa fiche.';
  const entete = new DataView(bloc);
  exiger(bloc.byteLength >= 16 && entete.getUint32(0) === 0x414a4d31
    && entete.getUint32(4, true) === fiche.images && entete.getUint32(8, true) === 51, erreur);
  if (globalThis.crypto?.subtle) {
    const somme = await crypto.subtle.digest('SHA-256', bloc);
    const hex = Array.from(new Uint8Array(somme), n => n.toString(16).padStart(2, '0')).join('');
    exiger(hex === fiche.sha256, erreur);
  }
  signal?.throwIfAborted?.();
  const clip = lire(bloc);
  exiger(clip.duree === fiche.secondes && clip.images === fiche.images
    && Object.keys(clip.accessoires).length === fiche.objets.length
    && fiche.objets.every(nom => nom in clip.accessoires), erreur);
  return clip;
}

/** Lit l’index seul. Chaque identifiant partage ensuite une promesse de lecture. */
export async function ouvrirBanque(url, signal) {
  const page = new URL(globalThis.location?.href ?? new URL('../', import.meta.url));
  const index = new URL(url, page);
  // Une origine opaque comme ricochet:// donne « null » pour URL.origin.
  // Comparer séparément le protocole et l’hôte évite de confondre deux pages.
  exiger(index.protocol === page.protocol && index.host === page.host
    && !index.username && !index.password && !index.search && !index.hash
    && index.pathname.startsWith(new URL('.', page).pathname)
    && index.pathname.endsWith('/index.json') && !index.pathname.includes('%'),
    'L’index doit appartenir au dossier local de la page.');
  const octets = await recuperer(index, signal, 2 * 1024 * 1024);
  const document = JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(octets));
  return selection(document, f => recuperer(new URL(f, index), signal, 32 * 1024 * 1024), signal);
}

// Un fichier de jeu autonome peut fournir les mêmes octets sans charger d’URL.
// Le manifeste est contrôlé à l’entrée, chaque prise au moment de la lire.
export function selection(document, obtenir, signal) {
  const fiches = catalogue(document);
  const cache = new Map();

  function charger(id) {
    if (typeof id !== 'string' || !(id in fiches)) {
      return Promise.reject(new Error('Banque Ajian · Mouvement inconnu.'));
    }
    if (signal?.aborted) return Promise.reject(signal.reason ?? new DOMException('Lecture annulée.', 'AbortError'));
    if (cache.has(id)) return cache.get(id);
    const lecture = mouvement(obtenir, fiches[id], signal).catch(erreur => {
      // Un geste relâché puis redemandé peut déjà avoir une nouvelle promesse.
      if (cache.get(id) === lecture) cache.delete(id);
      throw erreur;
    });
    cache.set(id, lecture);
    return lecture;
  }

  return { fiches, charger, liberer: id => cache.delete(id), vider: () => cache.clear() };
}
