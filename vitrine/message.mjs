// Ce texte sert aussi dans les deux README. L’idée reste dans cet onglet.
export function message(idee, langue = "fr"){
  const adresse="https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip";
  const sujet=idee.trim() || (langue==="en" ? "a 3D drifting race" : "une course 3D avec dérapages");
  if(langue==="en"){
    return `Make an original, playable game with a clear goal, controls, a win and a restart. My idea is ${sujet}. If you can write files and run commands, download ${adresse} into a new folder, unzip it, use Node.js 20+ (install the official LTS if needed), read programmes/agent.md and programmes/README.md, create the game, check it with programmes/lire.mjs and show it to me. Without a display, give me the HTML file. In a plain chat, skip the repository and return one self-contained index.html that runs offline in a browser, with no external dependencies. Do not publish anything.`;
  }
  return `Crée un jeu original jouable avec un but, des commandes, une victoire et un bouton pour rejouer. Mon idée est ${sujet}. Si tu peux écrire des fichiers et lancer des commandes, télécharge ${adresse} dans un nouveau dossier, décompresse-le, utilise Node.js 20+ (installe la LTS officielle si besoin), lis programmes/agent.md et programmes/README.md, crée le jeu, vérifie-le avec programmes/lire.mjs et montre-le-moi. Sans écran, donne le HTML. En simple discussion, sans accéder au dépôt, rends un seul fichier index.html autonome à ouvrir hors ligne dans un navigateur, sans dépendance externe. Ne publie rien.`;
}
