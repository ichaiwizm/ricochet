/* Tous les genres d'immeubles de la ville, par leur nom. La ville ne connaît que ce fichier. */
import { construire as tour } from './tours.js';
import { construire as rue } from './rue.js';
import { construire as maison } from './maisons.js';
import * as publics from './public.js';
import * as port from './port.js';

export const GENRES = { tour, rue, maison, public: publics.construire, port: port.construire };
/** Variantes nommées et place au sol [largeur, profondeur] des bâtiments publics et du port. */
export const VARIANTES = { public: Object.keys(publics.VARIANTES), port: Object.keys(port.VARIANTES) };
export const EMPRISES = { public: publics.EMPRISES, port: port.EMPRISES };

/** construireImmeuble('public', { graine: 3, variante: 'phare' }) → Plan */
export function construireImmeuble(genre, options = {}) {
  if (!GENRES[genre]) throw new Error(`genre d'immeuble inconnu : ${genre} (${Object.keys(GENRES).join(', ')})`);
  return GENRES[genre](options);
}
