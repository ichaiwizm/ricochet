import { chromium } from "playwright-core";
import { once } from "node:events";
import { servir } from "../../jouer.mjs";
const s = servir();
await once(s, "listening");
let b;
try {
  b = await chromium.launch({
    executablePath: process.argv[2],
    headless: true,
    args: ["--mute-audio","--use-angle=swiftshader", "--disable-background-networking", "--no-first-run"],
  });
  const origine = "http://127.0.0.1:" + s.address().port;
  const p = await b.newPage({
    viewport: { width: 960, height: 600 },
    serviceWorkers: "block",
  });
  await p.route("**/*", (r) =>
    new URL(r.request().url()).origin === origine ? r.continue() : r.abort(),
  );
  const erreurs = [];
  p.on("pageerror", (e) => erreurs.push(e.message));
  p.setDefaultTimeout(90000);
  await p.goto(origine);
  await p.waitForFunction(() => window.__pret);
  const pas = (n) =>
    p.evaluate((n) => {
      const j = window.__jeu,
        r = j.regles;
      for (let i = 0; i < n && !r.fin; i++) j.avancer(1 / 60);
      return {
        nom: r.enCours.nom,
        coups: r.coups,
        score: r.score,
        fin: r.fin,
        progression: r.enCours.but.map(r.avance),
        visee: j.visee.choisi,
      };
    }, n);
  const gestes = [
    [[1, 480, 300]],
    [
      [1, -26, 5],
      [1, -10, 15],
    ],
    [
      [4, 480, 300],
      [1, 480, 300],
      [1, 480, 350],
    ],
    [
      [2, 330, 350, 620, 340],
      [2, 530, 320, 350, 310],
    ],
    [[3, 270, 350, 680, 320]],
    [[1, 480, 300]],
    [
      [5, 10, -20, 0, 0, 100],
      [5, 30, -20, 0, 0, 1],
      [5, 30, -20, 0, 0, 1],
    ],
    [
      [4, 480, 280],
      [1, 480, 300],
    ],
    [
      [2, -32, 7, -24, -14],
      [6, -26, -5],
      [6, 8, 7],
    ],
    [
      [5, 0, -12],
      [2, -32, 7, -24, -14],
      [5, 25, -20],
      [5, -25, -20],
    ],
  ];
  let gagnes = 0,
    joues = 0;
  for (const [i, liste] of gestes.entries()) {
    if (process.argv[3] && !process.argv.slice(3).includes(String(i + 1)))
      continue;
    joues++;
    await p.getByRole("button", { name: "Défis", exact: true }).first().click();
    if(i===0){
      await p.mouse.move(1,1);
      await p.setViewportSize({width:640,height:400});
      const cartes = p.locator("button.carte");
      await cartes.first().waitFor();
      await p.locator(".planche").evaluate(e=>Promise.all(e.getAnimations().map(a=>a.finished)));
      if(await cartes.count()!==10) throw Error("Liste incomplète");
      for(const carte of await cartes.all()){
        await carte.evaluate(e=>e.scrollIntoView({block:"center",inline:"nearest"}));
        const b=await carte.boundingBox();
        console.log("Carte",await carte.getAttribute("aria-label"),JSON.stringify(b));
        if(!b || b.x<0 || b.x+b.width>640 || b.y<0 || b.y+b.height>400)
          throw Error("Carte coupée");
        if(!await carte.evaluate(e=>{
          const b=e.getBoundingClientRect();
          return e.contains(document.elementFromPoint(b.x+b.width/2,b.y+b.height/2));
        }))throw Error("Carte inaccessible");
      }
      console.log("Dix cartes accessibles à 640 × 400");
      await p.setViewportSize({width:960,height:600});
    }
    await p.locator("button.carte").nth(i).click();
    if (await p.evaluate(() => window.__pret.manques.length))
      throw Error("Fichiers manquants");
    console.log("Début", i + 1, JSON.stringify(await pas(140)));
    const haut = [2, 7, 9, 10].includes(i + 1);
    if (haut) {
      await p.keyboard.press("KeyT");
      await pas(140);
      if (i !== 8) {
        await p.keyboard.down("-");
        await pas(100);
        await p.keyboard.up("-");
        await pas(50);
      }
    }
    const projeter = async (x, z) =>
      haut
        ? p.evaluate(
            ([x, z]) => {
              const { THREE, camera } = window.__jeu.contexte;
              const v = new THREE.Vector3(x, 4, z).project(camera);
              return [480 * (1 + v.x), 300 * (1 - v.y)];
            },
            [x, z],
          )
        : [x, z];
    if (i === 1) {
      const maisons = await p.evaluate(() =>
        window.__jeu.batiments
          .filter((m) => m.genre === "maison")
          .map((m) => [m.p[0], m.p[2]]),
      );
      const paires = [];
      for (const [x, z] of maisons)
        for (const [a, b] of maisons) {
          if (x >= a) continue;
          const u = (x + a) / 2,
            v = (z + b) / 2;
          const [px, py] = await projeter(u, v);
          if (px > 70 && py > 100 && px < 890 && py < 460)
            paires.push([Math.hypot(x - a, z - b), u, v]);
        }
      paires.sort((a, b) => a[0] - b[0]);
      console.log("Maisons", JSON.stringify(paires.slice(0, 5)));
      if (paires.length) {
        const [, x, z] = paires[0],
          autre = paires.find(([, a, b]) => Math.hypot(a - x, b - z) > 12);
        liste[0] = [1, x, z];
        if (autre) liste[1] = [1, autre[1], autre[2]];
      }
    }
    await p.screenshot({ path: "avant" + (i + 1) + ".jpg" });
    for (const [touche, a, c, d, e, n = 105] of liste) {
      const [x, y] = await projeter(a, c);
      const [x2, y2] = d ? await projeter(d, e) : [0, 0];
      console.log("Visée", x, y, x2, y2);
      await p.keyboard.press("Digit" + touche);
      await p.mouse.move(x, y);
      await p.mouse.down();
      if (x2) {
        for (let k = 1; k <= 8; k++) {
          await p.mouse.move(x + ((x2 - x) * k) / 8, y + ((y2 - y) * k) / 8);
          await pas(touche === 2 ? 38 : 14);
        }
      } else await pas(n);
      console.log("Point", await p.evaluate(() => window.__jeu.visee.p));
      await p.mouse.up();
      let resultat = await pas(1250);
      if (!resultat.fin && resultat.progression.every((v) => v >= 1))
        resultat = await pas(1250);
      console.log(JSON.stringify(resultat));
      if (resultat.fin) {
        if (resultat.fin.gagne) gagnes++;
        break;
      }
    }
    await p.screenshot({ path: "apres" + (i + 1) + ".jpg" });
    if(i===0){
      await p.keyboard.press("Escape");
      await p.locator("dialog[open]").getByRole("button",{name:"Quitter",exact:true}).click();
      await p.waitForURL("**/sortie.html");
      console.log("Sortie vérifiée");
      await p.goto(origine);
    }else await p.reload();
    await p.waitForFunction(() => window.__pret);
  }
  console.log("Défis gagnés", gagnes, "sur", joues);
  if(erreurs.length)throw Error(erreurs.join(", "));
  if (!joues || gagnes !== joues) process.exitCode = 1;
} finally {
  await b?.close();
  s.close();
}
