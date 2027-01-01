import {chromium} from "playwright-core";
import assert from "node:assert/strict";
import {once} from "node:events";
import {servir} from "../../jeux/promenades/jouer.mjs";

const serveur=servir();
await once(serveur,"listening");
const origine="http://127.0.0.1:"+serveur.address().port;
const navigateur=await chromium.launch({
  channel:"chrome",args:["--mute-audio","--use-angle=swiftshader","--enable-unsafe-swiftshader"]
});

// Horloge pilotée. Le moteur calcule tous les pas. Durant les sauts de temps,
// le test omet uniquement les triangles intermédiaires, pas le dessin des indices.
function horloge(){
  let t,fn,rapide=false,cercles=[];
  window.requestAnimationFrame=f=>{fn=f;return 1;};
  const gl=WebGL2RenderingContext.prototype, dessin=gl.drawElements;
  gl.drawElements=function(...args){if(!rapide)dessin.apply(this,args);};
  const ctx=CanvasRenderingContext2D.prototype, arc=ctx.arc, effacer=ctx.clearRect;
  ctx.clearRect=function(...args){cercles=[];effacer.apply(this,args);};
  ctx.arc=function(x,y,...args){
    if(this.canvas.id==="points" && !cercles.some(p=>p.x===x && p.y===y))cercles.push({x,y});
    arc.call(this,x,y,...args);
  };
  window.suivre=(ms,rendre)=>{
    if(!t)t=performance.now();
    rapide=!rendre;
    do{
      const dt=Math.min(175,ms);
      t+=dt;
      fn(t);
      ms-=dt;
    }while(ms>0);
    rapide=false;
    const [titre,phrase]=document.getElementById("indication").children;
    return {titre:titre.textContent.replace(/\s+/g," "),phrase:phrase.textContent,cercles};
  };
  window.verifierDessin=()=>{
    const canvas=document.getElementById("vue"),gl=canvas.getContext("webgl2");
    const pixels=new Uint8Array(canvas.width*canvas.height*4);
    gl.readPixels(0,0,canvas.width,canvas.height,gl.RGBA,gl.UNSIGNED_BYTE,pixels);
    let visibles=0;
    for(let i=3;i<pixels.length;i+=4)if(pixels[i])visibles++;
    return gl.getError()===gl.NO_ERROR && visibles>pixels.length/75;
  };
}

