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
assert.equal(inventaire.length,343);
assert.equal(createHash("sha256").update(inventaire.join("\n")+"\n").digest("hex"),
  "c1e9948d6756203a07ac423bfa351fc7f2e7f6764ee7b4ea69272ed31e72da07");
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
  for (const [selecteur,nom] of [[".disponible:not(.web)",lang==="fr"?"Dans l’app":"In the app"], [".disponible.web",lang==="fr"?"En ligne uniquement":"Online only"]]) {
    const liste = await page.locator(selecteur).allTextContents();
    assert.deepEqual(liste, Array(5).fill(nom));
  }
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

// L'horloge avance à pas fixe. Le jeu reçoit des événements de clavier
// et de pointeur. On ne lit ni ne modifie les variables de la partie.
async function jouer(nom) {
  const {contexte,page,erreurs}=await ouvrir("fr-FR",920,692);
  await page.addInitScript(()=>{
    let tic=0,prochaine;
    window.requestAnimationFrame=f=>{prochaine=f; return 1};
    window.suite=()=>{tic+=50; prochaine(tic)};
  });
  await page.locator("#"+nom).click();
  await page.waitForURL(base+"exemples/"+nom+".html*");
  await page.evaluate(()=>suite());
  const aide=await page.locator("#aide").innerText();
  assert.equal(!aide.includes("flèches"),nom==="perles-jumelles");
  assert(await page.evaluate(()=>document.querySelector("footer").getBoundingClientRect().bottom<=innerHeight+1));
  await page.keyboard.press("Escape");
  assert.equal(await page.locator("dialog h2").innerText(),"En pause");
  await page.locator("#reprendre").click();
  await page.evaluate(()=>suite());
  if(nom==="col-de-braise") {
    const instantanes=await page.evaluate(()=>{
      // Le code physique de la touche reste le même quand sa lettre change.
      const essai=(code,key)=>{
        dispatchEvent(new KeyboardEvent("keydown",{code:"KeyR",key:"r"}));
        suite();
        const appui=(type,c,k)=>dispatchEvent(new KeyboardEvent(type,{code:c,key:k}));
        appui("keydown","Space"," ");
        suite();
        appui("keyup","Space"," ");
        appui("keydown",code,key);
        for(let i=0;i<8;i++)suite();
        appui("keyup",code,key);
        return [document.querySelector("canvas").toDataURL(),Number(document.querySelector("output").textContent),document.querySelector("#aide").textContent];
      };
      const a=essai("KeyA","a"),q=essai("KeyA","q"),gauche=essai("ArrowLeft","ArrowLeft");
      const d=essai("KeyD","d"),droite=essai("ArrowRight","ArrowRight");
      const w=essai("KeyW","w"),z=essai("KeyW","z"),haut=essai("ArrowUp","ArrowUp");
      const bas=essai("ArrowDown","ArrowDown"),s=essai("KeyS","s");
      return [a[0]===q[0]&&q[0]===gauche[0],d[0]===droite[0],a[0]!==d[0],
        w[1]===z[1]&&w[1]===haut[1],s[1]===bas[1],haut[1]>d[1]&&d[1]>bas[1],
        q[2].includes("ZQSD"),w[2].includes("WASD")];
    });
    assert.deepEqual(instantanes,Array(8).fill(true));
  }
  if(nom==="averse") {
    const canevas=await page.locator("canvas").boundingBox();
    for(const [visage,parapluie] of [[0,0],[1,1],[2,2],[0,1],[1,2],[2,0]]) {
      for(const [x,y] of [[visage,120],[parapluie,412]]) {
        await page.mouse.click(canevas.x+(x+.5)*canevas.width/3,canevas.y+y*canevas.height/540);
        await page.evaluate(()=>suite());
      }
    }
    await page.evaluate(()=>{for(let i=0;i<82&&!document.querySelector("dialog").open;i++)suite();});
    assert.equal(await page.locator("dialog h2").innerText(),"Bravo !");
  } else {
    for(const gagner of [false,true]) {
      await page.keyboard.press("r");
      await page.evaluate(({course,gagner})=>{
        let cible=50,metres=0,d=0,points=0,tour=0,precedent=-1;
        const etat=[false,false],touches=["Space","Enter"];
        suite();
        for(let i=0;i<660&&!document.querySelector("dialog").open;i++){
          const appuis=[];
          if(course){
            if(!i||(gagner&&metres>=cible)){appuis.push(0);if(i)cible+=100;}
          }else if(!i||(gagner&&tour!==precedent)){
            const a=(tour*5+1)%7<4,b=(tour*3+4)%8<4;
            [a,b].forEach((x,k)=>{if(x!==etat[k]){appuis.push(k);etat[k]=x}});
            precedent=tour;
          }
          const jouer=type=>appuis.forEach(k=>dispatchEvent(new KeyboardEvent(type,{code:touches[k],key:k?"Enter":" "})));
          jouer("keydown"); suite(); jouer("keyup");
          const score=Number(document.querySelector("output").textContent);
          if(course) metres+=score/3.6*.05;
          else if((d+=.05*(142+10*points))>316){d=0;tour++;points=score;}
        }
      },{course:nom==="col-de-braise",gagner});
      assert.equal(await page.locator("dialog h2").innerText(),gagner?"Bravo !":"Essaie encore");
      if(!gagner)await page.locator("#reprendre").click();
    }
  }
  await page.locator("#quitter").click();
  await page.waitForURL(base+"?lang=fr#"+nom);
  assert.deepEqual(erreurs,[]);
  console.log(nom,"victoire, pause, reprise et retour",aide);
  await contexte.close();
}

