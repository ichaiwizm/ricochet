// Jouer chez soi la partie que Découvrir joue avant de publier, ou enregistrer
// un trajet avec un petit robot local.
import { lstatSync, readFileSync, writeFileSync, realpathSync } from "node:fs";
import { resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { expliquer, mesurer } from "./diagnostic.mjs";
import { interpreter, interpreterAvecAide } from "./lire.mjs";
import { commandesDuTrajet, derouler, parDefaut, partieFormat2, resumer } from "./trajet.mjs";

const aide = `node programmes/essayer.mjs mon-jeu.ricochet
  joue la partie du contrôle et dit s’il y a quelque chose à corriger
node programmes/essayer.mjs mon-jeu.ricochet robot.mjs avec-trajet.ricochet
  joue avec robot.mjs et écrit un nouveau fichier qui contient ce trajet
robot.mjs exporte une fonction (pas, valeurs) => "droite action" ou
  { touches: "clic", px: 480, py: 270 }, null pour s’arrêter.
  valeurs.get("nom") lit une variable du jeu.`;

// Ce que cette commande ne peut pas savoir, dit à chaque fois.
const reste =
  "Contrôle local seulement. Découvrir lit aussi les textes et regarde les images, et garde donc le dernier mot.";
const enumerer = (l) => l.slice(0, 12).join(", ") + (l.length > 12 ? ` et ${l.length - 12} de plus` : "");

// Dans une petite fenêtre, le but tient sur une ligne et la commande laisse la
// place aux boutons Son et Menu. Plus longs, ils les poussent sous l’écran.
function longueurs(jeu) {
  const sert = (v, noms) => (Array.isArray(v) ? v.some((a) => sert(a, noms)) : noms.includes(v));
  const aide = jeu.action.length + 20 + (sert(jeu.programme, ["gauche", "droite", "haut", "bas"]) ? 25 : 0);
  const conseils = [];
  if (jeu.but.length > 84) conseils.push(`À raccourcir. Le but fait ${jeu.but.length} signes, vise 84 au plus pour garder les boutons du bas visibles.`);
  if (aide > 69) conseils.push(`À raccourcir. La commande fait ${jeu.action.length} signes, vise ${jeu.action.length - aide + 69} au plus pour garder les boutons du bas visibles.`);
  return conseils;
}

function essayerFormat2(jeu) {
  const { pas, fin, instants, immobile, manquants } = partieFormat2(jeu);
  const absents = manquants.map(([nom, ou]) => `- ${nom.length > 110 ? nom.slice(0, 107) + "…" : nom}, instruction ${ou}`);
  const lignes = [`Partie du contrôle, ${(pas * 0.04).toFixed(1)} s, images à ${instants.map((s) => s.toFixed(1)).join(", ")} s`];
  const defauts = [];
  if (fin && pas < 8) defauts.push("La partie se termine avant les premières commandes.");
  if (immobile) defauts.push("Rien ne change à l’image pendant ces cinq secondes.");
  lignes.push(...defauts.map((d) => "À corriger. " + d));
  lignes.push(...longueurs(jeu));
  if (absents.length) {
    lignes.push("Pour information, ces images ne montrent pas ceci. Le jeu peut paraître quand même :", ...absents.slice(0, 24));
    if (absents.length > 24) lignes.push(`et ${absents.length - 24} de plus`);
  }
  if (!defauts.length) lignes.push("Le jeu démarre, bouge et réagit. Tu peux l’envoyer.");
  lignes.push(reste);
  return { lignes, defauts, absents };
}

export function rapport(jeu, bilan, vus) {
  const lignes = [
    `${bilan.pas} pas, ${(bilan.pas / 60).toFixed(1)} s, ` +
      (bilan.issue > 0 ? "victoire" : bilan.issue < 0 ? "défaite" : "partie non terminée") +
      (bilan.score === null ? "" : `, score ${bilan.score}`),
    `Calculs ${bilan.operations} sur 30000, dessins ${bilan.dessins} sur 512 par image`,
  ];
  const absents = bilan.sources.flatMap(([nom, ou], i) => (vus.has(i) ? [] : [`${nom} (programme ${ou})`]));
  lignes.push(
    absents.length
      ? `Pour information, cette partie ne montre pas : ${enumerer(absents)}. Le jeu peut paraître quand même.`
      : "Toutes les instructions de dessin servent au moins une fois.",
    reste,
  );
  return { lignes, defauts: [], absents };
}

export async function essayer(options) {
  const suivi = {};
  try {
    return await partie(options, suivi);
  } catch (e) {
    throw suivi.jeu ? Error(await expliquer(suivi.jeu, e)) : e;
  }
}

async function partie([fichier, robot, sortie], suivi) {
  if (!fichier || (robot && !sortie)) throw Error(aide);
  if (!lstatSync(fichier).isFile() || lstatSync(fichier).size > 262144) throw Error("Fichier ordinaire requis, limité à 256 Kio.");
  let jeu = await interpreterAvecAide(readFileSync(fichier));
  suivi.jeu = jeu;
  if (jeu.format !== 3) {
    if (robot) throw Error("Ce fichier ne peut pas contenir de trajet. Pars de la structure complète, décrite dans programmes/README.md.");
    const resultat = essayerFormat2(jeu), { dessins, operations } = await mesurer(jeu);
    resultat.lignes.splice(1, 0, `Au plus ${dessins} dessins sur 512 et ${operations} calculs sur 30000 par image`);
    return resultat;
  }
  const vus = new Set();
  const voir = (i, r, suivi) => suivi.image.forEach((n) => vus.add(n));
  const entete = [];
  let bilan;
  if (robot) {
    const { default: jouer } = await import(pathToFileURL(resolve(robot)).href);
    const pas = [];
    let px = 480, py = 270;
    bilan = derouler(jeu, (i, valeurs) => {
      const choix = jouer(i, valeurs);
      if (choix === null || choix === undefined) return null;
      const { touches = "", ...ou } = typeof choix === "string" ? { touches: choix } : choix;
      px = Math.round(10 * Math.max(0, Math.min(960, ou.px ?? px))) / 10;
      py = Math.round(10 * Math.max(0, Math.min(540, ou.py ?? py))) / 10;
      pas.push({ noms: touches.split(" ").filter(Boolean), px, py });
      return pas.at(-1);
    }, { voir });
    jeu = { ...jeu, trajet: resumer(pas) };
    if (jeu.couverture >= bilan.pas) delete jeu.couverture;
    interpreter(Buffer.from(JSON.stringify(jeu)));
    writeFileSync(sortie, JSON.stringify(jeu), { flag: "wx" });
  } else {
    const pas = jeu.trajet ? commandesDuTrajet(jeu) : parDefaut(jeu);
    bilan = derouler(jeu, (i) => pas[i], { voir });
    if (!jeu.trajet) entete.push("Sans trajet, le contrôle essaie seul quelques touches. Un trajet jusqu’à la fin montre tout le jeu.");
  }
  const { lignes, ...suite } = rapport(jeu, bilan, vus);
  return { lignes: [...entete, ...lignes], ...suite };
}

if (process.argv[1] && realpathSync(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const { lignes, defauts } = await essayer(process.argv.slice(2));
    console.log(lignes.join("\n"));
    process.exitCode = defauts.length ? 1 : 0;
  } catch (e) {
    console.error(e.message);
    process.exitCode = 2;
  }
}
