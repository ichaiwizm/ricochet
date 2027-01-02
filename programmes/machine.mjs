// Exécution déterministe. Seuls des nombres traversent la frontière avec les entrées.
const operations = new Map(
  Object.entries({
    "+": (a, b) => a + b,
    "-": (a, b) => a - b,
    "*": (a, b) => a * b,
    "/": (a, b) => (b === 0 ? 0 : a / b),
    "%": (a, b) => (b === 0 ? 0 : a % b),
    min: (a, b) => Math.min(a, b),
    max: (a, b) => Math.max(a, b),
    "<": (a, b) => +(a < b),
    ">": (a, b) => +(a > b),
    "=": (a, b) => +(a === b),
    et: (a, b) => +!!(a && b),
    ou: (a, b) => +!!(a || b),
    sin: (a) => Math.sin(a),
    cos: (a) => Math.cos(a),
    abs: (a) => Math.abs(a),
    entier: (a) => Math.floor(a),
    racine: (a) => Math.sqrt(Math.max(a, 0)),
    choix: (c, a, b) => (c ? a : b),
  }),
);
const nouvellesOperations = new Map([
  ["angle", (y, x) => Math.atan2(y, x)],
  ["borne", (n, bas, haut) => Math.max(bas, Math.min(n, haut))],
  ["distance", (dx, dy) => Math.hypot(dx, dy)],
]);
const nouveauxDessins = new Map([["triangle", 7], ["trait", 6]]);
const sorties = new Map(
  Object.entries({
    fond: 1,
    camera: 7,
    bloc: 8,
    balle: 5,
    disque: 4,
    rectangle: 5,
    resultat: 1,
    son: 2,
    score: 1,
  }),
);
const entrees = [
  "gauche",
  "droite",
  "haut",
  "bas",
  "action",
  "clic",
  "px",
  "py",
  "temps",
  "dt",
];
const nombre = (n) => {
  if (!Number.isFinite(n) || Math.abs(n) > 1e8)
    throw Error("Nombre hors limites.");
  return n;
};
const liste = (v, max = 2048) => {
  if (!Array.isArray(v) || v.length > max)
    throw Error("Liste invalide ou trop longue.");
  return v;
};
function verifierObjet(v, cles) {
  if (
    !v ||
    Object.getPrototypeOf(v) !== Object.prototype ||
    Object.keys(v).sort().join("|") !== cles.slice().sort().join("|") ||
    !cles.every((k) => Object.hasOwn(v, k))
  )
    throw Error("Champs de programme incorrects.");
}
export function construire(jeu, suivi = null, commandes = null) {
  const avance = jeu?.format === 3;
  const duo = avance && jeu.joueurs === 2;
  const entreesActives = duo
    ? [...entrees, "gauche2", "droite2", "haut2", "bas2", "action2"]
    : entrees;
  verifierObjet(jeu, [
    ...(avance ? ["joueurs"] : []),
    ...(duo ? ["action2"] : []),
    "format",
    "titre",
    "id",
    "auteur",
    "version",
    "but",
    "action",
    "variables",
    "programme",
  ]);
  if (
    (avance ? ![1, 2].includes(jeu.joueurs) : jeu.format !== 2) ||
    typeof jeu.id !== "string" ||
    !/^[a-z][a-z0-9-]{0,47}$/.test(jeu.id) ||
    typeof jeu.version !== "string" ||
    !/^\d{1,5}\.\d{1,5}\.\d{1,5}$/.test(jeu.version)
  )
    throw Error("Format 2 ou 3, identifiant et version requis.");
  function verifierTexte(s) {
    if (
      typeof s !== "string" ||
      !s.trim() ||
      s.length > 100 ||
      (avance && /[\p{Cf}\p{Cs}]/u.test(s)) ||
      /[<>\x00-\x1f\x7f-\x9f\u202a-\u202e\u2066-\u2069]/u.test(s)
    )
      throw Error("Texte invalide.");
  }
  for (const s of [jeu.titre, jeu.auteur, jeu.but, jeu.action, ...(duo ? [jeu.action2] : [])])
    verifierTexte(s);
  const valeurs = new Map(entreesActives.map((k) => [k, 0]));
  const noms = Object.keys(jeu.variables ?? {});
  verifierObjet(jeu.variables, noms);
  if (noms.length > 256) throw Error("Trop de variables.");
  for (const nom of noms) {
    if (!/^[a-z][a-z0-9_]{0,23}$/.test(nom) || valeurs.has(nom))
      throw Error("Nom de variable interdit ou réservé.");
    valeurs.set(nom, nombre(jeu.variables[nom]));
  }
  let formes = 0;
  const chemin = [];
  let taille = 0,
    reste,
    dessin,
    lignes,
    effets;
  function verifierTaille(profondeur) {
    if (++taille > 8192 || profondeur > 32)
      throw Error("Programme trop complexe.");
  }
  // Relier chaque dessin à l’endroit du programme qui le produit.
  function nouvelleForme(nom) {
    suivi?.sources?.push([nom, chemin.join(".")]);
    return formes++;
  }
  function compter() {
    if (--reste < 0) throw Error("Budget de calcul dépassé.");
  }
  function expression(v, p) {
    verifierTaille(p);
    if (typeof v === "number") {
      nombre(v);
      return () => v;
    }
    if (valeurs.has(v)) {
      // Seules les références effectivement lues dans une expression comptent.
      // Un mot dans un dialogue ou le nom d’une couleur ne déclare pas de touche.
      if (commandes && entreesActives.includes(v)) commandes.add(v);
      return () => valeurs.get(v);
    }
    const [nom, ...args] = liste(v, 4);
    const f = operations.get(nom) ?? (avance ? nouvellesOperations.get(nom) : undefined);
    if (!f || args.length !== f.length)
      throw Error("Expression inconnue ou incomplète.");
    const lire = args.map((a) => expression(a, p + 1));
    // Le contrôle de Découvrir demande aussi les deux côtés de chaque choix.
    if (nom === "choix" && suivi?.choix) {
      const extrait = JSON.stringify(v);
      const vrai = nouvelleForme("côté vrai de " + extrait), faux = nouvelleForme("côté faux de " + extrait);
      return () => {
        compter();
        const valeurs = lire.map((g) => g());
        suivi.image.add(valeurs[0] ? vrai : faux);
        return nombre(f(...valeurs));
      };
    }
    return () => {
      compter();
      return nombre(f(...lire.map((g) => g())));
    };
  }
  function bloc(instructions, p) {
    verifierTaille(p);
    const code = liste(instructions).map((instruction, rang) => {
      verifierTaille(p);
      chemin.length = p;
      chemin[p] = rang;
      const [nom, ...args] = liste(instruction, 9);
      const [a, b, c] = args;
      if (nom === "poser" && args.length === 2 && noms.includes(a)) {
        const lire = expression(b, p + 1);
        return () => valeurs.set(a, lire());
      }
      if (nom === "si" && (args.length === 2 || args.length === 3)) {
        const test = expression(a, p + 1),
          oui = bloc(b, p + 1),
          non = bloc(c === undefined ? [] : c, p + 1);
        return () => (test() ? oui() : non());
      }
      if (
        nom === "repeter" &&
        args.length === 2 &&
        Number.isInteger(a) &&
        a >= 1 &&
        a <= 128
      ) {
        const suite = bloc(b, p + 1);
        return () => {
          for (let i = 0; i < a; i++) {
            compter();
            suite();
          }
        };
      }
      if (avance && nom === "texte" && args.length === 5) {
        // Le libellé est figé au chargement, sans interpolation ni accès au DOM.
        verifierTexte(a);
        const lire = args.slice(1).map((v) => expression(v, p + 1));
        const indice = nouvelleForme("texte");
        return () => {
          if (++lignes > 24 || dessin.length >= 512) throw Error("Trop de textes ou de formes.");
          suivi?.image.add(indice);
          dessin.push(["texte", a, ...lire.map((g) => g())]);
        };
      }
      const arite = sorties.get(nom) ?? (avance ? nouveauxDessins.get(nom) : undefined);
      if (arite !== args.length)
        throw Error("Instruction inconnue ou nombre de paramètres incorrect.");
      const effet = ["son", "score", "resultat"].includes(nom);
      const indice = effet ? -1 : nouvelleForme(nom);
      const lire = args.map((v) => expression(v, p + 1));
      return () => {
        const valeurs = lire.map((g) => g());
        if (effet) {
          effets[nom] = valeurs;
        } else {
          if (dessin.length >= 512) throw Error("Trop de formes par image.");
          suivi?.image.add(indice);
          dessin.push([nom, ...valeurs]);
        }
      };
    });
    return () => {
      for (const instruction of code) {
        compter();
        instruction();
      }
    };
  }
  const avancer = bloc(jeu.programme, 0);
  if (suivi) {
    suivi.total = formes;
    suivi.image = new Set();
  }
  return (donnees = {}) => {
    suivi?.image.clear();
    reste = 30000;
    lignes = 0;
    dessin = [];
    effets = {};
    for (const nom of entreesActives) valeurs.set(nom, nombre(donnees[nom] ?? 0));
    avancer();
    if (!dessin.some(([type]) => type !== "fond" && type !== "camera"))
      throw Error("Aucun dessin.");
    return { dessin, ...effets };
  };
}
