// Le paquet autonome transporte exactement les octets du dossier de la page.
// Les modules n'ont pas à connaître le protocole de livraison de leur ressource.
import { ouvrirBanque, selection } from './ajian/banque.js';

const depot = document.getElementById('donnees');
const contenu = depot && JSON.parse(depot.textContent);
depot?.remove();
export const autonome = Boolean(contenu);

export async function lireBloc(chemin, signal) {
  if (!/^(?:[a-z0-9_-]+\/)*[a-z0-9_-]+\.[a-z0-9]+$/i.test(chemin))
    throw new Error('Chemin inattendu dans les ressources locales.');
  if (contenu) {
    signal?.throwIfAborted?.();
    const texte = contenu.blocs[chemin];
    if (!texte) throw new Error('Une ressource du jeu est absente.');
    const brut = atob(texte);
    const cible = new Uint8Array(brut.length);
    for (let i=0; i<brut.length; ++i) cible[i] = brut.charCodeAt(i);
    return cible.buffer;
  }
  const reponse = await fetch(new URL(chemin, location.href), {signal, redirect:'error'});
  if (!reponse.ok) throw new Error('Une ressource du jeu est absente.');
  return reponse.arrayBuffer();
}

export function chargerPrises(signal) {
  if (!contenu) return ouvrirBanque('./prises/index.json', signal);
  return selection(contenu.index, f => lireBloc('prises/' + f, signal), signal);
}
