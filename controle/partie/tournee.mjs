import { chromium } from "playwright-core";
import { once } from "node:events";
import assert from "node:assert/strict";
import { servir } from "../../jeux/relais/jouer.mjs";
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
    viewport: { width: 480, height: 270 },
    serviceWorkers: "block",
  });
  await p.route("**/*", (r) =>
    new URL(r.request().url()).origin === origine ? r.continue() : r.abort(),
  );
  const erreurs = [];
  p.on("pageerror", (e) => erreurs.push(e.message));
  p.on("console", (m) => {
    if (m.type() === "log") console.log(m.text().slice(0, 140));
  });
  p.setDefaultTimeout(75000);
  await p.goto(origine + "/?images-espacees");
  await p.locator("#avis[hidden]").waitFor({ state: "attached" });
  await p.screenshot({ path: "depart.jpg" });
  await p.keyboard.press("Escape");
  const pause = p.locator("dialog[open]");
  await pause.getByText("Sauter ou franchir", {exact:true}).waitFor();
  await pause.getByText("Glisser ou attraper", {exact:true}).waitFor();
  await pause.getByRole("button", {name:"Reprendre", exact:true}).click();
  console.log("Commandes et reprise vérifiées");
  for (let etape = 1; etape <= 4; etape++) {
    if (etape > 1) {
      await p.keyboard.press("KeyE");
      await p.locator(".bilan").waitFor({ state: "hidden" });
    }
    await p.keyboard.down("KeyW");
    await p.evaluate(() => {
      const toile = document.querySelector("canvas");
      const touche = (code, key, type) =>
        toile.dispatchEvent(
          new KeyboardEvent(type, { bubbles: true, code, key }),
        );
      const action = (code, key) => {
        touche(code, key, "keydown");
        touche(code, key, "keyup");
      };
      let lateral = "",
        dernier = "",
        saut = 0;
      // La course limite chaque image à 80 ms, y compris sur un rendu logiciel.
      let precedent = 0, horloge = 0;
      function jouer(ms) {
        horloge += Math.min(80, ms - precedent);
        precedent = ms;
        const t = horloge;
        const m = document.querySelector(".invitation"),
          texte = m.hidden ? "" : m.innerText;
        const fini = !document.querySelector(".bilan").hidden;
        let cote = "";
        if (!fini) {
          if (/Décale-toi à gauche|Rejoins Alma à gauche/.test(texte))
            cote = "A";
          if (/Décale-toi à droite|Rejoins Alma à droite/.test(texte))
            cote = "D";
          if (/Vent vers la gauche/.test(texte) && t % 320 < 130) cote = "D";
          if (/Vent vers la droite/.test(texte) && t % 320 < 130) cote = "A";
        }
        if (cote !== lateral) {
          if (lateral) touche("Key" + lateral, lateral.toLowerCase(), "keyup");
          if (cote) touche("Key" + cote, cote.toLowerCase(), "keydown");
          lateral = cote;
        }
        if (fini) return;
        if (texte !== dernier) {
          console.log(texte);
          dernier = texte;
          if (/Attraper|Glisser|Livrer|Prendre la commande|Allumer/.test(texte))
            action("KeyE", "e");
          if (/Franchir/.test(texte)) saut = t + 145;
        }
        if (saut && t >= saut) {
          action("Space", " ");
          saut = 0;
        }
        requestAnimationFrame(jouer);
      }
      requestAnimationFrame(jouer);
    });
    try {
      await p.locator(".bilan").waitFor({ state: "visible", timeout: 340000 });
    } finally {
      await p.keyboard.up("KeyW");
      await p.screenshot({ path: "etape" + etape + ".jpg" });
    }
    const resultat = await p.locator("body").innerText();
    console.log(resultat);
    assert.match(resultat, etape === 4 ? /Tournée terminée/ : /livré !/);
  }
  await p.keyboard.press("Escape");
  await p
    .locator("dialog[open]")
    .getByRole("button", { name: "Quitter", exact: true })
    .click();
  await p.waitForURL("**/sortie.html");
  assert.deepEqual(erreurs, []);
  console.log("Tournée et sortie vérifiées");
} finally {
  await b?.close();
  s.close();
}
