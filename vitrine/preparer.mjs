// Ne servir que les inventaires relus. Les lecteurs vérifient les lots des versions.
import { readFileSync, mkdirSync, writeFileSync } from 'node:fs';
import { ressources as ville } from '../ressources.mjs';
import { ressources as toits } from '../jeux/relais/ressources.mjs';
import { ressources as soin } from '../jeux/soin/ressources.mjs';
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
for (const [jeu, chemin, lot] of [['catastrophes','catastrophes',ville],['relais','jeux/relais/relais',toits],['soin','jeux/soin/soin',soin]]) {
  const {fichiers} = JSON.parse(lire(chemin+'/fichiers.json'));
  for (const nom of fichiers) {
    if (nom === 'sortie.html') continue;
    copier(jeu+'/'+nom, lot.get(nom) ?? lire(chemin+'/'+nom));
  }
}
copier('index.html', lire('vitrine/index.html'));
for (const image of ['accueil.png','relais.jpg','soin.png']) copier(image,lire('images/'+image));
copier('licence.txt', lire('LICENSE'));
copier('sons.txt', lire('catastrophes/CREDITS-SONS.md'));
if (inventaire.digest('hex') !== '95768143dda8144593d4be0b958b15add1780fee3b4629a23beaf2ea2c200ed8')
  throw Error('Le site diffère de la version relue.');
