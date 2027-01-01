// Un montage indépendant du modèle. La pose ne dépend que du temps demandé.
// Un retour à un instant donné ne déclenche jamais les bruits du chemin de retour.
import { Vector3 } from 'three';
import { enchainer } from '../ajian/sequence.js';
import { horloge } from '../ajian/horloge.js';
import { pas } from '../pas/index.js';

function marquer(suite, regles) {
  const bruits = regles.contacts.map(({numero,bruit}) => {
    const repere = suite.evenements.find(e => e.indice === regles.parcours && e.numero === numero);
    if (!repere) throw new Error('Repère absent du parcours.');
    return { temps:repere.temps, bruit };
  });
  const marches = [];
  for (const [i, r] of suite.reperes.entries()) {
    // Une pose en fondu n’a qu’une seule jambe qui porte. Changer de prise
    // sonore à mi-fondu et garder la réception à la place du pas ordinaire.
    const bas = i ? (r.debut + suite.reperes[i-1].fin) / 2 : 0;
    const haut = i+1 < suite.reperes.length ? (r.fin + suite.reperes[i+1].debut) / 2 : r.fin;
    for (const { t, pied } of pas[r.id] ?? []) {
      const temps = r.debut + t - r.de;
      if (temps < bas || temps >= haut) continue;
      if (bruits.some(b => b.bruit === 'reception' && Math.abs(temps-b.temps) <= 0.08)) continue;
      const dernier = marches.at(-1);
      if (dernier && temps - dernier.temps < 0.115) continue;
      marches.push({ temps, pied, bruit:'pas' });
    }
  }
  bruits.push({ temps:suite.reperes[regles.signe].debut + 0.65, bruit:'signe' });
  return [...bruits,...marches].sort((a,b) => a.temps-b.temps).map((e,indice) => ({...e,indice}));
}

export async function preparerMouvement(banque, regles) {
  const suite = await enchainer(banque, regles.gestes);
  const reperes = suite.reperes;
  const debut = reperes[regles.offre].debut + regles.presentation;
  const retour = reperes[regles.retour].debut + regles.presentation;
  const fin = reperes[regles.merci].debut + 1.65;
  const phases = regles.instants.map(r => {
    const origine = reperes[r.indice].debut - reperes[r.indice].de;
    // Une reprise ne doit jamais montrer l'objet tenu dans le fondu d'une autre prise.
    const a = Math.min(r.a+origine, reperes[r.indice+1]?.debut ?? suite.duree);
    const de = r.de+origine, instant = r.instant+origine;
    if (de < 0 || de >= a || instant < de || instant > a) throw new Error('Repère de reprise invalide.');
    return { ...r, de, a, instant };
  });
  const sons = [];
  const lecture = horloge({duree:suite.duree,evenements:marquer(suite,regles)}, e => sons.push(e));
  const position = new Vector3(), autre = new Vector3();
  function placer(t, limite = suite.duree) {
    sons.length = 0;
    lecture.aller(t);
    lecture.arreterA(limite);
  }
  function jouerBruits(rig, emettre, appui) {
    const os = rig.os;
    for (const { bruit, pied, indice } of sons) {
      if (pied) os[pied].getWorldPosition(position);
      else if (bruit === 'signe') os.rightHand.getWorldPosition(position);
      else if (bruit === 'appui') {
        os.leftHand.getWorldPosition(position);
        os.rightHand.getWorldPosition(autre);
        const ecart = p => Math.hypot(p.y-appui.y, p.z-appui.z);
        if (ecart(autre) < ecart(position)) position.copy(autre);
      } else {
        os.leftFoot.getWorldPosition(position);
        os.rightFoot.getWorldPosition(autre);
        if (autre.y < position.y) position.copy(autre);
      }
      emettre(bruit, position, indice);
    }
    sons.length = 0;
  }
  return {suite, reperes, phases, debut, retour, fin, lecture, placer, jouerBruits};
}
