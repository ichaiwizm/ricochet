// Charger un monde : son module, ses fiches, puis sa maquette dépliée directement dans la mémoire du module.
import charger from "./lecteur.mjs";
import {deplier} from "./pli.js";

async function obtenir(chemin) {
  const reponse=await fetch(chemin);
  if(!reponse.ok) throw Error("Un fichier du jeu est indisponible. Recharge la page quand la connexion sera rétablie.");
  return reponse;
}
export async function ouvrir(id, avancement=()=>{}) {
  const chemin="./mondes/"+id+"/";
  const lire=nom=>obtenir(chemin+nom).then(r=>r.text());
  const [m, texte, regle, anglais, monde]=await Promise.all([charger(), lire("monde.json"), lire("decouverte.json"), lire("anglais.json"), obtenir(chemin+"monde.bin")]);
  const fiche=JSON.parse(texte);
  const style=await obtenir("./rendus/"+fiche.rendu+".json").then(r=>r.json());
  m.FS.mkdir("/lieu");
  m.FS.writeFile("/lieu/monde.json", texte);
  m.FS.writeFile("/lieu/decouverte.json", regle);
  m.FS.writeFile("/lieu/anglais.json", anglais);
  if(fiche.effets?.fenetres) m.FS.writeFile("/lieu/fenetres.json", await lire("fenetres.json"));

  // La maquette se déplie pendant qu'elle arrive, directement à sa place dans la mémoire du module.
  await deplier(monde, {avancer:avancement, place:taille=>{
    const base=m._reserver(taille);
    if(!base) throw Error("Cette maquette demande trop de mémoire.");
    return m.HEAPU8.subarray(base, base+taille);
  }});
  if(!m._demarrer((style.palette?.bassin?.[0]??0)>0)) throw Error("Ce lieu ne s’ouvre pas : "+m.UTF8ToString(m._refus())+".");
  return {m, fiche, style, mots:JSON.parse(anglais)};
}
