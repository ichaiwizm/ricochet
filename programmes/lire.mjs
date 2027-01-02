import { readFileSync, writeFileSync, lstatSync, realpathSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { expliquer, mesurer } from "./diagnostic.mjs";
import { construire } from "./machine.mjs";

const lire = (nom) => readFileSync(new URL(nom, import.meta.url), "utf8");

export function decoder(octets) {
  if (octets.length > 262144) throw Error("Jeu limité à 256 Kio.");
  const source = new TextDecoder("utf-8", { fatal: true }).decode(octets);
  const jeu = JSON.parse(source);
  const compter = (s) =>
    Array.from(
      s.matchAll(/"(?:\\.|[^"\\])*"|:/g),
      (v) => +(v[0] === ":"),
    ).reduce((a, b) => a + b, 0);
  if (compter(source) !== compter(JSON.stringify(jeu)))
    throw Error("Champ en double.");
  return jeu;
}

export function interpreter(octets) {
  const jeu = decoder(octets);
  const pas = construire(jeu);
  for (let i = 0; i < 60; i++)
    pas({ dt: 1 / 60, temps: i / 60, px: 480, py: 270 });
  essayerTouches(jeu);
  return jeu;
}

// Un jeu peut démarrer puis s’arrêter à la première flèche. Chaque touche est
// essayée sur une partie neuve, tenue un tiers de seconde.
function essayerTouches(jeu) {
  const touches = ["droite", "gauche", "haut", "bas", "action"];
  if (jeu.joueurs === 2) touches.push(...touches.map((t) => t + "2"));
  for (const touche of touches) {
    const pas = construire(jeu);
    try {
      for (let i = 0; i < 45; i++) {
        const tenue = i > 5 && i < 26 && { [touche]: 1, ...(touche === "action" && { clic: 1, ...(jeu.format === 3 && { appui: 1 }) }) };
        if (pas({ dt: 1 / 60, temps: i / 60, px: 480, py: 270, ...tenue }).resultat) break;
      }
    } catch (e) {
      throw Error(`Le jeu s’arrête quand on essaie « ${touche} ». ${e.message}`);
    }
  }
}

/** La même lecture, dont l’erreur dit où corriger et de combien un plafond est dépassé. */
export async function interpreterAvecAide(octets) {
  try {
    return interpreter(octets);
  } catch (e) {
    let jeu;
    try {
      jeu = decoder(octets);
    } catch {
      throw e;
    }
    throw Error(await expliquer(jeu, e));
  }
}

export function lecteur(jeu) {
  construire(jeu);
  const donnees = JSON.stringify(jeu)
    .replaceAll("<", "\\u003c")
    .replaceAll(">", "\\u003e")
    .replaceAll("&", "\\u0026");
  const textes = {
    LICENCE: lire("LICENSE"),
    MACHINE: lire("machine.mjs"),
    DESSIN: lire("dessin.js"),
    GESTES: lire("gestes.js"),
    JEU: donnees,
  };
  // Un jeu sans traduction garde sa langue partout, touches comprises, même
  // dans un navigateur réglé autrement. Sinon le lecteur suit le navigateur.
  const langue = jeu.format === 3 && !Object.keys(jeu.langues ?? {}).length ? (jeu.langue ?? "fr") : null;
  const page = lire("lecteur.html");
  return (langue ? page.replace('<html lang="fr">', `<html lang="${langue}" data-langue="${langue}">`) : page).replace(
    /__(LICENCE|MACHINE|DESSIN|GESTES|JEU)__/g,
    (_, nom) => textes[nom],
  );
}

if (
  process.argv[1] && process.argv[1] !== "-" &&
  realpathSync(process.argv[1]) === fileURLToPath(import.meta.url)
) {
  try {
    const [, , entree, sortie] = process.argv;
    if (!entree)
      throw Error(
        "Indique le jeu .ricochet puis un nouveau fichier HTML facultatif.",
      );
    if (entree !== "-") {
      const st = lstatSync(entree);
      if (!st.isFile() || st.size > 262144)
        throw Error("Fichier ordinaire requis, limité à 256 Kio.");
    }
    const octets = readFileSync(entree === "-" ? 0 : entree);
    const jeu = await interpreterAvecAide(octets);
    if (entree === "-") process.stdout.write(lecteur(jeu));
    else if (sortie) {
      if (!sortie.endsWith(".html"))
        throw Error("Choisis un nouveau fichier .html.");
      writeFileSync(sortie, lecteur(jeu), { flag: "wx" });
      console.log(sortie);
    } else {
      const { dessins, operations } = await mesurer(jeu);
      console.log(`${jeu.titre} · démarrage et touches vérifiés\nAu plus ${dessins} dessins sur 512 et ${operations} calculs sur 30000 par image`);
    }
  } catch (e) {
    console.error(e.message);
    process.exitCode = 2;
  }
}
