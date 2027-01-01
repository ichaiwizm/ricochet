// Ne servir que les deux inventaires relus. Les lecteurs vérifient les lots des versions.
import { readFileSync, mkdirSync, writeFileSync } from 'node:fs';
import { ressources as ville } from '../ressources.mjs';
import { ressources as toits } from '../jeux/relais/ressources.mjs';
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
for (const [jeu, chemin, lot] of [['catastrophes','catastrophes',ville],['relais','jeux/relais/relais',toits]]) {
  const {fichiers} = JSON.parse(lire(chemin+'/fichiers.json'));
  for (const nom of fichiers) {
    if (nom === 'sortie.html') continue;
    copier(jeu+'/'+nom, lot.get(nom) ?? lire(chemin+'/'+nom));
  }
}
copier('index.html', lire('vitrine/index.html'));
for (const image of ['accueil.png','relais.jpg']) copier(image,lire('images/'+image));
copier('licence.txt', lire('LICENSE'));
copier('sons.txt', lire('catastrophes/CREDITS-SONS.md'));
if (inventaire.digest('hex') !== '5b3196275ef080b8c8253a7cf74abcfd99470f1dcc11e0b8c6081d47bd976c5b')
  throw Error('Le site diffère de la version relue.');
