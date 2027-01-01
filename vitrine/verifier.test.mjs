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
test("Les onze accès de la galerie ont chacun un menu",()=>{
  const accueil=lire("vitrine/index.html");
  assert.equal(accueil.match(/<a data-jeu\b/g)?.length,11);
  for(const dossier of ["catastrophes","jeux/cube/cube","jeux/relais/relais","jeux/soin/soin","jeux/promenades/scene"]){
    const edition=retour(lire(dossier+"/commandes.js"),"test");
    assert.equal(edition.match(/Retour à la galerie/g)?.length,1);
  }
  for(const nom of ["col-de-braise","perles-jumelles","averse"]){
    const jeu=interpreter(Buffer.from(lire("programmes/exemples/"+nom+"-3.ricochet")));
    assert.equal(retour(lecteur(jeu),nom,true).match(/Retour à la galerie/g)?.length,1);
  }
});
