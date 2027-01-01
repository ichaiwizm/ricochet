import { tracer } from './plan.js';
import { finitions } from './matieres.js';
import { daller } from './dallage.js';
import { fermer } from './garde-corps.js';

// Les contacts et le décor immobile partagent les mêmes traits de coupe.
export function batirTerrasses(scene, emprises) {
  const plan = tracer(emprises);
  const lots = finitions();
  daller(lots,plan);
  fermer(lots,plan);
  lots.poser(scene);
  // Le marcheur contourne les murets. Pour l’œil qui tourne autour de
  // l’appui, ils fournissent une hauteur minimale sans remplacer le sol.
  function survol(x,z) {
    let y = plan.sol(x,z)+0.41;
    for (const m of plan.murets) {
      const dx = x-m.x, dz = z-m.z;
      const c = Math.cos(m.angle), s = Math.sin(m.angle);
      const marge = Math.max(Math.abs(dx*c-dz*s)-m.largeur/2,Math.abs(dx*s+dz*c)-m.profondeur/2);
      if (marge < 0.6) y = Math.max(y,m.y+0.20-1.6*Math.max(0,marge-0.09));
    }
    return y;
  }
  return { retour:plan.retour, vide:plan.vide, sol:plan.sol, bloque:plan.bloque, survol, animer(_t) {} };
}
