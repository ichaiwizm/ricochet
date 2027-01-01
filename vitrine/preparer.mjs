import { interpreter, lecteur } from "../programmes/lire.mjs";
// Ne servir que les inventaires relus. Les lecteurs vérifient les lots des versions.
import { readFileSync, mkdirSync, writeFileSync } from 'node:fs';
import { ressources as ville } from '../ressources.mjs';
import { ressources as toits } from '../jeux/relais/ressources.mjs';
import { ressources as soin } from '../jeux/soin/ressources.mjs';
import { ressources as jardins } from '../jeux/cube/ressources.mjs';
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
for (const [jeu, chemin, lot] of [['catastrophes','catastrophes',ville],['relais','jeux/relais/relais',toits],['soin','jeux/soin/soin',soin],['cube','jeux/cube/cube',jardins]]) {
  const {fichiers} = JSON.parse(lire(chemin+'/fichiers.json'));
  for (const nom of fichiers) {
    if (nom === 'sortie.html') continue;
    copier(jeu+'/'+nom, lot.get(nom) ?? lire(chemin+'/'+nom));
  }
}
copier('index.html', lire('vitrine/index.html'));
for (const image of ['accueil.png','relais.jpg','soin.png','jardins.png']) copier(image,lire('images/'+image));
copier('licence.txt', lire('LICENSE'));
copier('sons.txt', lire('catastrophes/CREDITS-SONS.md'));
for(const nom of ['col-de-braise','averse','perles-jumelles']){
  const jeu = interpreter(lire('programmes/exemples/'+nom+'-3.ricochet'));
  copier('exemples/'+nom+'.html', lecteur(jeu));
  copier(nom+'.png',lire('images/'+nom+'.png'));
}
if (inventaire.digest('hex') !== 'bd4b081c0117e5e98f23e5272c4f7dfbb941c2673111f59a7bd8eceee7e84eee')
  throw Error('Le site diffère de la version relue.');
