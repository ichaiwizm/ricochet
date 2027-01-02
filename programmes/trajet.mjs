import { construire } from "./machine.mjs";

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
