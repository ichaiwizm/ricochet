// Dire où corriger. Le lecteur refuse un jeu en une phrase courte. Ici, la même
// erreur reçoit l’endroit du programme, les paramètres attendus ou le nombre relevé.
import { readFileSync } from "node:fs";
import { commandesDuTrajet, parDefaut } from "./trajet.mjs";

// [nombre de paramètres, leur ordre]. Les derniers, entre crochets, sont facultatifs.
export const INSTRUCTIONS = {
  poser: [[2], "nom de variable, expression"],
  si: [[2, 3], "condition, instructions si vrai, [instructions sinon]"],
  repeter: [[2], "nombre entier de 1 à 128, instructions"],
  fond: [[1], "couleur"],
  camera: [[7], "position x y z, cible x y z, champ vertical"],
  bloc: [[8], "centre x y z, largeur, hauteur, profondeur, couleur, rotation (0 pour un bloc droit)"],
  balle: [[5], "centre x y z, rayon, couleur"],
  rectangle: [[5], "centre x y, largeur, hauteur, couleur"],
  disque: [[4], "centre x y, rayon, couleur"],
  score: [[1], "nombre"],
  resultat: [[1], "1 pour gagner, -1 pour perdre"],
  son: [[2], "fréquence, durée"],
};
export const AJOUTS = {
  texte: [[5, 6], "phrase, x, y, taille, couleur, [alignement]"],
  nombre: [[5, 6], "valeur, x, y, taille, couleur, [alignement]"],
  trait: [[6], "x1, y1, x2, y2, épaisseur, couleur"],
  triangle: [[7], "x1, y1, x2, y2, x3, y3, couleur"],
  image: [[6, 7], "nom, numéro de la vue, centre x y, largeur, hauteur, [rotation]"],
  ecrire: [[3], "nom de la table, rang, valeur"],
  jouer: [[2], "nom du son, volume"],
};
const ENTREES = ["gauche", "droite", "haut", "bas", "action", "clic", "px", "py", "temps", "dt"];
const OPERATIONS = {
  "+": 2, "-": 2, "*": 2, "/": 2, "%": 2, min: 2, max: 2, "<": 2, ">": 2, "=": 2, et: 2, ou: 2,
  sin: 1, cos: 1, abs: 1, entier: 1, racine: 1, choix: 3,
};
const AJOUTS_OPERATIONS = { angle: 2, borne: 3, distance: 2, lire: 2 };

const extrait = (v) => {
  const s = JSON.stringify(v) ?? String(v);
  return s.length > 90 ? s.slice(0, 89) + "…" : s;
};
const lieu = (chemin) => "programme" + chemin.map((n) => `[${n}]`).join("");

