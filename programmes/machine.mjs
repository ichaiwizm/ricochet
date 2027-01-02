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
// Ajouts facultatifs du format 3. Un ancien fichier qui nomme déjà une
// variable « appui » ou « graine » garde sa variable et son sens.
const entreesNeuves = ["appui", "graine"];
const facultatifs = ["langue", "langues", "images", "sons", "tables", "fin", "trajet", "couverture"];
const LANGUES = ["fr", "en"];
// Vingt-quatre images plein cadre par pas. Au-delà, un petit ordinateur ne suit plus.
const SURFACE = 24 * 960 * 540;
const SYMBOLES = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
const nomSimple = /^[a-z][a-z0-9_]{0,23}$/;
const entier = (n, bas, haut) => {
  if (!Number.isInteger(n) || n < bas || n > haut) throw Error("Nombre entier hors limites.");
  return n;
};
function dictionnaire(v, max, quoi) {
  const noms = Object.keys(v ?? {});
  verifierObjet(v, noms);
  if (noms.length > max || !noms.every((n) => nomSimple.test(n)))
    throw Error(quoi + " trop nombreux ou mal nommés.");
  return noms;
}
// Le total de pixels est borné avant de lire ou d’allouer la moindre image.
function verifierImages(images) {
  const noms = dictionnaire(images, 64, "Images");
  let pixels = 0, total = 0;
  for (const nom of noms) {
    const im = images[nom];
    verifierObjet(im, ["largeur", "hauteur", "palette", "vues"]);
    const surface = entier(im.largeur, 1, 256) * entier(im.hauteur, 1, 256);
    liste(im.vues, 64);
    pixels += surface * im.vues.length;
    total += im.vues.length;
    if (!im.vues.length || total > 96 || pixels > 262144)
      throw Error("Images limitées à 96 vues et 262 144 pixels en tout.");
  }
  for (const nom of noms) {
    const { largeur, hauteur, palette, vues } = images[nom];
    if (!liste(palette, 64).length) throw Error("Palette vide.");
    for (const c of palette) entier(c, 0, 0xffffff);
    const permis = new Set([".", ...SYMBOLES.slice(0, palette.length)]);
    for (const vue of vues) {
      if (typeof vue !== "string" || vue.length !== largeur * hauteur)
        throw Error("Une image n’a pas le nombre de pixels annoncé.");
      for (const c of vue) if (!permis.has(c)) throw Error("Pixel hors de la palette.");
    }
  }
  return noms;
}
function verifierSons(sons) {
  const noms = dictionnaire(sons, 32, "Sons");
  for (const nom of noms) {
    const son = sons[nom];
    verifierObjet(son, ["onde", "notes"]);
    if (!["douce", "ronde", "carree", "vive", "souffle"].includes(son.onde)) throw Error("Onde inconnue.");
    if (!liste(son.notes, 64).length) throw Error("Son vide.");
    for (const note of son.notes) {
      const [debut, duree, depart, arrivee, volume] = liste(note, 5).map(nombre);
      if (
        note.length !== 5 || debut < 0 || debut > 6 || duree < 0.02 || duree > 2 ||
        Math.min(depart, arrivee) < 40 || Math.max(depart, arrivee) > 4000 || volume < 0 || volume > 1
      )
        throw Error("Note hors limites.");
    }
  }
  return noms;
}
function verifierTables(tables) {
  const noms = dictionnaire(tables, 32, "Tables");
  let total = 0;
  for (const nom of noms) {
    total += liste(tables[nom], 8192).length;
    if (!tables[nom].length || total > 8192) throw Error("Tables vides ou limitées à 8 192 nombres en tout.");
    tables[nom].forEach(nombre);
  }
  return noms;
}
// Le trajet sert à montrer le jeu au contrôle. Il ne change rien à la partie
// et ne contient que des durées, des noms de commandes et des positions.
export function etapes(jeu) {
  const suite = [];
  const permises = new Set(["gauche", "droite", "haut", "bas", "action", "clic",
    ...(jeu.joueurs === 2 ? ["gauche2", "droite2", "haut2", "bas2", "action2"] : [])]);
  let total = 0, px = 480, py = 270;
  for (const etape of liste(jeu.trajet, 4096)) {
    const [duree, touches, x, y] = liste(etape, 4);
    if (![2, 4].includes(etape.length) || typeof touches !== "string" || touches.length > 80)
      throw Error("Étape du trajet incorrecte.");
    total += entier(duree, 1, 10800);
    if (total > 10800) throw Error("Trajet limité à trois minutes.");
    const noms = touches ? touches.split(" ") : [];
    if (!noms.every((n) => permises.has(n)) || new Set(noms).size !== noms.length)
      throw Error("Commande du trajet inconnue.");
    if (etape.length === 4) {
      px = nombre(x);
      py = nombre(y);
      if (px < 0 || px > 960 || py < 0 || py > 540) throw Error("Position du trajet hors de l’écran.");
    }
    suite.push({ duree, noms, px, py });
  }
  if (!total) throw Error("Trajet vide.");
  return { suite, total };
}
function verifierObjet(v, cles) {
  if (
    !v ||
    Object.getPrototypeOf(v) !== Object.prototype ||
    Object.keys(v).sort().join("|") !== cles.slice().sort().join("|") ||
    !cles.every((k) => Object.hasOwn(v, k))
  )
    throw Error("Champs de programme incorrects.");
}
export function construire(jeu, suivi = null, commandes = null, langue = null) {
  const avance = jeu?.format === 3;
  const duo = avance && jeu.joueurs === 2;
  const entreesActives = [
    ...entrees,
    ...(duo ? ["gauche2", "droite2", "haut2", "bas2", "action2"] : []),
    ...(avance ? entreesNeuves.filter((n) => !Object.hasOwn(jeu.variables ?? {}, n)) : []),
  ];
  verifierObjet(jeu, [
    ...(avance ? ["joueurs"] : []),
    ...(duo ? ["action2"] : []),
    ...(avance ? facultatifs.filter((k) => Object.hasOwn(jeu, k)) : []),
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
    throw Error("Structure, identifiant ou version à revoir. Pars d’un exemple.");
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
  const nomsImages = jeu.images ? verifierImages(jeu.images) : [];
  const nomsSons = jeu.sons ? verifierSons(jeu.sons) : [];
  const nomsTables = jeu.tables ? verifierTables(jeu.tables) : [];
  const affichables = new Set([jeu.titre, jeu.but, jeu.action, ...(duo ? [jeu.action2] : [])]);
  if (jeu.fin !== undefined) {
    const cles = Object.keys(jeu.fin ?? {});
    verifierObjet(jeu.fin, cles);
    if (!cles.every((k) => ["gagne", "perdu", "gagne2"].includes(k))) throw Error("Fin de partie inconnue.");
    for (const k of cles) {
      verifierTexte(jeu.fin[k]);
      affichables.add(jeu.fin[k]);
    }
  }
  if (jeu.langue !== undefined && !LANGUES.includes(jeu.langue)) throw Error("Langue inconnue.");
  const traductions = new Map();
  if (jeu.langues !== undefined) {
    for (const code of dictionnaire(jeu.langues, 2, "Langues")) {
      if (!LANGUES.includes(code) || code === (jeu.langue ?? "fr")) throw Error("Langue inconnue ou en double.");
      const phrases = Object.entries(jeu.langues[code] ?? {});
      verifierObjet(jeu.langues[code], phrases.map(([k]) => k));
      if (phrases.length > 1024) throw Error("Trop de traductions.");
      for (const [, v] of phrases) verifierTexte(v);
      traductions.set(code, new Map(phrases));
    }
  }
  const phrase = (s) => traductions.get(langue)?.get(s) ?? s;
  if (jeu.trajet !== undefined) etapes(jeu);
  if (jeu.couverture !== undefined) {
    if (jeu.trajet === undefined) throw Error("La couverture se choisit dans le trajet.");
    entier(jeu.couverture, 0, etapes(jeu).total - 1);
  }
  // Une case par nom. Le programme lit et écrit directement dans ces cases.
  const rangs = new Map(entreesActives.map((k, i) => [k, i]));
  const depart = entreesActives.map(() => 0);
  const noms = Object.keys(jeu.variables ?? {});
  verifierObjet(jeu.variables, noms);
  if (noms.length > 256) throw Error("Trop de variables.");
  for (const nom of noms) {
    if (!/^[a-z][a-z0-9_]{0,23}$/.test(nom) || rangs.has(nom))
      throw Error("Nom de variable interdit ou réservé.");
    rangs.set(nom, depart.push(nombre(jeu.variables[nom])) - 1);
  }
  const cases = Float64Array.from(depart);
  // Chaque partie travaille sur sa propre copie des tables.
  const tables = new Map(nomsTables.map((n) => [n, Float64Array.from(jeu.tables[n])]));
  const chemin = [];
  let formes = 0;
  let taille = 0,
    reste,
    dessin,
    lignes,
    surface,
    effets;
  function verifierTaille(profondeur) {
    if (++taille > 8192 || profondeur > 32)
      throw Error("Programme trop complexe.");
  }
  // Le contrôle relie chaque dessin à l’endroit du programme qui le produit.
  function nouvelleForme(nom) {
    suivi?.sources?.push([nom, chemin.join(".")]);
    return formes++;
  }
  function noter(indice) {
    suivi?.image.add(indice);
    suivi?.ordre?.push(indice);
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
    if (rangs.has(v)) {
      // Seules les références effectivement lues dans une expression comptent.
      // Un mot dans un dialogue ou le nom d’une couleur ne déclare pas de touche.
      if (commandes && entreesActives.includes(v)) commandes.add(v);
      const k = rangs.get(v);
      return () => cases[k];
    }
    const [nom, ...args] = liste(v, 4);
    if (avance && nom === "lire" && args.length === 2 && tables.has(args[0])) {
      const table = tables.get(args[0]), rang = expression(args[1], p + 1);
      return () => {
        compter();
        return table[Math.floor(rang())] ?? 0;
      };
    }
    const f = operations.get(nom) ?? (avance ? nouvellesOperations.get(nom) : undefined);
    if (!f || args.length !== f.length)
      throw Error("Expression inconnue ou incomplète.");
    return calculer(nom, f, args.map((a) => expression(a, p + 1)), args);
  }
  // Les calculs les plus fréquents ont leur propre fermeture. L’ordre de
  // lecture, le budget et les bornes restent ceux du cas général.
  function calculer(nom, f, [a, b, c], source) {
    if (nom === "+") return () => { compter(); return nombre(a() + b()); };
    if (nom === "-") return () => { compter(); return nombre(a() - b()); };
    if (nom === "*") return () => { compter(); return nombre(a() * b()); };
    if (nom === "<") return () => { compter(); return a() < b() ? 1 : 0; };
    if (nom === ">") return () => { compter(); return a() > b() ? 1 : 0; };
    if (nom === "=") return () => { compter(); return a() === b() ? 1 : 0; };
    // Le contrôle du format 2 demande aussi les deux côtés de chaque choix.
    if (nom === "choix" && suivi?.choix) {
      const extrait = JSON.stringify([nom, ...source]);
      const vrai = nouvelleForme("côté vrai de " + extrait), faux = nouvelleForme("côté faux de " + extrait);
      return () => {
        compter();
        const test = a(), oui = b(), non = c();
        suivi.image.add(test ? vrai : faux);
        return test ? oui : non;
      };
    }
    if (nom === "choix") return () => {
      compter();
      const test = a(), oui = b(), non = c();
      return test ? oui : non;
    };
    if (f.length === 1) return () => { compter(); return nombre(f(a())); };
    if (f.length === 2) return () => { compter(); return nombre(f(a(), b())); };
    return () => { compter(); return nombre(f(a(), b(), c())); };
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
        const k = rangs.get(a);
        return () => { cases[k] = lire(); };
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
      if (avance && (nom === "texte" || nom === "nombre") && (args.length === 5 || args.length === 6)) {
        // Le libellé est figé au chargement, sans interpolation ni accès au DOM.
        const fixe = nom === "texte";
        if (fixe) {
          verifierTexte(a);
          affichables.add(a);
        }
        const libelle = fixe ? phrase(a) : null;
        const lire = args.slice(+fixe).map((v) => expression(v, p + 1));
        const indice = nouvelleForme(nom);
        return () => {
          if (++lignes > 24 || dessin.length >= 512) throw Error("Trop de textes ou de formes.");
          const valeurs = lire.map((g) => g());
          // Cinq chiffres au plus, pour un score, un temps ou un compte.
          const s = fixe ? libelle : String(Math.max(-99999, Math.min(99999, Math.round(valeurs.shift()))) || 0);
          noter(indice);
          dessin.push(["texte", s, ...valeurs]);
        };
      }
      if (avance && nom === "image" && (args.length === 6 || args.length === 7) && nomsImages.includes(a)) {
        const lire = args.slice(1).map((v) => expression(v, p + 1));
        const indice = nouvelleForme(nom), total = jeu.images[a].vues.length;
        return () => {
          if (dessin.length >= 512) throw Error("Trop de formes par image.");
          const [vue, ...suite] = lire.map((g) => g());
          // Une grande image coûte selon la surface qu’elle couvre à l’écran.
          surface += Math.min(960, Math.abs(suite[2])) * Math.min(540, Math.abs(suite[3]));
          if (surface > SURFACE) throw Error("Trop de grandes images à la fois. Allège le jeu.");
          noter(indice);
          dessin.push(["image", a, ((Math.floor(vue) % total) + total) % total, ...suite]);
        };
      }
      if (avance && nom === "ecrire" && args.length === 3 && tables.has(a)) {
        const table = tables.get(a), rang = expression(b, p + 1), lire = expression(c, p + 1);
        return () => {
          const i = Math.floor(rang()), v = lire();
          if (i >= 0 && i < table.length) table[i] = v;
        };
      }
      if (avance && nom === "jouer" && args.length === 2 && nomsSons.includes(a)) {
        const volume = expression(b, p + 1);
        return () => {
          const v = volume();
          (effets.jouer ??= []).length < 4 && effets.jouer.push([a, Math.max(0, Math.min(1, v))]);
        };
      }
      const arite = sorties.get(nom) ?? (avance ? nouveauxDessins.get(nom) : undefined);
      if (arite !== args.length)
        throw Error("Instruction inconnue ou nombre de paramètres incorrect.");
      const effet = ["son", "score", "resultat"].includes(nom);
      const indice = effet ? -1 : nouvelleForme(nom);
      const lire = args.map((v) => expression(v, p + 1));
      const total = lire.length;
      return () => {
        const valeurs = new Array(total);
        for (let i = 0; i < total; i++) valeurs[i] = lire[i]();
        if (effet) {
          effets[nom] = valeurs;
        } else {
          if (dessin.length >= 512) throw Error("Trop de formes par image.");
          noter(indice);
          dessin.push([nom, ...valeurs]);
        }
      };
    });
    return () => {
      for (let i = 0; i < code.length; i++) {
        compter();
        code[i]();
      }
    };
  }
  const avancer = bloc(jeu.programme, 0);
  for (const phrases of traductions.values())
    for (const source of phrases.keys())
      if (!affichables.has(source)) throw Error("Une traduction ne correspond à aucune phrase du jeu.");
  if (suivi) {
    suivi.total = formes;
    suivi.image = new Set();
    suivi.valeurs = { get: (nom) => cases[rangs.get(nom)] };
    suivi.affichables = affichables;
  }
  return (donnees = {}) => {
    suivi?.image.clear();
    if (suivi?.ordre) suivi.ordre.length = 0;
    reste = 30000;
    lignes = 0;
    surface = 0;
    dessin = [];
    effets = {};
    for (let i = 0; i < entreesActives.length; i++) cases[i] = nombre(donnees[entreesActives[i]] ?? 0);
    avancer();
    if (suivi) suivi.operations = 30000 - reste;
    if (!dessin.some(([type]) => type !== "fond" && type !== "camera"))
      throw Error("Aucun dessin.");
    return { dessin, ...effets };
  };
}