async function salon() {
  const {contexte,page,erreurs}=await ouvrir("fr-FR",720,450);
  await page.goto(base+"soin/soin.html?fige",{timeout:110000});
  await page.waitForFunction(()=>window.__pret===true);
  assert.equal(await page.locator("#progres").evaluate(e=>e.value),0);
  assert.match(await page.locator("#suite").innerText(),/pinceau rose/);
  await page.mouse.click(154,331);
  assert.match(await page.locator("#suite").innerText(),/mousser/);
  for (const outil of ["mousse","eponge"]) {
    for(const [x,y] of [[-.1,.55],[-.68,-.02],[.50,-.33],[-.3,-.62]]) {
      await page.evaluate(([outil,x,y])=>{
        window.__scene.jouer(outil,[[x-.10,y-.03],[x+.10,y+.03],[x-.08,y+.02]]);
      },[outil,x,y]);
    }
    if(outil==="mousse")await page.waitForFunction(()=>document.querySelector("#suite").textContent.includes("éponge"));
    else await page.waitForFunction(()=>document.querySelector("#progres").value===4);
  }
  assert.equal(await page.locator("#progres").evaluate(e=>e.max),4);
  await page.evaluate(()=>window.__scene.recentrer());
  assert.equal(await page.locator("#progres").evaluate(e=>e.value),0);
  await page.keyboard.press("Escape");
  await page.getByRole("button",{name:"Retour à la galerie"}).click();
  await page.waitForURL(base+"?lang=fr#soin");
  assert.deepEqual(erreurs,[]);
  console.log("Salon · pinceau, quatre taches lavées par gestes d’établi, remise à zéro, sortie");
  await contexte.close();
}
try{
  navigateur=await chromium.launch({channel:"chrome",args:["--mute-audio","--use-angle=swiftshader","--enable-unsafe-swiftshader"]});
  await creer("fr-FR",390);
  await creer("en-US",1180);
  for(const exemple of ["col-de-braise","perles-jumelles","averse"])await jouer(exemple);
  await salon();
}finally{
  await navigateur?.close();
  serveur.closeAllConnections();
  serveur.close();
}
