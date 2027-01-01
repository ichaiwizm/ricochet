import { ouvrirLeCiel } from './ciel.js';
import { tracerLesCaps } from './caps.js';
import { allumerLePhare } from './phare.js';
import { deplierLaMer } from './mer.js';
import { suivreLesGoelands, tracerLesVoiliers } from './navigation.js';

export function ouvrirLeLarge(scene) {
  const ciel = ouvrirLeCiel(scene);
  tracerLesCaps(scene);
  const lentille = allumerLePhare(scene);
  const bateaux = tracerLesVoiliers(scene);
  const mer = deplierLaMer(scene, bateaux.traces);
  const oiseaux = suivreLesGoelands(scene);
  return {
    animer(t, camera, soir=0, signal=false) {
      ciel(t, camera, soir);
      lentille(t,signal);
      bateaux.animer(t,soir);
      mer(t,soir);
      oiseaux(t);
    },
  };
}
