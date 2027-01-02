import { retour } from "./retour.mjs";
import { PAGES, partager, modules, precharger } from "./tete.mjs";
import { interpreter, lecteur } from "../programmes/lire.mjs";
// Ne servir que les inventaires relus. Les lecteurs vérifient les lots des versions.
import { readFileSync, mkdirSync, writeFileSync } from 'node:fs';
import { ressources as ville } from '../ressources.mjs';
import { ressources as toits } from '../jeux/relais/ressources.mjs';
import { ressources as soin } from '../jeux/soin/ressources.mjs';
import { ressources as jardins } from '../jeux/cube/ressources.mjs';
import { ressources as promenades } from '../jeux/promenades/ressources.mjs';
import { ressources as etabli } from '../jeux/marteau/ressources.mjs';
import { ressources as village } from '../jeux/village/ressources.mjs';
import { ressources as ruelle } from '../jeux/ruelle/ressources.mjs';
import { ressources as maison } from '../jeux/chut/ressources.mjs';
import { ressources as mondes } from '../jeux/petits-mondes/ressources.mjs';
import { ressources as vallee } from '../jeux/convoi/ressources.mjs';
import { ressources as table } from '../jeux/atelier/ressources.mjs';
import { ressources as renard } from '../jeux/renard/ressources.mjs';
import { ressources as route } from '../jeux/pasteques/ressources.mjs';
import { film } from './film.mjs';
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
for (const [jeu, chemin, lot] of [['catastrophes','catastrophes',ville],['relais','jeux/relais/relais',toits],['soin','jeux/soin/soin',soin],['cube','jeux/cube/cube',jardins],['promenades','jeux/promenades/scene',promenades],['marteau','jeux/marteau/marteau',etabli],['village','jeux/village/scene',village],['ruelle','jeux/ruelle/scene',ruelle],['chut','jeux/chut/chut',maison],['petits-mondes','jeux/petits-mondes/scene',mondes],['convoi','jeux/convoi/convoi',vallee],['lanternes','jeux/lanternes/scene',new Map()],['atelier','jeux/atelier/atelier',table],['renard','jeux/renard/scene',renard],['pasteques','jeux/pasteques/pasteques',route]]) {
  const {fichiers} = JSON.parse(lire(chemin+'/fichiers.json'));
  for (const nom of fichiers) {
    if (nom === 'sortie.html') continue;
    const original=lot.get(nom) ?? lire(chemin+'/'+nom);
    const principale={catastrophes:'catastrophes.html',relais:'relais.html',soin:'soin.html',cube:'cube.html',promenades:'promenade.html',marteau:'marteau.html',village:'visite.html',ruelle:'visite.html',chut:'chut.html','petits-mondes':'visite.html',convoi:'convoi.html',lanternes:'index.html',atelier:'atelier.html',renard:'visite.html',pasteques:'pasteques.html'}[jeu];
    if(nom===principale){
      // Catastrophes choisit ses briques en marchant : toutes celles de l'inventaire partent d'avance.
      const plus=jeu==='catastrophes'?fichiers.filter(f=>/^(?!langues|vendor|commandes).*\.js$/.test(f)):[];
      const page=precharger(original.toString(),modules(original.toString(),f=>(lot.get(f)??lire(chemin+'/'+f)).toString(),plus),jeu==='catastrophes'?['vendor/rapier.bin','formes/meteores.bin']:[]);
      if(jeu==='promenades'){
        copier(jeu+'/'+nom,page);
        for(const lieu of ['estuaire','postier','rouages'])copier(jeu+'/'+lieu+'.html',partager(page,lieu));
      }else if(jeu==='village'){
        copier(jeu+'/'+nom,partager(page,jeu));
        copier(jeu+'/marees.html',partager(page,'marees'));
      }else if(jeu==='petits-mondes'){
        copier(jeu+'/'+nom,page);
        for(const monde of ['comete','alpin','phare','embruns','remise','traverse','lisiere'])copier(jeu+'/'+monde+'.html',partager(page,monde));
      }else copier(jeu+'/'+nom,partager(page,jeu));
      continue;
    }
    copier(jeu+'/'+nom, nom==='commandes.js'?retour(original.toString(),jeu):original);
  }
}
copier('index.html',partager(lire('vitrine/index.html').toString(),'accueil'));
for(const page of ['atelier.mjs','message.mjs','du-jour.mjs'])copier(page,lire('vitrine/'+page));
for(const nom of Object.keys(PAGES).filter(n=>n!=='accueil')){
  copier('vignettes/'+(nom==='cube'?'jardins':nom)+'.webp',lire('images/vignettes/'+(nom==='cube'?'jardins':nom)+'.webp'));
  copier('partage/'+nom+'.jpg',lire('images/partage/'+nom+'.jpg'));
}
for (const image of ['accueil.png','relais.jpg','soin.png','jardins.png','estuaire.jpg','postier.jpg','rouages.jpg','marteau.jpg','village.jpg','ruelle.jpg','chut.jpg']) copier(image,lire('images/'+image));
for(const image of ['application.webp','application.en.webp'])copier(image,lire('images/'+image));
copier('vignettes/decouvrir.webp',lire('images/vignettes/decouvrir.webp'));
copier('partage/ricochet.mp4',film);
copier('licence.txt', lire('LICENSE'));
for (const licence of ["Emscripten","libcxx","libcxxabi","compiler-rt","libunwind","musl"]) {
  const fichier="LICENCES/"+licence+".txt";
  for (const jeu of ["promenades","village","ruelle","petits-mondes","renard"]) copier(jeu+"/"+fichier,lire("jeux/"+jeu+"/"+fichier));
}
copier("promenades/prises.json",lire("jeux/promenades/scene/sources/escales/estuaire/prises.json"));
for (const licence of ["Jolt","AgX","SADIE-II","SADIE-II-mention","Emscripten","libcxx","libcxxabi","compiler-rt","libunwind","musl"]) {
  const fichier="LICENCES/"+licence+".txt";
  copier("marteau/"+fichier,lire("jeux/marteau/"+fichier));
}
copier("marteau/prises.json",lire("jeux/marteau/sources/prises.json"));
for (const licence of ["SADIE-II","SADIE-II-mention","Emscripten","libcxx","libcxxabi","compiler-rt","libunwind","musl"]) {
  const fichier="LICENCES/"+licence+".txt";
  copier("chut/"+fichier,lire("jeux/chut/"+fichier));
}
for (const licence of ["Jolt","meshoptimizer","mouvements","SADIE-II","SADIE-II-mention","Emscripten","libcxx","libcxxabi","compiler-rt","libunwind","musl"]) {
  const fichier="LICENCES/"+licence+".txt";
  copier("convoi/"+fichier,lire("jeux/convoi/"+fichier));
}
for (const licence of ["Jolt","meshoptimizer","SADIE-II","SADIE-II-mention","Emscripten","libcxx","libcxxabi","compiler-rt","libunwind","musl"]) {
  const fichier="LICENCES/"+licence+".txt";
  copier("atelier/"+fichier,lire("jeux/atelier/"+fichier));
}
for (const licence of ["Jolt","meshoptimizer","Emscripten","libcxx","libcxxabi","compiler-rt","libunwind","musl"]) {
  const fichier="LICENCES/"+licence+".txt";
  copier("pasteques/"+fichier,lire("jeux/pasteques/"+fichier));
}
copier('sons.txt', lire('catastrophes/CREDITS-SONS.md'));
for(const nom of ['col-de-braise','averse','perles-jumelles']){
  const jeu = interpreter(lire('programmes/exemples/'+nom+'-3.ricochet'));
  copier('exemples/'+nom+'.html', partager(retour(lecteur(jeu),nom,true),nom));
  copier(nom+'.png',lire('images/'+nom+'.png'));
}
if (inventaire.digest('hex') !== '351072d7eb54542715f67629831376d8a5191f2085e2f643fde2fb49d49e2b29')
  throw Error('Le site diffère de la version relue.');
