import { chromium } from "playwright-core";
import { once } from "node:events";
import assert from "node:assert/strict";
import { servir } from "../../jeux/cube/jouer.mjs";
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
  for (const style of ["pierre", "trait"]) {
    if (process.argv[3] && process.argv[3] !== style) continue;
    const p = await b.newPage({
      viewport: { width: 800, height: 520 },
      serviceWorkers: "block",
      reducedMotion: "reduce",
    });
    const erreurs = [];
    const demandes = new Set();
    await p.route("**/*", (r) => {
      const url = new URL(r.request().url());
      if (url.origin !== origine) return r.abort();
      demandes.add(url.pathname);
      return r.continue();
    });
    p.on("pageerror", (e) => erreurs.push(e.message));
    p.on("console", m => {
      if(m.type()==="error" && !m.text().includes("favicon")) erreurs.push(m.text().slice(0,200));
    });
    p.setDefaultTimeout(120000);
    await p.goto(origine + "/?rendu=" + style);
    await p.waitForFunction(() => window.__pret);
    assert.ok(demandes.has("/cube.bin"));
    for(const nom of ["ville.bin","ville.json","ciel.webp"])
      assert.equal(demandes.has("/"+nom),style==="pierre");
    const vue = () => p.evaluate(() => new Promise(resolve =>
      requestAnimationFrame(() => requestAnimationFrame(()=>resolve(true)))));
    await vue();
    const premiere = await p.screenshot({path:style+".png"});
    await p.mouse.move(370,270);
    await p.mouse.down();
    await p.mouse.move(540,370,{steps:4});
    await p.mouse.up();
    await vue();
    const apres = await p.screenshot({path:style+"-tour.png"});
    assert.ok(!premiere.equals(apres));
    await p.keyboard.press("KeyC");
    await p.keyboard.press("KeyR");
    if(style==="trait"){
      await p.keyboard.press("KeyN");
      assert.ok(await p.locator("html").evaluate(e=>e.classList.contains("nuit")));
      await vue();
      await p.screenshot({path:"nuit.png"});
    }
    await p.keyboard.press("Escape");
    const pause=p.locator("dialog[open]");
    await pause.getByRole("button",{name:"Reprendre",exact:true}).click();
    await p.keyboard.press("Escape");
    await pause.getByRole("button",{name:"Quitter",exact:true}).click();
    await p.waitForURL("**/sortie.html");
    assert.deepEqual(erreurs,[]);
    console.log("Visite, commandes et sortie vérifiées",style);
    await p.close();
  }
} finally {
  await b?.close();
  s.close();
}
