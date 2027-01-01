import { chromium } from "playwright-core";
import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { strict as assert } from "node:assert";
import { interpreter, lecteur } from "../../programmes/lire.mjs";

const b = await chromium.launch({channel:"chrome",args:["--mute-audio"]});
async function jouer(nom, gagner) {
  const contenu = readFileSync("programmes/exemples/"+nom+"-3.ricochet");
  const fichier = resolve("site","exemples",nom+".html");
  assert.equal(readFileSync(fichier,"utf8"),lecteur(interpreter(contenu)));
  const p = await b.newPage({offline:true});
  p.setDefaultTimeout(15000);
  const erreurs = [];
  p.on("pageerror", e=>erreurs.push(e.message));
  p.on("request", r=>{if(r.url()!==pathToFileURL(fichier).href)erreurs.push(r.url())});
  await p.addInitScript(()=>{
    let t=0, fn;
    window.requestAnimationFrame = f => {fn=f;return 1};
    window.suite = ()=>{t+=50;fn(t)};
  });
  await p.goto(pathToFileURL(fichier).href);
  await p.evaluate(()=>window.suite());
  await p.keyboard.press("Escape");
  await p.locator("#reprendre").click();
  await p.evaluate(()=>window.suite());
  if(nom==="averse"){
    const c=await p.locator("canvas").boundingBox();
    for(const [qui,quoi] of [[0,0],[1,1],[2,2],[0,1],[1,2],[2,0]]){
      for(const [x,y] of [[qui,120],[quoi,412]]){
        await p.mouse.click(c.x+(x+.5)*c.width/3,c.y+y*c.height/540);
        await p.evaluate(()=>window.suite());
        assert.equal(await p.locator("dialog").isVisible(),false);
      }
    }
    await p.evaluate(()=>{for(let i=0;i<82 && !document.querySelector("dialog").open;i++)window.suite()});
  }else{
    await p.evaluate(({course,gagner})=>{
      const etat=[false,false], touches=["Space","Enter"];
      let metres=0,cible=50,tour=0,precedent=-1,distance=0,points=0;
      for(let i=0;i<650&&!document.querySelector("dialog").open;i++){
        const clics=[];
        if(course){
          if(!i || (gagner && metres>=cible)){
            clics.push(0);
            if(i)cible+=100;
          }
        }else if(!i || (gagner && tour!==precedent)){
          const positions=[(tour*5+1)%7<4,(tour*3+4)%8<4];
          positions.forEach((v,k)=>{if(v!==etat[k]){clics.push(k);etat[k]=v}});
          precedent=tour;
        }
        const envoyer=type=>clics.forEach(k=>dispatchEvent(new KeyboardEvent(type,{code:touches[k],key:k?"Enter":" "})));
        envoyer("keydown");
        window.suite();
        envoyer("keyup");
        const score=+document.querySelector("output").textContent;
        if(course)metres+=score/3.6*.05;
        else{
          distance+=.05*(142+10*points);
          if(distance>316){distance=0;tour++;points=score}
        }
      }
    },{course:nom==="col-de-braise",gagner});
  }
  const fin=await p.locator("h2").innerText();
  assert.equal(fin,gagner?"Bravo !":"Essaie encore");
  await p.locator("#quitter").click();
  assert.equal(await p.locator("output").innerText(),"Partie terminée");
  assert.deepEqual(erreurs,[]);
  console.log(nom,fin,"Pause, reprise, sortie et absence de réseau vérifiées");
  await p.close();
}
try{
  const galerie=await b.newPage({offline:true});
  await galerie.goto(pathToFileURL(resolve("site","index.html")).href);
  for(const nom of ["col-de-braise","perles-jumelles","averse"]){
    await galerie.locator('a[href="exemples/'+nom+'.html"]').click();
    await galerie.locator("canvas").first().waitFor();
    await galerie.goBack();
  }
  await galerie.close();
  for(const nom of ["col-de-braise","perles-jumelles","averse"]){
    await jouer(nom,true);
    if(nom!=="averse")await jouer(nom,false);
  }
}finally{await b.close()}
