// Jouer une partie sans écran, à pas fixes, avec les mêmes calculs que le lecteur.
import { construire, etapes } from "./machine.mjs";

export const MAX_PAS = 10800;
// Le lecteur reçoit un instant en millisecondes et en déduit le pas.
export const instant = (i) => 100 + (i * 1000) / 60;

export function commandesDuTrajet(jeu) {
  const pas = [];
  for (const { duree, noms, px, py } of etapes(jeu).suite)
    for (let i = 0; i < duree; i++) pas.push({ noms, px, py });
  return pas;
}

// « lirePas » reçoit le numéro du pas et l’état courant, et rend les commandes
// tenues, ou null pour s’arrêter. Le relevé indique ce que la partie dessine.
export function derouler(jeu, lirePas, { graine = 0.5, max = MAX_PAS, voir = () => {} } = {}) {
  const suivi = { ordre: [], sources: [], graine };
  const avancer = construire(jeu, suivi);
  const bilan = { pas: 0, issue: 0, score: null, operations: 0, dessins: 0, sources: suivi.sources };
  let temps = 0, avant = 0, clicAvant = false;
  for (let i = 0; i < max; i++) {
    const commande = lirePas(i, suivi.valeurs);
    if (!commande) break;
    const t = instant(i), dt = avant ? Math.min(0.05, (t - avant) / 1000) : 0;
    avant = t;
    temps += dt;
    const entrees = Object.fromEntries(commande.noms.map((n) => [n, 1]));
    const tenu = commande.noms.includes("clic");
    entrees.clic = +(tenu && !clicAvant);
    entrees.appui = +tenu;
    clicAvant = tenu;
    if (entrees.clic) entrees.action = 1;
    const r = avancer({ ...entrees, px: commande.px, py: commande.py, temps, dt, graine });
    bilan.pas = i + 1;
    bilan.operations = Math.max(bilan.operations, suivi.operations);
    bilan.dessins = Math.max(bilan.dessins, r.dessin.length);
    if (r.score) bilan.score = Math.round(r.score[0]);
    voir(i, r, suivi);
    if (r.resultat?.[0]) {
      bilan.issue = r.resultat[0];
      break;
    }
  }
  return bilan;
}

// Sans trajet fourni, le contrôle essaie chaque direction puis des appuis.
export function parDefaut(jeu) {
  const duo = jeu.joueurs === 2;
  const directions = ["gauche", "droite", "haut", "bas"];
  if (duo) directions.push("gauche2", "droite2", "haut2", "bas2");
  const appuis = duo ? ["action", "clic", "action2"] : ["action", "clic"];
  const pas = [];
  const tenir = (n, noms, px = 480, py = 270) => {
    for (let i = 0; i < n; i++) pas.push({ noms, px, py });
  };
  tenir(12, []);
  for (const d of directions) tenir(12, [d]);
  for (let i = 0; pas.length < 1200; i++) {
    tenir(8, [appuis[i % appuis.length]], 160 + ((i * 160) % 800), 110 + ((i * 110) % 440));
    tenir(40, i % 3 ? [] : [directions[i % directions.length]]);
  }
  return pas;
}

// Au format 2, Découvrir joue toujours la même partie de cinq secondes et
// garde six images. Rend les instants choisis, puis les dessins et les côtés
// de choix qu’aucune ne montre. C’est une indication, jamais un refus.
export function partieFormat2(jeu) {
  const suivi = { sources: [], choix: true };
  const avancer = construire(jeu, suivi);
  const vus = new Uint8Array(suivi.total), candidats = [];
  let fin = 0, pas = 0, temps = 0, avant = 0;
  for (; pas <= 130; pas++) {
    const commande = pas < 5 ? "" : pas < 25
      ? ["droite", "haut", "bas", "gauche"][Math.floor(pas / 5) - 1]
      : pas % 25 < 3 ? "action" : "";
    const t = 100 + pas * 40, dt = avant ? Math.min(0.05, (t - avant) / 1000) : 0;
    avant = t;
    temps += dt;
    const r = avancer({ px: 480, py: 270, temps, dt, ...(commande && { [commande]: 1 }) });
    fin = r.resultat?.[0] ?? 0;
    const traces = [...suivi.image];
    if ((pas >= 2 && (traces.some((i) => vus[i] < 2) || pas % 5 === 4)) || fin || pas === 130) {
      candidats.push({ pas, traces, dessin: JSON.stringify(r.dessin) });
      for (const i of traces) vus[i]++;
    }
    if (fin || candidats.length >= 32 || (pas >= 34 && vus.every((n) => n >= 2))) break;
  }
  const restants = new Uint16Array(suivi.total), montres = new Uint8Array(suivi.total), choisis = [];
  for (const c of candidats) for (const i of c.traces) restants[i]++;
  while (choisis.length < 6 && candidats.length) {
    let meilleur = -1, rang = 0;
    candidats.forEach((c, j) => {
      let gain = choisis.length ? Math.min(...choisis.map((x) => Math.abs(x.pas - c.pas))) / 100000 : 0;
      for (const i of c.traces) if (montres[i] < 2) gain += 1 / restants[i];
      if (gain > meilleur) [meilleur, rang] = [gain, j];
    });
    const [c] = candidats.splice(rang, 1);
    choisis.push(c);
    for (const i of c.traces) montres[i]++;
  }
  return {
    pas,
    fin,
    instants: choisis.map((c) => c.pas * 0.04).sort((a, b) => a - b),
    immobile: new Set(choisis.map((c) => c.dessin)).size < 2,
    manquants: suivi.sources.filter((_, i) => !montres[i]),
  };
}

// Regrouper les pas identiques donne un trajet court et lisible.
export function resumer(pas) {
  const trajet = [];
  let cle = null;
  for (const { noms, px, py } of pas) {
    const touches = [...noms].sort().join(" ");
    const suivante = touches + "|" + px + "|" + py;
    if (suivante === cle) trajet.at(-1)[0]++;
    else trajet.push([1, touches, px, py]);
    cle = suivante;
  }
  let position = "480|270";
  return trajet.map(([n, touches, px, py]) => {
    const change = position !== px + "|" + py;
    position = px + "|" + py;
    return change ? [n, touches, px, py] : [n, touches];
  });
}
