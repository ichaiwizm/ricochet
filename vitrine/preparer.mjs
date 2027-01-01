import { retour } from "./retour.mjs";
import { interpreter, lecteur } from "../programmes/lire.mjs";
// Ne servir que les inventaires relus. Les lecteurs vérifient les lots des versions.
import { readFileSync, mkdirSync, writeFileSync } from 'node:fs';
import { ressources as ville } from '../ressources.mjs';
import { ressources as toits } from '../jeux/relais/ressources.mjs';
import { ressources as soin } from '../jeux/soin/ressources.mjs';
import { ressources as jardins } from '../jeux/cube/ressources.mjs';
import { ressources as promenades } from '../jeux/promenades/ressources.mjs';
import { createHash } from 'node:crypto';
const racine = new URL('../', import.meta.url);
const sortie = new URL('site/', racine);
mkdirSync(sortie);
const inventaire = createHash("sha256");
function copier(nom, contenu) {
  if (!/^[a-zA-Z0-9._/-]+$/.test(nom) || nom.split('/').some(s=>!s || s==='.' || s==='..'))
    throw Error('Chemin invalide');
  const cible = new URL(nom, sortie);
  mkdirSync(new URL('./', cible), {recursive:true});
  writeFileSync(cible, contenu, {flag:'wx'});
  const ligne = createHash('sha256').update(contenu).digest('hex') + ' ' + nom;
  inventaire.update(ligne + '\n');
  console.log(ligne);
}
const lire = nom => readFileSync(new URL(nom, racine));
for (const [jeu, chemin, lot] of [['catastrophes','catastrophes',ville],['relais','jeux/relais/relais',toits],['soin','jeux/soin/soin',soin],['cube','jeux/cube/cube',jardins],['promenades','jeux/promenades/scene',promenades]]) {
  const {fichiers} = JSON.parse(lire(chemin+'/fichiers.json'));
  for (const nom of fichiers) {
    if (nom === 'sortie.html') continue;
    const original=lot.get(nom) ?? lire(chemin+'/'+nom);
    copier(jeu+'/'+nom, nom==='commandes.js'?retour(original.toString(),jeu):original);
  }
}
for(const page of ['index.html','atelier.mjs','message.mjs'])copier(page,lire('vitrine/'+page));
for (const image of ['accueil.png','relais.jpg','soin.png','jardins.png','estuaire.jpg','postier.jpg','rouages.jpg']) copier(image,lire('images/'+image));
copier('licence.txt', lire('LICENSE'));
for (const licence of ["Emscripten","libcxx","libcxxabi","compiler-rt","libunwind","musl"]) {
  const fichier="LICENCES/"+licence+".txt";
  copier("promenades/"+fichier,lire("jeux/promenades/"+fichier));
}
copier("promenades/prises.json",lire("jeux/promenades/scene/sources/escales/estuaire/prises.json"));
copier('sons.txt', lire('catastrophes/CREDITS-SONS.md'));
for(const nom of ['col-de-braise','averse','perles-jumelles']){
  const jeu = interpreter(lire('programmes/exemples/'+nom+'-3.ricochet'));
  copier('exemples/'+nom+'.html', retour(lecteur(jeu),nom,true));
  copier(nom+'.png',lire('images/'+nom+'.png'));
}
if (inventaire.digest('hex') !== 'b49f566dc889cb21186980587757c1b0072e9aeee86f8242f6cb3dfedebee103')
  throw Error('Le site diffère de la version relue.');
