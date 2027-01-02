import {test} from "node:test";
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {message} from "./message.mjs";
import {retour} from "./retour.mjs";
import {PAGES,partager,modules,precharger} from "./tete.mjs";
import {interpreter,lecteur} from "../programmes/lire.mjs";
const lire=f=>readFileSync(new URL("../"+f,import.meta.url),"utf8");

for(const [langue,fichier] of [["fr","README.md"],["en","README.en.md"]]){
  test("Message unique du dépôt et de la galerie en "+langue,()=>{
    const modele=message("  ",langue);
    const bloc=lire(fichier).split("```text\n")[1]?.split("\n```")[0];
    // La branche d’essai donne son propre ZIP.
    assert.equal(bloc?.replace(/refs\/heads\/essai[-a-z]*\.zip/,"refs/heads/main.zip"),modele);
    assert.ok(modele.includes("programmes/agent.md")&&modele.includes(langue==="en"?"my-game.html":"mon-jeu.html"));
    assert.ok(modele.includes("https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip"));
    // Le message conduit jusqu’au jeu en ligne sans contourner l’accord.
    const attendus=langue==="en"
      ? ["single .ricochet file","https://ricochet-jeux.pages.dev/?lang=en#publier","creator name","my rights","will be public","Submit once","without resubmitting","link to play","update or remove","Never display my private key"]
      : ["seul fichier .ricochet","https://ricochet-jeux.pages.dev/?lang=fr#publier","pseudonyme","mes droits","seront publics","une seule fois","sans renvoyer","lien pour jouer","mettre à jour ou retirer","N’affiche jamais ma clé privée"];
    for(const phrase of attendus)assert.ok(modele.includes(phrase),phrase);
    assert.doesNotMatch(modele,/format \d/);
    assert.ok(modele.length<3100);
    assert.ok(message("L’été & les pommes",langue).includes("L’été & les pommes"));
  });
}
test("Le retour requiert un menu unique et n’altère pas le lecteur autonome",()=>{
  assert.throws(()=>retour("","cube"));
  assert.throws(()=>retour("","../cube"));
  const jeu=interpreter(Buffer.from(lire("programmes/exemples/averse-3.ricochet")));
  const fichier=lecteur(jeu);
  assert.doesNotMatch(fichier,/versLaGalerie/);
  const site=retour(fichier,"averse",true);
  assert.match(site,/Retour à la galerie/);
  assert.match(site,/Back to games/);
  assert.equal(lecteur(jeu),fichier);
  assert.throws(()=>retour(fichier+fichier,"averse",true));
});
test("Les vingt-neuf accès de la galerie ont chacun un menu",()=>{
  const accueil=lire("vitrine/index.html");
  assert.equal(accueil.match(/<a data-jeu\b/g)?.length,29);
  for(const dossier of ["catastrophes","jeux/cube/cube","jeux/relais/relais","jeux/soin/soin","jeux/promenades/scene","jeux/marteau/marteau","jeux/village/scene","jeux/ruelle/scene","jeux/chut/chut","jeux/petits-mondes/scene","jeux/convoi/convoi","jeux/lanternes/scene","jeux/atelier/atelier","jeux/renard/scene","jeux/pasteques/pasteques"]){
    const edition=retour(lire(dossier+"/commandes.js"),"test");
    assert.equal(edition.match(/Retour à la galerie/g)?.length,1);
  }
  for(const nom of ["col-de-braise","perles-jumelles","averse"]){
    const jeu=interpreter(Buffer.from(lire("programmes/exemples/"+nom+"-3.ricochet")));
    assert.equal(retour(lecteur(jeu),nom,true).match(/Retour à la galerie/g)?.length,1);
  }
});

test("Les téléchargements et leurs empreintes sont identiques dans les deux langues",()=>{
  const page=lire("vitrine/index.html");
  const modeEmploi=["README.md","README.en.md"].map(lire);
  const cibles=Array.from(page.matchAll(/<a class="obtenir" href="([^"]+)">[\s\S]*?<code>([0-9a-f]{64})<\/code>/g));
  assert.equal(cibles.length,2);
  assert.notEqual(cibles[0][2],cibles[1][2]);
  for(const [i,[,url,somme]] of cibles.entries()){
    const fin=["6.2/Ricochet-Public-6.2-Windows-x64.exe","6/Ricochet-Public-6-macOS.dmg"][i];
    assert.equal(url,"https://github.com/ichaiwizm/ricochet/releases/download/application-"+fin);
    for(const doc of modeEmploi){
      assert.ok(doc.indexOf(url)>0 && doc.indexOf(url)>doc.indexOf("images/vignettes/perles-jumelles.webp"));
      assert.ok(doc.includes(somme));
      assert.ok(doc.includes("WebView2") && doc.includes("macOS 15"));
    }
  }
  for(const nom of ["mac","windows"]){
    for(const langue of ["",".en"]){
      const fichier="images/"+nom+langue+".svg";
      assert.ok(modeEmploi[langue?1:0].includes(fichier));
      assert.doesNotMatch(lire(fichier),/<script|href=|onload=/i);
    }
  }
});

