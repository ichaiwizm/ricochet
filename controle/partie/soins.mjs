import { chromium } from "playwright-core";
import { once } from "node:events";
import assert from "node:assert/strict";
import { servir } from "../../jeux/soin/jouer.mjs";
const s = servir();
await once(s, "listening");
let b;
try {
  b = await chromium.launch({
    executablePath: process.argv[2],
    headless: true,
    args: ["--mute-audio", "--use-angle=swiftshader", "--disable-background-networking", "--no-first-run"],
  });
  const origine = "http://127.0.0.1:" + s.address().port;
  const p = await b.newPage({
    viewport: { width: 800, height: 520 },
    serviceWorkers: "block",
  });
  await p.route("**/*", (r) =>
    new URL(r.request().url()).origin === origine ? r.continue() : r.abort(),
  );
  const erreurs = [];
  p.on("pageerror", (e) => erreurs.push(e.message));
  p.setDefaultTimeout(90000);
  await p.goto(origine + "/?fige");
  assert.equal(await p.evaluate(() => window.__pret), true);
  await p.evaluate(() => window.__scene.ctx.son.charge);
  const nombre = await p.evaluate(async () => {
    const c = new OfflineAudioContext(1,1,44100);
    const urls = new Set(performance.getEntriesByType("resource")
      .map(e => e.name).filter(u => u.endsWith(".mp3")));
    for(const url of urls) {
      const son = await c.decodeAudioData(await (await fetch(url)).arrayBuffer());
      if (!son.length || son.numberOfChannels !== 1) throw Error("Décodage impossible");
    }
    return urls.size;
  });
  assert.equal(nombre,17);
  console.log("17 sons décodés hors sortie audio");
  const outils = await p.evaluate(() => {
    const {scene,cam} = window.__scene.ctx;
    return Object.fromEntries(scene.children.filter(c => c.userData.o).map(c => {
      const v = c.position.clone().project(cam);
      return [c.userData.o.id, [(1+v.x)*400,(1-v.y)*260]];
    }));
  });
  assert.equal(Object.keys(outils).length, 7);
  await p.screenshot({path:"comptoir.png"});
  for(const id of ["mousse","eponge","serum","rouleau","levres","masque","concombre","main"]) {
    if(id === "main") await p.mouse.click(...outils.concombre);
    else await p.mouse.click(...outils[id]);
    assert.equal(await p.evaluate(() => window.__scene.ctx.enMain), id === "main" ? null : id);
    const y = id === "levres" ? 280 : id === "concombre" ? 210 : 250;
    await p.mouse.move(345, y);
    await p.mouse.down();
    for(let x=345;x<=455;x+=10){
      await p.mouse.move(x, y);
      await p.evaluate(() => window.__scene.passer(.05));
    }
    await p.mouse.up();
    await p.evaluate(() => window.__scene.image());
    console.log("Geste vérifié",id);
    if(id==="mousse" || id==="masque") {
      assert.equal(await p.evaluate(n => window.__scene.ctx.nappes[n].visible,id), true);
      await p.screenshot({path:id+".png"});
    }
  }
  await p.keyboard.press("KeyC");
  assert.equal(await p.evaluate(() => Object.values(window.__scene.ctx.nappes).some(o=>o.visible)),false);
  await p.keyboard.press("KeyN");
  await p.evaluate(() => window.__scene.image());
  await p.keyboard.press("Escape");
  const menu=p.locator("dialog[open]");
  await menu.getByText("Remettre à neuf",{exact:true}).waitFor();
  await menu.getByRole("button",{name:"Reprendre",exact:true}).click();
  await p.keyboard.press("Escape");
  await menu.getByRole("button",{name:"Quitter",exact:true}).click();
  await p.waitForURL("**/sortie.html");
  assert.deepEqual(erreurs,[]);
  console.log("Remise à neuf, pause, reprise et sortie vérifiées");
} finally {
  await b?.close();
  s.close();
}
