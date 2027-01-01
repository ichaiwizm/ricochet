// Ce fichier seul connaît les points du lieu. Le vent et la mer viennent de
// l’image. La même horloge en secondes réelles sert les trois programmes.
import { NIVEAU, OISEAUX, HOULE, phaseHoule } from '../large/houle.js';
import { rafale } from '../jardins/vent.js';
import { hasard } from './matieres.js';

const QUAI = [-13, 7, 27, 47].map(z => ({ x: -19, y: NIVEAU, z }));
const BRANCHES = [
  { x: 3.65, y: 1.9, z: -11.8 },
  { x: -3.76, y: 1.55, z: 3.8 },
  { x: 3.7, y: 1.65, z: 28 },
];
const TOILES = [
  { x: 0, y: 2.95, z: -8.8 },
  { x: 0, y: 4.55, z: 19 },
  { x: 0, y: 2.95, z: 48 },
];

export function rivage(espace, matieres) {
  const bas = matieres.souffle('eau');
  const ecume = matieres.souffle('ecume');
  const feuille = matieres.souffle('feuillage');
  const toile = matieres.souffle('toile');
  const r = hasard(0x7471690);
  const fond = (son, p, taille, portee, suivre = false) =>
    espace.continu(son, p, taille, portee, 0.9 + r()*0.2, r(), suivre);
  const quai = QUAI.map(p => ({
    p, roulement: fond(bas, p, 6, 53), remous: fond(ecume, p, 6, 44),
  }));
  const arbres = BRANCHES.map(p => ({ p, balancer: fond(feuille, p, 1.6, 16) }));
  const fanions = TOILES.map(p => ({ p, battre: fond(toile, p, 1.7, 12) }));
  // Le blouson frôle la sangle pendant que la partenaire se déplace.
  const tissu = fond(matieres.souffle('vetement'), { x:0, y:0, z:0 }, 1, 13, true);
  let prochainCri = 4.8 + 4*r(), groupe = 0, variante = 0, prochain = 0;

  return function avancer(t, position, vitesse, rythme, audible) {
    // Les gains sont lissés par le moteur audio entre les mises à jour.
    if (t < prochain) return;
    prochain = t + 1/30;
    for (const { p, roulement, remous } of quai) {
      const origine = t - espace.retard(p);
      const arrivee = Math.sin(phaseHoule(p.x, p.z, origine));
      const clapot = Math.sin(phaseHoule(p.x, p.z, origine, HOULE[1]));
      const crete = Math.max(0, 0.69*arrivee + 0.31*clapot);
      const retrait = Math.max(0, Math.sin(phaseHoule(p.x, p.z, origine - 0.34)));
      roulement(0.048 + 0.046 * crete);
      remous(0.009 + 0.054 * retrait * (0.65 + 0.35*clapot));
    }
    for (const { p, balancer } of arbres) {
      const vent = rafale(t - espace.retard(p), p.x, p.z);
      balancer(0.004 + 0.047 * vent*vent);
    }
    for (const { p, battre } of fanions) {
      const vent = Math.max(0, (rafale(t - espace.retard(p), p.x, p.z) - 0.48) / 0.52);
      battre(0.056 * vent*vent);
    }
    if (position) tissu(rythme > 0 ? 0.046 * Math.min(1, vitesse/5) : 0, position);
    else tissu(0);
    if (t >= prochainCri) {
      // Un groupe répond depuis un autre point. Des intervalles entiers
      // restent libres pour les bruits de pas et la manipulation en main.
      const oiseaux = OISEAUX[groupe];
      groupe = (groupe + 1) % OISEAUX.length;
      variante = (variante + 1 + Math.floor(r()*3)) % 4;
      prochainCri = t + 11 + 16*r();
      if (audible) espace.jouer(matieres.geste('goeland', variante), oiseaux, 0.59,
        { rayon: 3.5, portee: 76 });
    }
  };
}