async function partie(id){
  const erreurs=[];
  const p=await navigateur.newPage({viewport:{width:1092,height:686},serviceWorkers:"block"});
  p.setDefaultTimeout(45000);
  await p.route("**/*",route=>new URL(route.request().url()).origin===origine?route.continue():route.abort());
  p.on("pageerror",e=>erreurs.push(e.message));
  p.on("response",r=>{if(!r.ok())erreurs.push(r.url())});
  await p.addInitScript(horloge);
  await p.goto(origine+"/?lieu="+id);
  await p.locator("#gestes").waitFor();
  if(id==="estuaire"){
    // Vérifier le décodage sans sortie sonore ni droit au microphone.
    const n=await p.evaluate(async ()=>{
      const ctx=new OfflineAudioContext(1,1,48000);
      const base="./mondes/commun/sons/";
      const {sons}=await (await fetch(base+"sons.json")).json();
      let n=0;
      for(const groupe of Object.values(sons)){
        for(const v of groupe.variantes){
          const a=await (await fetch(base+v.fichier)).arrayBuffer();
          const b=await ctx.decodeAudioData(a);
          if(!(b.duration>0&&b.numberOfChannels>=1))throw Error(v.fichier);
          n++;
        }
      }
      return n;
    });
    assert.equal(n,37);
    console.log("Décodage des 37 bruitages hors ligne, son coupé");
  }
  let etat;
  async function avancer(ms=0,rendre=false){
    etat=await p.evaluate(([d,visible])=>{
      const r=window.suivre(d,visible);
      if(visible && !window.verifierDessin())throw Error("Rendu vide");
      return r;
    },[ms,rendre]);
    return etat;
  }
  async function cliquer(x,y,d){
    await p.mouse.click(x,y);
    return avancer(d);
  }
  const viser=(r,d)=>{assert.ok(r,JSON.stringify(etat));return cliquer(r.x,r.y,d)};
  const toucher=(x,y,d=1000)=>cliquer(x-4,y-30,d);
  async function tourner(){
    await p.getByRole("button",{name:"Demi-tour"}).click();
    await avancer(2000);
  }
  function titre(s){assert.ok(etat.titre.includes(s),s+" attendu, "+JSON.stringify(etat));}
  await avancer(0,true);
  console.log(id,etat.titre);
  if(id==="postier"){
    titre("Le pli secret");
    await toucher(798,415,3000); titre("1 / 5");
    await toucher(309,555);titre("2 / 5");
    await toucher(311,391,1200);titre("3 / 5");
    await tourner();
    await toucher(902,511);titre("4 / 5");
    await toucher(232,606);titre("5 / 5");
    await toucher(567,310,6000);titre("Lettre remise");
    console.log("Premier courrier",etat.titre);
    await tourner();
    await toucher(798,415);titre("Le gardien de nuit");
    await toucher(722,563);titre("2 / 5");
    await tourner();
    await toucher(707,613);titre("3 / 5");
    await toucher(177,570);titre("4 / 5");
    await tourner();
    await toucher(294,349);titre("5 / 5");
    await toucher(798,415,6000);titre("Tout le courrier");
  }else if(id==="rouages"){
    const suites=[];
    for(const inverse of [false,true]){
      await toucher(481,361,200);
      for(let manche=0;manche<4;manche++){
        const ordre=[];
        for(let i=0;i<110 && !etat.phrase.startsWith("À toi");i++){
          if(etat.phrase.startsWith("Retiens")&&etat.cercles.length){
            const r=etat.cercles[0],dernier=ordre.at(-1);
            if(!dernier||Math.hypot(r.x-dernier.x,r.y-dernier.y)>30)ordre.push(r);
          }
          await avancer(80);
        }
        assert.equal(ordre.length,manche+2,JSON.stringify(etat));
        if(!inverse)suites.push(ordre);
        for(let j=0;j<ordre.length;j++){
          const r=ordre[j],a=suites[manche][inverse?ordre.length-j-1:j];
          assert.ok(Math.hypot(r.x-a.x,r.y-a.y)<14);
          await viser(r,200);
        }
        assert.match(etat.phrase,/complète/);
        await avancer(2050);
      }
      titre(inverse?"Sans faute à rebours":"Sans faute !");
      if(!inverse){
        console.log("Quatre constellations",etat.titre);
        await tourner();
        await viser(etat.cercles.at(-1),300);
        assert.match(etat.phrase,/remonte/);
        await tourner();
        await avancer(3100);
      }
    }
  }else{
    titre("Le banc de sable");
    for(let tour=0;tour<2;tour++){
      const n=tour?6:3;
      for(let i=1;i<=n;i++){
        const attendu=i+" / "+n;
        titre(attendu);
        for(let k=0;k<28 && etat.titre.includes(attendu);k++){
          await viser(etat.cercles.at(-1),i===n?5000:700);
        }
        assert.ok(!etat.titre.includes(attendu),JSON.stringify(etat));
      }
      if(!tour){
        assert.match(etat.titre,/Traversée|À bon port/);
        console.log("Traversée",etat.titre);
        for(let k=0;k<12&&!etat.cercles.length;k++)await avancer(500);
        await viser(etat.cercles.at(-1),200);
      }else assert.match(etat.titre,/Régate|record/);
    }
  }
  await avancer(20,true);
  console.log(id,"Fin vérifiée",etat.titre);
  await p.getByRole("button",{name:"À pied"}).click();
  await avancer(3000);
  await p.keyboard.down("w");
  await avancer(500);
  await p.keyboard.up("w");
  await p.getByRole("button",{name:"Remonter"}).click();
  await avancer(3000);
  await p.keyboard.press("Escape");
  const menu=p.locator("dialog[open]");
  await menu.getByRole("button",{name:"Reprendre"}).click();
  await avancer(100);
  await p.keyboard.press("Escape");
  await menu.getByRole("button",{name:"Quitter"}).click();
  await p.waitForURL("**/sortie.html");
  assert.deepEqual(erreurs,[]);
  console.log(id,"Marche, pause, reprise et sortie vérifiées");
  await p.close();
}
try{
  for(const id of ["postier","rouages","estuaire"])await partie(id);
}finally{
  await navigateur.close();
  serveur.close();
}