test("La page montre les jeux, puis la création, puis l’application", () => {
  const page=lire("vitrine/index.html"), cartes=[...page.matchAll(/<a data-jeu id="([a-z-]+)" href="([^"]+)"/g)];
  assert.equal(cartes.length,28);
  assert.deepEqual(cartes[1].slice(1),["jour","lanternes/index.html?jour"]);
  assert.deepEqual(cartes[0].slice(1),["catastrophes","catastrophes/catastrophes.html?jouer=premier-caillou"]);
  assert.ok(lire("catastrophes/jeu/defis.js").includes('"premier-caillou"'));
  const place=x=>{ const i=page.indexOf(x,page.indexOf("<main>")); assert.ok(i>0,x); return i; };
  assert.ok(place('id="perles-jumelles"')<place('<section id="creation"') && place('<section id="creation"')<place('<section id="app"'));
  // La signature se dit là où l’on télécharge, jamais avant.
  assert.ok(page.indexOf("Pas encore signée")>place('class="obtenir"'));
  for(const doc of ["README.md","README.en.md"].map(lire))assert.ok(doc.indexOf("images/tour.webp")<doc.indexOf("```text") && doc.indexOf("```text")<doc.indexOf(".dmg"));
});
test("Chaque jeu a son aperçu quand on partage son lien",()=>{
  const page=lire("vitrine/index.html"), cartes=[...page.matchAll(/<a data-jeu id="([a-z-]+)" href="([^"?]+)/g)];
  for(const [,carte,href] of cartes){
    const id=carte==="jour" ? "lanternes" : carte; // Le ricochet du jour ouvre La descente aux lanternes.
    assert.ok(PAGES[id].chemin.startsWith(href),id);
    const tete=partager('<meta charset="utf-8">',id);
    assert.match(tete,/og:title/);
    assert.ok(readFileSync(new URL("../images/partage/"+id+".jpg",import.meta.url)).length<300000,id);
  }
  assert.throws(()=>partager("<title>x</title>","cube"));
});
test("Les modules d’une page sont demandés d’avance sans en inventer",()=>{
  const fichiers={"a.js":'import { b } from "./b/b.js";\nimport * as T from "three";',"b/b.js":"export * from '../c.js';","c.js":"const x = 'import y from \"./d.js\"';","v/three.js":"import{q}from'./q.js';","v/q.js":""};
  const page='<head><script type="importmap">{"imports":{"three":"./v/three.js"}}</script></head><script type="module" src="./a.js"></script>';
  assert.deepEqual(modules(page,n=>fichiers[n]).sort(),["a.js","b/b.js","c.js","v/q.js","v/three.js"]);
  const faite=precharger(page,["a.js"],["x.json"]);
  assert.match(faite,/<link rel="modulepreload" href="\.\/a\.js">\n<link rel="preload" as="fetch" crossorigin href="\.\/x\.json">\n/);
  // Un module demandé avant la carte la rend inutilisable, où que la page la pose.
  for(const p of [page,"<head></head><body>"+page.slice(6).replace("</head>","")])assert.ok(precharger(p,["a.js"]).indexOf("importmap")<precharger(p,["a.js"]).indexOf("modulepreload"));
  assert.match(precharger("<head></head>",["a.js"]),/modulepreload.*\n<\/head>/);
});
test("Les deux entrées pour les agents mènent au même guide", () => {
  for (const fichier of ["AGENTS.md", "llms.txt"]) {
    const texte = lire(fichier);
    assert.ok(texte.length < 1100);
    for (const nom of ["programmes/agent.md", "programmes/README.md", "CONTRIBUTING.md"]) {
      assert.ok(texte.includes(nom) && lire(nom).length);
    }
  }
});
test("Le guide de l’agent va de l’installation au retrait sans montrer de clé", () => {
  const guide=lire("programmes/agent.md");
  const etapes=["node --version","mon-jeu.ricochet","lire.mjs mon-jeu.ricochet apercu.html","Pose une seule question","--droits","ne renvoie","etat NUMERO","Mettre à jour","retirer NUMERO --confirmer","ne l’affiche pas"];
  let rang=-1;
  for(const etape of etapes){
    const suivant=guide.indexOf(etape,rang+1);
    assert.ok(suivant>rang,etape);
    rang=suivant;
  }
  assert.ok(!/[A-Za-z0-9_-]{43}/.test(guide));
});
test("Tout ce qu’un lot contient est servi, rien ne manque à l’ouverture",()=>{
  for(const [dossier,liste] of [["","catastrophes"],["jeux/relais/","jeux/relais/relais"],["jeux/soin/","jeux/soin/soin"],["jeux/cube/","jeux/cube/cube"],["jeux/promenades/","jeux/promenades/scene"],["jeux/marteau/","jeux/marteau/marteau"],["jeux/village/","jeux/village/scene"],["jeux/ruelle/","jeux/ruelle/scene"],["jeux/chut/","jeux/chut/chut"],["jeux/petits-mondes/","jeux/petits-mondes/scene"],["jeux/convoi/","jeux/convoi/convoi"],["jeux/atelier/","jeux/atelier/atelier"],["jeux/renard/","jeux/renard/scene"],["jeux/pasteques/","jeux/pasteques/pasteques"]]){
    const servis=new Set(JSON.parse(lire(liste+"/fichiers.json")).fichiers);
    const plan=JSON.parse(lire(dossier+"ressources.json"));
    for(const [nom] of plan.contenus??Object.values(plan.lots).flatMap(l=>l.contenus))assert.ok(servis.has(nom),liste+"/"+nom);
  }
});