// Premier endroit du programme que le lecteur ne comprend pas, ou null.
function chercher(jeu) {
  const avance = jeu.format === 3, own = (o, k) => Object.hasOwn(o ?? {}, k);
  const entrees = [
    ...ENTREES,
    ...(avance ? ["appui", "graine"] : []),
    ...(avance && jeu.joueurs === 2 ? ["gauche2", "droite2", "haut2", "bas2", "action2"] : []),
  ];
  const noms = new Set([...entrees, ...Object.keys(jeu.variables ?? {})]);
  const range = { image: "images", jouer: "sons", ecrire: "tables", lire: "tables" };
  const inconnu = (nom, arg, ici) =>
    range[nom] && !own(jeu[range[nom]], arg) ? `${ici}, ${extrait(arg)} ne figure pas dans « ${range[nom]} ».` : null;
  const expression = (v, chemin) => {
    const ici = `Dans ${lieu(chemin)}`;
    if (typeof v === "number") return Number.isFinite(v) && Math.abs(v) <= 1e8 ? null : `${ici}, le nombre ${v} est hors limites.`;
    if (typeof v === "string")
      return noms.has(v) ? null : `${ici}, la variable « ${v} » n’est pas déclarée dans « variables ».`;
    if (!Array.isArray(v)) return `${ici}, ${extrait(v)} n’est ni un nombre, ni une variable, ni un calcul.`;
    const [nom, ...args] = v;
    const attendus = own(OPERATIONS, nom) ? OPERATIONS[nom] : avance && own(AJOUTS_OPERATIONS, nom) ? AJOUTS_OPERATIONS[nom] : 0;
    if (!attendus)
      return own(AJOUTS_OPERATIONS, nom)
        ? `${ici}, « ${nom} » demande la structure complète.`
        : `${ici}, l’opération ${extrait(nom)} n’existe pas. Ici ${extrait(v)}.`;
    if (args.length !== attendus)
      return `${ici}, « ${nom} » attend ${attendus} valeur${attendus > 1 ? "s" : ""} et en reçoit ${args.length}. Ici ${extrait(v)}.`;
    if (nom === "lire") return inconnu(nom, args[0], ici) ?? expression(args[1], [...chemin, 2]);
    return premier(args, (a, i) => expression(a, [...chemin, i + 1]));
  };
  const bloc = (liste, chemin) => {
    if (!Array.isArray(liste)) return `Dans ${lieu(chemin)}, une liste d’instructions est attendue. Ici ${extrait(liste)}.`;
    return premier(liste, (v, i) => instruction(v, [...chemin, i]));
  };
  const instruction = (v, chemin) => {
    const ici = `Dans ${lieu(chemin)}`;
    if (!Array.isArray(v)) return `${ici}, une instruction est attendue entre crochets. Ici ${extrait(v)}.`;
    const [nom, ...args] = v;
    const fiche = own(INSTRUCTIONS, nom) ? INSTRUCTIONS[nom] : avance && own(AJOUTS, nom) ? AJOUTS[nom] : null;
    if (!fiche)
      return own(AJOUTS, nom)
        ? `${ici}, « ${nom} » demande la structure complète, décrite dans programmes/README.md.`
        : `${ici}, l’instruction ${extrait(nom)} n’existe pas. Ici ${extrait(v)}.`;
    const [nombres, ordre] = fiche;
    if (!nombres.includes(args.length))
      return `${ici}, « ${nom} » attend ${nombres.join(" ou ")} paramètre${nombres[0] > 1 ? "s" : ""} et en reçoit ${args.length}. Dans l’ordre : ${ordre}. Ici ${extrait(v)}.`;
    const suite = (debut = 0) => premier(args.slice(debut), (a, i) => expression(a, [...chemin, i + debut + 1]));
    if (nom === "poser")
      return entrees.includes(args[0]) || !own(jeu.variables, args[0])
        ? `${ici}, « poser » change une variable déclarée dans « variables ». ${extrait(args[0])} n’en est pas une.`
        : suite(1);
    if (nom === "si") return expression(args[0], [...chemin, 1]) ?? premier(args.slice(1), (a, i) => bloc(a, [...chemin, i + 2]));
    if (nom === "repeter")
      return Number.isInteger(args[0]) && args[0] >= 1 && args[0] <= 128
        ? bloc(args[1], [...chemin, 2])
        : `${ici}, « repeter » attend un nombre entier de 1 à 128 écrit en clair, pas ${extrait(args[0])}.`;
    if (nom === "texte") return texte(`le texte de ${lieu(chemin)}`, args[0], avance) ?? suite(1);
    if (range[nom]) return inconnu(nom, args[0], ici) ?? suite(1);
    return suite();
  };
  return bloc(jeu.programme, []);
}
const premier = (liste, f) => {
  for (let i = 0; i < liste.length; i++) {
    const r = f(liste[i], i);
    if (r) return r;
  }
  return null;
};

