/* Un défi à relever tient en entier dans son lien : le défi, la ville et le score à battre. Aucun compte, aucun serveur.
   Le lien vient d'un inconnu. Il ne peut donc rien dire d'autre qu'un défi de la liste et deux nombres bornés, et rien de ce qu'il contient ne s'affiche tel quel. */
export const ADRESSE = 'https://ichaiwizm.github.io/ricochet/catastrophes/catastrophes.html';
export const SCORE_MAX = 99995, VILLE_MAX = 9999;
const CLES = ['defi', 'ville', 'score'];
const entier = (x, max) => /^[1-9]\d{0,4}$/.test(x) && +x <= max ? +x : null;

/** L'adresse à envoyer. page : celle du jeu si elle est en ligne, l'adresse publique sinon. */
export function ecrire({ id, ville = 1, score }, langue, page = ADRESSE) {
  const u = new URL(page);
  u.search = new URLSearchParams({ defi: id, ville: String(ville), score: String(Math.min(score, SCORE_MAX)), lang: langue === 'fr' ? 'fr' : 'en' });
  u.hash = ''; return u.href;
}

/** Lit un lien. null : ce n'est pas un défi. { refus: true } : c'en est un, mais il est abîmé. Sinon { id, ville, score }. */
export function lire(recherche, ids) {
  const q = new URLSearchParams(recherche.length > 400 ? '?defi=' : recherche); if (!q.has('defi')) return null;
  const [id, ville, score] = CLES.map(c => q.getAll(c).length === 1 ? q.get(c) : ''), v = entier(ville, VILLE_MAX), s = entier(score, SCORE_MAX);
  return ids.includes(id) && v && s && s % 5 === 0 ? { id, ville: v, score: s } : { refus: true };
}

/** Hors du site (dans l'application ou depuis les sources), le lien mène à la version en ligne. */
export const page = lieu => lieu.protocol === 'https:' && /(^|\/)catastrophes\.html$/.test(lieu.pathname) ? lieu.origin + lieu.pathname : ADRESSE;

/** Envoie par le partage du système sur un téléphone, sinon copie. Rend 'envoye', 'copie', 'annule' ou 'refus'. */
export async function envoyer(texte, adresse) {
  if (matchMedia('(pointer:coarse)').matches && navigator.share) {
    try { await navigator.share({ text: texte, url: adresse }); return 'envoye'; } catch (e) { if (e.name === 'AbortError') return 'annule'; }
  }
  try { await navigator.clipboard.writeText(`${texte} ${adresse}`); return 'copie'; } catch { return 'refus'; }
}
