/* Les matières du son : les prises, rangées par geste, et comment les jouer sans qu'on les reconnaisse.
   Une famille est un seul fichier où les variantes se suivent ; `prises.js` dit où chacune commence. */
import { PRISES } from './prises.js';
import { hasard } from '../socle/commun.js';

const fichiers = new Map();   // chemin → octets, lus dès que le module est demandé, sans attendre le premier geste
const lire = async f => { const r = await fetch(new URL(`./prises/${f}`, import.meta.url)); if (!r.ok) throw new Error(`prise absente : ${f}`); return r.arrayBuffer(); };

export function matieres(graine = 'son') {
  const r = hasard(graine), sons = {}, sacs = {};
  for (const f of Object.keys(PRISES)) if (!fichiers.has(f)) { const p = lire(`${f}.wav`); p.catch(() => {}); fichiers.set(f, p); }
  /** Décode tout. Une prise absente se tait seule, les autres jouent. */
  async function preparer(ctx) {
    await Promise.all(Object.entries(PRISES).map(async ([f, v]) => {
      try { const octets = await fichiers.get(f), b = await ctx.decodeAudioData(octets.slice(0)); sons[f] = { b, v }; sacs[f] = { l: v.map((_, i) => i), reste: 0, dernier: -1 }; } catch (e) { console.error('son :', f, e?.message ?? e); }
    }));
  }
  /** Tirage sans remise : toutes les variantes passent avant qu'une revienne, jamais deux fois de suite la même. */
  function tirer(f) {
    const s = sacs[f]; if (!s) return null;
    if (!s.reste) s.reste = s.l.length;
    let k = Math.floor(r() * s.reste); if (s.l[k] === s.dernier && s.reste > 1) k = (k + 1) % s.reste;
    const i = s.l[k]; s.reste--; s.l[k] = s.l[s.reste]; s.l[s.reste] = i; s.dernier = i;
    return sons[f].v[i];
  }
  return { r, sons, preparer, tirer };
}
