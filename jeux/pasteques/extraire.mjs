// Pour travailler dans une seconde copie du dépôt. Ne remplace aucun fichier.
import { ressources } from "./ressources.mjs";
import { existsSync, mkdirSync, writeFileSync, realpathSync } from "node:fs";
import { dirname, join, relative, sep } from "node:path";
import { fileURLToPath } from "node:url";

const base=realpathSync(fileURLToPath(new URL("./pasteques/",import.meta.url)));
const sorties=[];
for(const [nom,donnees] of ressources){
  if(!/^[a-zA-Z0-9._/-]+$/.test(nom) || nom.split("/").some(n=>!n||n==="."||n===".."))
    throw Error("Nom non reconnu.");
  const fichier=join(base,nom);
  mkdirSync(dirname(fichier),{recursive:true});
  if(relative(base,realpathSync(dirname(fichier))).split(sep).join("/")!==nom.split("/").slice(0,-1).join("/"))
    throw Error("Dossier différent du jeu.");
  if(existsSync(fichier))throw Error(nom+" existe déjà. Utilise une copie neuve du dépôt.");
  sorties.push([fichier,donnees]);
}
for(const [fichier,donnees] of sorties)writeFileSync(fichier,donnees,{flag:"wx"});
console.log(sorties.length+" fichiers extraits dans pasteques/.");
