// Test de la galerie telle qu'assemblée, avec un profil vierge par langue.
import { chromium } from "playwright-core";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { once } from "node:events";
import { createHash } from "node:crypto";
import { createServer } from "node:http";
import { extname } from "node:path";

const mime = {
  html:"text/html; charset=utf-8", js:"text/javascript", mjs:"text/javascript",
  css:"text/css", jpg:"image/jpeg", png:"image/png", webp:"image/webp",
  json:"application/json", wasm:"application/wasm", wav:"audio/wav",
  mp3:"audio/mpeg", glb:"model/gltf-binary", txt:"text/plain",
};
const fichiers = new Map();
// Le premier assemblage indique aussi quand chaque téléchargement commence.
const inventaire=readFileSync("inventaire.txt","utf8").trim().split(/\r?\n/)
  .filter(ligne=>!ligne.startsWith("Téléchargement des ressources "));
assert.equal(inventaire.length,342);
assert.equal(createHash("sha256").update(inventaire.join("\n")+"\n").digest("hex"),
  "f3886fb82d76908b0b3295b6f4da3e040765004c93f5104cb8a7933f45d2e1b5");
for(const ligne of inventaire){
  assert.match(ligne,/^[a-f0-9]{64} [a-zA-Z0-9._/-]+$/);
  const [empreinte,nom] = ligne.split(" ");
  assert.match(nom,/^[A-Za-z0-9._/-]+$/);
  assert(!nom.split("/").some(partie=>["",".",".."].includes(partie)));
  const corps = readFileSync("site/"+nom);
  assert.equal(createHash("sha256").update(corps).digest("hex"),empreinte);
  fichiers.set("/ricochet/"+nom, {corps, type:mime[extname(nom).slice(1)] || "application/octet-stream"});
}
const serveur = createServer((requete,reponse)=>{
  const chemin = requete.url.split("?")[0];
  const f = fichiers.get(chemin === "/ricochet/" ? "/ricochet/index.html" : chemin);
  if (!f || requete.method !== "GET") return reponse.writeHead(404).end();
  reponse.writeHead(200, {"Content-Type":f.type, "X-Content-Type-Options":"nosniff","Cache-Control":"no-store"});
  reponse.end(f.corps);
});
serveur.listen(0,"127.0.0.1");
await once(serveur,"listening");
const origine = "http://127.0.0.1:"+serveur.address().port;
const base = origine+"/ricochet/";
let navigateur;
async function ouvrir(locale,width,height) {
  const contexte=await navigateur.newContext({locale, viewport:{width,height}, serviceWorkers:"block"});
  await contexte.grantPermissions(["clipboard-read","clipboard-write"],{origin:origine});
  const erreurs=[];
  await contexte.route("**/*",route=>{
    const url=route.request().url();
    if(url.startsWith(base))return route.continue();
    erreurs.push("Accès hors galerie");
    return route.abort();
  });
  const page=await contexte.newPage();
  page.setDefaultTimeout(75000);
  page.on("pageerror",err=>erreurs.push(err.name));
  page.on("response",r=>{if(!r.ok())erreurs.push(r.status())});
  await page.goto(base);
  return {contexte,page,erreurs};
}
async function creer(locale,largeur) {
  const {contexte,page,erreurs}=await ouvrir(locale,largeur,710);
  const lang=locale.slice(0,2);
  assert.equal(await page.locator("html").getAttribute("lang"),lang);
  assert.equal(await page.locator("a[data-jeu]").count(),11);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth <= innerWidth));
  assert.equal(await page.locator("button[data-idee]").count(),3);
  assert.equal(await page.locator(".systeme").count(),2);
  for (const [i,nom] of ["Windows-x64.zip","macOS.dmg"].entries()){
    const bloc=page.locator(".systeme").nth(i);
    const lien=bloc.locator("a.obtenir");
    assert.equal(await lien.getAttribute("href"),"https://github.com/ichaiwizm/ricochet/releases/download/application-4/Ricochet-Public-4-"+nom);
    assert((await lien.textContent()).includes(lang==="fr"?"Télécharger":"Download"));
    await bloc.locator("summary").click();
    assert.equal(await bloc.locator("li").count(),3);
    const empreinte=await bloc.locator("code").innerText();
    assert.match(empreinte,/^[a-f0-9]{64}$/);
    assert(await page.evaluate(()=>document.documentElement.scrollWidth <= innerWidth));
    console.log(locale,largeur,nom,empreinte);
    await bloc.locator("summary").click();
  }
  await page.locator("button[data-idee]").first().click();
  await page.locator("#copier").click();
  await page.waitForFunction(()=>document.querySelector("#resultat").textContent.trim());
  const message=await page.locator("#message").inputValue();
  const copie=await page.evaluate(()=>navigator.clipboard.readText());
  assert.equal(copie.replaceAll("\r\n","\n"),message);
  assert(message.includes(await page.locator("#idee").inputValue()));
  assert(message.includes("github.com/ichaiwizm/ricochet/archive/refs/heads/main.zip") && message.includes("index.html"));
  const idee="Papillons au vent & <bleu>";
  await page.locator("#idee").fill(idee);
  await page.locator("#langue").click();
  assert.equal(await page.locator("html").getAttribute("lang"),lang==="fr"?"en":"fr");
  assert((await page.locator("#message").inputValue()).includes(idee));
  await page.evaluate(()=>Object.defineProperty(navigator,"clipboard",{value:undefined}));
  await page.locator("#copier").click();
  await page.waitForFunction(()=>document.querySelector("#creation details").open);
  assert(await page.locator("#message").evaluate(m=>m.selectionEnd-m.selectionStart===m.value.length));
  assert.deepEqual(erreurs,[]);
  console.log(locale,largeur,"idée, copie, langue et sélection manuelle vérifiées");
  await contexte.close();
}
try{
  navigateur=await chromium.launch({channel:"chrome",args:["--mute-audio","--use-angle=swiftshader","--enable-unsafe-swiftshader"]});
  await creer("fr-FR",390);
  await creer("en-US",1180);

}finally{
  await navigateur?.close();
  serveur.closeAllConnections();
  serveur.close();
}