function texte(quoi, s, avance) {
  const debut = quoi[0].toUpperCase() + quoi.slice(1);
  if (typeof s !== "string" || !s.trim()) return `${debut} est vide ou n’est pas un texte.`;
  if (s.length > 100) return `${debut} fait ${s.length} signes, 100 au plus.`;
  if (/[<>\x00-\x1f\x7f-\x9f\u202a-\u202e\u2066-\u2069]/u.test(s) || (avance && /[\p{Cf}\p{Cs}]/u.test(s)))
    return `${debut} contient un signe refusé, comme < ou >, un retour à la ligne ou un caractère invisible.`;
  return null;
}
function textes(jeu) {
  const avance = jeu.format === 3;
  const champs = ["titre", "auteur", "but", "action", ...(avance && jeu.joueurs === 2 ? ["action2"] : [])];
  return (
    premier(champs, (k) => texte(`le champ « ${k} »`, jeu[k], avance)) ??
    (avance
      ? premier(Object.entries(jeu.fin ?? {}), ([k, v]) => texte(`le champ « fin.${k} »`, v, true)) ??
        premier(Object.entries(jeu.langues ?? {}), ([code, phrases]) =>
          premier(Object.entries(phrases ?? {}), ([k, v]) => texte(`la traduction « ${code} » de ${extrait(k)}`, v, true)))
      : null)
  );
}

// Le même calcul que le lecteur, avec des plafonds relevés, pour compter ce qui dépasse.
async function sansPlafond() {
  let source = readFileSync(new URL("./machine.mjs", import.meta.url), "utf8");
  for (const [avant, apres] of [["dessin.length >= 512", "dessin.length >= 65536"], ["reste = 30000", "reste = 3000000"], ["30000 - reste", "3000000 - reste"], ["surface > SURFACE", "false"]]) {
    if (!source.includes(avant)) throw Error("Compteur à adapter au lecteur.");
    source = source.replaceAll(avant, apres);
  }
  return import("data:text/javascript;base64," + Buffer.from(source).toString("base64"));
}

/** Maximum de dessins et de calculs par image, pendant la partie jouée par essayer.mjs. */
export async function mesurer(jeu) {
  const { construire } = await sansPlafond();
  const pas = jeu.trajet ? commandesDuTrajet(jeu) : parDefaut(jeu);
  const suivi = { ordre: [] }, avancer = construire(jeu, suivi);
  const max = { dessins: 0, secondes: 0, operations: 0 };
  let clicAvant = 0;
  for (let i = 0; i < pas.length; i++) {
    const entrees = Object.fromEntries(pas[i].noms.map((n) => [n, 1])), tenu = entrees.clic ?? 0;
    if (jeu.format === 3) entrees.appui = tenu;
    entrees.clic = +(tenu && !clicAvant);
    clicAvant = tenu;
    if (entrees.clic) entrees.action = 1;
    const r = avancer({ ...entrees, px: pas[i].px, py: pas[i].py, temps: i / 60, dt: i ? 1 / 60 : 0, ...(jeu.format === 3 && { graine: 0.5 }) });
    if (r.dessin.length > max.dessins) Object.assign(max, { dessins: r.dessin.length, secondes: i / 60 });
    max.operations = Math.max(max.operations, suivi.operations);
    if (r.resultat?.[0]) break;
  }
  return max;
}

export async function expliquer(jeu, erreur) {
  const message = erreur.message;
  try {
    if (/Trop de formes|Trop de textes|Budget de calcul/.test(message)) {
      const { dessins, secondes, operations } = await mesurer(jeu);
      if (dessins > 512) return `${message} Jusqu’à ${dessins} dessins dans une image, vers ${secondes.toFixed(1)} s, pour 512 au plus. Il y en a ${dessins - 512} de trop.`;
      if (operations > 30000) return `${message} Jusqu’à ${operations} calculs dans une image, pour 30000 au plus.`;
      return message;
    }
    const detail = /Texte invalide/.test(message) ? textes(jeu) ?? chercher(jeu) : /Instruction|Expression|Liste|Nombre hors limites/.test(message) ? chercher(jeu) : null;
    // Le détail dit la même chose en plus précis.
    return detail ?? message;
  } catch {
    return message;
  }
}
