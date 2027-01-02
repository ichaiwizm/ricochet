import {test} from "node:test";
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {message} from "./message.mjs";
import {retour} from "./retour.mjs";
import {interpreter,lecteur} from "../programmes/lire.mjs";
const lire=f=>readFileSync(new URL("../"+f,import.meta.url),"utf8");

for(const [langue,fichier] of [["fr","README.md"],["en","README.en.md"]]){
  test("Message unique du dépôt et de la galerie en "+langue,()=>{
    const modele=message("  ",langue);
    const bloc=lire(fichier).split("```text\n")[1]?.split("\n```")[0];
    // La branche d’essai donne son propre ZIP.
    assert.equal(bloc?.replace(/refs\/heads\/essai[-a-z]*\.zip/,"refs/heads/main.zip"),modele);
    assert.ok(modele.includes("programmes/agent.md")&&modele.includes("index.html"));
    assert.ok(modele.includes("https://github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip"));
    // Le message conduit jusqu’au jeu en ligne sans contourner l’accord.
    const attendus=langue==="en"
      ? ["format 2","creator name","my rights","will be public","Submit once","without resubmitting","link to play","update or remove","Never display my private key"]
      : ["format 2","pseudonyme","mes droits","seront publics","une seule fois","sans renvoyer","lien pour jouer","mettre à jour ou retirer","N’affiche jamais ma clé privée"];
    for(const phrase of attendus)assert.ok(modele.includes(phrase),phrase);
    assert.ok(modele.length<1300);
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
test("Les treize accès de la galerie ont chacun un menu",()=>{
  const accueil=lire("vitrine/index.html");
  assert.equal(accueil.match(/<a data-jeu\b/g)?.length,13);
  for(const dossier of ["catastrophes","jeux/cube/cube","jeux/relais/relais","jeux/soin/soin","jeux/promenades/scene","jeux/marteau/marteau","jeux/village/scene"]){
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
    const fin=["Windows-x64.exe","macOS.dmg"][i];
    assert.equal(url,"https://github.com/ichaiwizm/ricochet/releases/download/application-5/Ricochet-Public-5-"+fin);
    for(const doc of modeEmploi){
      assert.ok(doc.indexOf(url)>0 && doc.indexOf(url)<doc.indexOf("images/tour.gif"));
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

test("Les douze cartes disent où l’on joue, dans l’application ou dans le navigateur", () => {
  const cartes = [...lire("vitrine/index.html").matchAll(/<a data-jeu id="([a-z-]+)"[^>]*>([\s\S]*?)<\/a>/g)];
  const dansApp = new Set();
  assert.equal(cartes.length,12);
  for (const [,id,html] of cartes) {
    assert.equal((html.match(/class="disponible/g) || []).length,1);
    if (html.includes('data-en="In the app">Dans l’app')) dansApp.add(id);
    else assert.ok(html.includes('data-en="In your browser">Dans le navigateur'),id);
  }
  assert.equal(dansApp.size,10);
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
