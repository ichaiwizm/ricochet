// Jouer chez soi la partie que Découvrir joue avant de publier un jeu.
import { lstatSync, readFileSync, realpathSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { interpreter } from "./lire.mjs";
import { partieFormat2 } from "./trajet.mjs";

const aide = "node programmes/essayer.mjs mon-jeu.ricochet";

// Ce que cette commande ne peut pas savoir, dit à chaque fois.
const reste =
  "Contrôle local seulement. Découvrir lit aussi les textes et regarde les images, et garde donc le dernier mot.";

function essayerFormat2(jeu) {
  const { pas, fin, instants, immobile, manquants } = partieFormat2(jeu);
  const absents = manquants.map(([nom, ou]) => `- ${nom.length > 110 ? nom.slice(0, 107) + "…" : nom}, instruction ${ou}`);
  const lignes = [`Partie du contrôle, ${(pas * 0.04).toFixed(1)} s, images à ${instants.map((s) => s.toFixed(1)).join(", ")} s`];
  const defauts = [];
  if (fin && pas < 8) defauts.push("La partie se termine avant les premières commandes.");
  if (immobile) defauts.push("Rien ne change à l’image pendant ces cinq secondes.");
  lignes.push(...defauts.map((d) => "À corriger. " + d));
  if (absents.length) {
    lignes.push("Pour information, ces images ne montrent pas ceci. Le jeu peut paraître quand même :", ...absents.slice(0, 24));
    if (absents.length > 24) lignes.push(`et ${absents.length - 24} de plus`);
  }
  if (!defauts.length) lignes.push("Le jeu démarre, bouge et réagit. Tu peux l’envoyer.");
  lignes.push(reste);
  return { lignes, defauts, absents };
}

export function essayer([fichier]) {
  if (!fichier) throw Error(aide);
  if (!lstatSync(fichier).isFile() || lstatSync(fichier).size > 262144)
    throw Error("Fichier ordinaire requis, limité à 256 Kio.");
  const jeu = interpreter(readFileSync(fichier));
  if (jeu.format !== 2) throw Error("Seul le format 2 est publiable. Ce jeu reste local.");
  return essayerFormat2(jeu);
}

if (process.argv[1] && realpathSync(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const { lignes, defauts } = essayer(process.argv.slice(2));
    console.log(lignes.join("\n"));
    process.exitCode = defauts.length ? 1 : 0;
  } catch (e) {
    console.error(e.message);
    process.exitCode = 2;
  }
}
