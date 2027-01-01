import { chromium } from 'playwright-core';
const accueil = 'http://127.0.0.1:8765/ricochet/';
for (const channel of ['chrome','msedge']) {
  const b = await chromium.launch({channel, args:['--mute-audio','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try {
    console.log(channel, b.version());
    for (const i of [0,1]) {
      const p = await b.newPage({viewport:{width:960,height:600}});
      const erreurs = [];
      p.setDefaultTimeout(105000);
      p.on("console", m=>{if(m.type()==="error") console.log(m.text().slice(0,200))});
      p.on("requestfailed", r=>console.log("Requête interrompue",r.url().slice(0,120)));
      p.on('pageerror', e=>erreurs.push(e.message));
      p.on('response', r=>{if(!r.ok()) erreurs.push(r.url())});
      await p.goto(accueil);
      await p.locator('section a').nth(i).click();
      await p.waitForFunction(i ? 'window.__scene && document.querySelector("#avis").hidden' : 'window.__pret || window.__erreur');
      const panne = await p.evaluate(()=>window.__erreur);
      if(panne) throw Error(panne);
      console.log(await p.title(), 'première image');
      await p.keyboard.press('Escape');
      await p.locator('dialog[open]').getByRole('button',{name:'Quitter',exact:true}).click();
      await p.waitForURL(accueil);
      if (erreurs.length) throw Error(erreurs.join(', '));
      console.log('Retour au choix des jeux');
      await p.close();
    }
  } finally {await b.close()}
}
