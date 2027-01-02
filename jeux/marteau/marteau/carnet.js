// Le carnet du menuisier : six commandes, chacune se juge sur ce que la matière a vraiment subi.
const EN = window.ricochetEntrees.anglais, d = (f, e) => EN ? e : f;
export const ENFONCE = 2, TORD = 3, CASSE = 5, ARRACHE = 6, CHOC = 0; const BRIQUE = 4, VERRE = 5, FER = 6, BOIS = .028;
const clous = new Set([7, 8, 9, 10, 26, 27]);
export const COMMANDES = [
  { titre: d("Enfonce le clou à ras du bois", "Drive the nail flush"), detail: d("Il est déjà amorcé dans la planche. Lève haut pour frapper fort, vise la tête.", "It is already started in the board. Raise high to hit hard, aim for the head."), vise: 7, par: 10,
    suivre(s) { let p = 0; for (const c of clous) { const y = (c === 7 || s.fond.get(c) > .004) && s.place(c); if (y && y[1] > BOIS - .002) p = Math.max(p, 1 - Math.max(0, y[1] - BOIS - .0045) / .0416); } return p; } },
  { titre: d("Plante un clou neuf", "Start a new nail"), detail: d("Lâche le marteau, prends un clou, clique sur la planche : il tient debout. Reprends le marteau.", "Drop the hammer, pick up a nail, click on the board: it stands. Take the hammer again."), vise: 8, par: 4,
    suivre(s) { let p = 0; for (const c of clous) if (c !== 7) p = Math.max(p, (s.fond.get(c) || 0) / .012); return p; } },
  { titre: d("Arrache un clou", "Pull a nail out"), detail: d("Retourne le marteau : la griffe passe sous la tête. Maintiens pour faire levier, recommence.", "Turn the hammer: the claw slips under the head. Hold to lever, then again."), vise: 8, par: 2, griffe: true,
    suivre(s) { return s.sorti ? 1 : s.arrache; } },
  { titre: d("Aplatis la boîte", "Flatten the tin"), detail: d("Du fer-blanc : il plie, il ne casse pas. Frappe au milieu du couvercle.", "Tinplate: it folds, it does not break. Strike the middle."), vise: 19, par: 3,
    suivre(s) { return s.tole / 7; } },
  { titre: d("Casse la brique", "Break the brick"), detail: d("De grands coups au milieu : elle s’écaille, puis elle se fend en deux.", "Big blows in the middle: it chips, then it splits in two."), vise: 13, par: 3,
    suivre(s) { return s.taille(13) < .11 ? 1 : Math.min(.9, s.brique * .35); } },
  { titre: d("Et le bocal", "And the jar"), detail: d("Il n’y a rien dedans. Personne ne regarde.", "It is empty. Nobody is watching."), vise: 14, par: 1,
    suivre(s) { return s.verre; } },
];
export class Carnet {
  constructor() { this.rang = 0; this.notes = []; this.zero(); this.debut = 0; }
  /// Ce qui est déjà plié ou cassé le reste d'une commande à l'autre : rien ne peut manquer plus tard.
  zero() { const a = this.s || {}; this.s = { fond: a.fond || new Map, arrache: 0, sorti: false, tole: a.tole || 0, brique: a.brique || 0, verre: a.verre || 0, place: () => null, taille: () => 1 }; this.coups = 0; this.part = 0; }
  get ici() { return COMMANDES[this.rang]; }
  coup() { ++this.coups; }
  /// Rend vrai à l'instant où la commande est remplie.
  lire(faits, place, taille) {
    const s = this.s; s.place = place; s.taille = taille;
    for (let i = 0; i < faits.length; i += 13) {
      const g = faits[i], b = faits[i + 6], pb = faits[i + 8], e = faits[i + 10], p = faits[i + 12];
      if (g === ENFONCE) s.fond.set(pb, p); if (g === ARRACHE) { const d0 = s.fond.get(pb) || p; if (!s.d0 || s.qui !== pb) { s.d0 = Math.max(d0, p); s.qui = pb; } s.arrache = Math.max(s.arrache, .98 * (1 - p / s.d0)); s.fond.set(pb, p); if (p < .0015) s.sorti = true; }
      if (b === FER && (g === TORD || g === CHOC && e > .5)) s.tole += g === TORD ? e : e / 3; if (g === CASSE && b === BRIQUE) ++s.brique; if (g === CASSE && b === VERRE) ++s.verre;
    }
    if (!this.ici) return false; this.part = Math.min(1, Math.max(0, this.ici.suivre(s)));
    if (this.part < 1) return false; const n = Math.max(1, this.coups), par = this.ici.par; this.notes.push({ titre: this.ici.titre, coups: n, etoiles: n <= par ? 3 : n <= par * 1.7 ? 2 : 1 }); ++this.rang; this.zero(); return true;
  }
}
