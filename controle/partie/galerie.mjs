// Le navigateur reste dans le banc d’essai, sans joindre un compte ou le catalogue en ligne.
import { chromium } from "playwright-core";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { readFileSync } from "node:fs";
import { extname } from "node:path";
const h = (data) => createHash("sha256").update(data).digest("hex");
const lire = (nom) => readFileSync(new URL("./decouvrir/" + nom, import.meta.url));
const galerie = "https://ichaiwizm.github.io",
  service = "https://ricochet-jeux.pages.dev";
const inventaire = readFileSync(process.env.INVENTAIRE || "inventaire.txt", "utf8")
  .trim()
  .split(/\r?\n/)
  .filter((ligne) => !ligne.startsWith("Téléchargement des ressources "));
assert.equal(inventaire.length, 343);
assert.equal(
  h(inventaire.join("\n") + "\n"),
  "dabc2456a44207ecf682ac36a2fa8e68f4da0e4efff2fdd6fcaafde6c36cbc6b",
);
const fichiers = new Map();
for (const ligne of inventaire) {
  const [somme, nom] = ligne.split(" ");
  assert.match(nom, /^[A-Za-z0-9._/-]+$/);
  assert(!nom.split("/").some((partie) => ["", ".", ".."].includes(partie)));
  const corps = readFileSync("site/" + nom);
  assert.equal(h(corps), somme);
  fichiers.set("/ricochet/" + nom, corps);
}
const types = {
  ".html": "text/html; charset=utf-8",
  ".mjs": "text/javascript",
  ".js": "text/javascript",
  ".css": "text/css",
  ".jpg": "image/jpeg",
  ".png": "image/png",
  ".webp": "image/webp",
  ".svg": "image/svg+xml",
  ".gif": "image/gif",
};
const pages = new Map([
  ["/", "index.html"],
  ["/lecteur", "lecteur.html"],
  ["/commun.mjs", "commun.mjs"],
  ["/decouvrir.mjs", "decouvrir.mjs"],
  ["/galerie.css", "galerie.css"],
]);
const entetes = new Map();
let prefixe;
for (const ligne of lire("_headers").toString().trimEnd().split(/\r?\n/)) {
  if (ligne.startsWith("/")) {
    prefixe = ligne;
    entetes.set(prefixe, {});
  } else {
    const i = ligne.indexOf(": ");
    entetes.get(prefixe)[ligne.slice(0, i).trim()] = ligne.slice(i + 2);
  }
}
const jeu = JSON.parse(readFileSync("programmes/exemples/cible.ricochet", "utf8"));
const ticket = "a".repeat(32);
const fiche = {
  ticket,
  titre: jeu.titre,
  auteur: jeu.auteur,
  ident: jeu.id,
  version: jeu.version,
  description: "Dans le cercle",
  etat: "visible",
  date: 1800000000,
};
const echecs = [];
const navigateur = await chromium.launch({
  channel: "chrome",
  // Uniquement dans la machine de test jetable, hors réseau, avec les fichiers vérifiés.
  args: ["--mute-audio", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"],
});
async function essayer(langue) {
  const fr = langue === "fr";
  const source = await navigateur.newContext({
    locale: fr ? "fr-FR" : "en-US",
    viewport: { width: 1170, height: 800 },
  });
  const visite = await navigateur.newContext({
    locale: fr ? "fr-FR" : "en-US",
    viewport: { width: 996, height: 736 },
  });
  const problemes = [];
  let publie = false,
    retraits = 0,
    ouvertures = 0;
  for (const contexte of [source, visite]) {
    await contexte.route("**/*", async (route) => {
      const req = route.request(),
        u = new URL(req.url()),
        path = u.pathname;
      const inconnu = () => {
        problemes.push("Requête hors du banc");
        return route.abort();
      };
      if (req.frame().parentFrame() && path !== "/lecteur") return inconnu();
      if (u.origin === galerie) {
        const nom = path === "/ricochet/" ? path + "index.html" : path,
          body = fichiers.get(nom);
        if (!body || req.method() !== "GET") return inconnu();
        return route.fulfill({ body, contentType: types[extname(nom)] || "application/octet-stream" });
      }
      if (u.origin !== service) return inconnu();
      const chemin = pages.get(path);
      if (chemin && req.method() === "GET") {
        const headers = {};
        for (const [k, v] of entetes)
          if (k.endsWith("*") ? path.startsWith(k.slice(0, -1)) : k === path) Object.assign(headers, v);
        return route.fulfill({ body: lire(chemin), headers, contentType: types[extname(chemin)] });
      }
      const reponse = (json, status = 200) => route.fulfill({ json, status });
      if (req.method() === "GET" && ["/api/catalogue", "/api/envois"].includes(path))
        return reponse({ elements: publie ? [fiche] : [], suite: null, ouvert: true });
      if (req.method() === "POST" && contexte === source && path === "/api/envois") {
        const d = req.postDataJSON();
        if (!d.droits || d.jeu.id !== jeu.id || d.description !== fiche.description) return inconnu();
        publie = true;
        return reponse({ ticket, etat: "attente" }, 202);
      }
      if (req.method() === "GET" && contexte === visite && path === "/api/jeux/" + ticket && publie) {
        if (req.headers().authorization) return inconnu();
        ouvertures++;
        return reponse({ jeu, description: fiche.description, droits: true });
      }
      if (
        req.method() === "POST" &&
        contexte === source &&
        path === "/api/envois/" + ticket + "/retirer" &&
        publie
      ) {
        retraits++;
        publie = false;
        return reponse({ motif: "Retiré." });
      }
      return inconnu();
    });
  }
  try {
    const p = await source.newPage();
    const v = await visite.newPage();
    for (const page of [p, v]) {
      page.setDefaultTimeout(11000);
      page.on("pageerror", (e) => problemes.push(e.name));
    }
    await p.goto(galerie + "/ricochet/");
    assert.equal(await p.locator("html").getAttribute("lang"), langue);
    assert.equal(
      await p
        .locator("#soin")
        .innerText()
        .then((s) => s.includes(fr ? "grosse brosse ronde" : "big round brush")),
      true,
    );
    assert.equal(
      await p.getByText(fr ? "Trois promenades à jouer" : "Three walks to play", { exact: true }).count(),
      1,
    );

    await p.locator("#partager a").click();
    await p.locator("#creation").waitFor();
    const avertissement = await p.locator(".notice").innerText();
    assert.equal(avertissement.split(".").length, 3);
    await p.locator("#fichier").setInputFiles("programmes/exemples/cible.ricochet");
    await p.locator("#description").fill(fiche.description);
    assert.equal(await p.locator("#droits").isChecked(), false);
    await p.locator("#droits").check();
    await p.locator("#soumettre").click();
    const retirer = p.getByText(fr ? "Retirer mon jeu" : "Remove my game", { exact: true });
    await retirer.waitFor();
    await v.goto(galerie + "/ricochet/");
    await v.locator("nav a[data-communaute]").click();
    await v.getByText(fr ? "Jouer" : "Play", { exact: true }).click();
    await v.frameLocator("iframe").locator("h1:not(:empty)").waitFor();
    const frame = v.frames()[1],
      canvas = frame.locator("canvas");
    assert.equal(await v.locator("iframe").getAttribute("sandbox"), "allow-scripts");
    assert.equal(await frame.evaluate(() => self.origin), "null");
    assert.equal(await frame.evaluate(() => performance.getEntriesByType("resource").length), 0);
    const boite = await canvas.boundingBox();
    for (let point = 1; point <= 3; point++) {
      await frame.waitForFunction(() => {
        const c = document.querySelector("canvas");
        const p = c.getContext("2d").getImageData(c.width / 2, c.height / 2, 1, 1).data;
        return p[2] > 100 && p[0] > 230;
      });
      await v.mouse.click(boite.x + boite.width / 2, boite.y + boite.height / 2);
      await frame.waitForFunction((n) => document.querySelector("output").textContent === String(n), point);
      await frame.evaluate(() => new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r))));
    }
    assert.equal(await frame.locator("h2").innerText(), "Bravo !");
    await v.locator("#retour").click();
    await v.locator("iframe").waitFor({ state: "detached" });
    p.once("dialog", (d) => d.accept());
    await retirer.click();
    await retirer.waitFor({ state: "detached" });
    await v.reload();
    await v.locator("#liste .vide").waitFor();
    assert.equal(ouvertures, 1);
    assert.equal(retraits, 1);
    if (fr) {
      const essai = await source.newPage();
      essai.on("pageerror", (e) => problemes.push(e.name));
      essai.setDefaultTimeout(120000);
      await essai.setViewportSize({ width: 720, height: 450 });
      const base = galerie + "/ricochet/";

      const t = Date.now();
      try {
        await essai.goto(base + "?lang=fr#cube");
        await essai.emulateMedia({ reducedMotion: "reduce" });
        await essai.locator("#cube").click();
        await essai.waitForFunction(() => window.__pret === true);
        const texte = essai.locator("#mot");
        assert.match(await texte.innerText(), /glisser/);
        assert.equal(await texte.evaluate((e) => getComputedStyle(e).opacity), "1");
        await essai.evaluate(() => new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r))));
        await essai.mouse.move(380, 212);
        await essai.mouse.down();
        await essai.mouse.move(455, 194, { steps: 2 });
        await essai.mouse.up();
        await essai.waitForFunction(() => getComputedStyle(document.getElementById("mot")).opacity === "0");
        await essai.keyboard.press("Escape");
        await essai.getByRole("button", { name: "Retour à la galerie" }).click();
        await essai.waitForURL(base + "?lang=fr#cube");
        console.log(
          "Île-cube · indication dès le départ, glissement pour tourner, disparition, Échap et retour.",
        );
      } catch (err) {
        console.log(
          "Île-cube · échec après",
          Date.now() - t,
          "ms",
          err.name,
          JSON.stringify(String(err.message).split("\n")[0].slice(0, 140)),
        );

        echecs.push("Île-cube");
      } finally {
        await essai.close();
      }
    }
    if (fr) {
      const essai = await source.newPage();
      essai.on("pageerror", (e) => problemes.push(e.name));
      essai.setDefaultTimeout(120000);
      await essai.setViewportSize({ width: 720, height: 450 });
      const base = galerie + "/ricochet/";

      const t = Date.now();
      try {
        await essai.goto(base + "soin/soin.html?fige");

        await essai.waitForFunction(() => window.__pret === true);
        const aide = essai.locator("#suite");
        assert.match(await aide.innerText(), /grosse brosse ronde/);
        await essai.mouse.click(79, 363);
        assert.match(await aide.innerText(), /lèvres.*grosse brosse ronde/);
        assert.equal(await essai.locator("#progres").evaluate((e) => e.value), 0);
        await essai.mouse.click(154, 331);
        assert.match(await aide.innerText(), /mousser/);

        const taches = [
          [-0.1, 0.55],
          [-0.68, -0.02],
          [0.5, -0.33],
          [-0.3, -0.62],
        ];
        for (const outil of ["mousse", "eponge"]) {
          for (const [index, [x, y]] of taches.entries()) {
            const debut = Date.now();
            await essai.evaluate(
              ([outil, x, y]) => {
                window.__scene.jouer(outil, [
                  [x - 0.1, y - 0.03],
                  [x + 0.1, y + 0.03],
                  [x - 0.08, y + 0.02],
                ]);
              },
              [outil, x, y],
            );
            await essai.waitForFunction(
              ([outil, minimum]) => {
                if (document.querySelector("#soins").textContent.includes("indisponible")) return true;
                if (outil === "mousse")
                  return document.querySelector("#suite").textContent.includes("éponge");
                return document.querySelector("#progres").value >= minimum;
              },
              [outil, index + 1],
            );
            assert.doesNotMatch(await essai.locator("#soins").innerText(), /indisponible/);
            console.log("Salon ·", outil, index + 1, "·", Date.now() - debut, "ms");
          }
        }
        assert.equal(await essai.locator("#progres").evaluate((e) => e.value), 4);
        assert.match(await aide.innerText(), /Bravo/);
        await essai.keyboard.press("Escape");
        await essai.getByRole("button", { name: "Retour à la galerie" }).click();
        await essai.waitForURL(base + "?lang=fr#soin");
        console.log("Salon · petit pinceau, grosse brosse, éponge, quatre taches nettoyées et retour.");
      } catch (err) {
        console.log(
          "Salon · échec après",
          Date.now() - t,
          "ms",
          err.name,
          JSON.stringify(String(err.message).split("\n")[0].slice(0, 140)),
        );

        const infos = await essai
          .evaluate(() => {
            const etat = (id) => document.querySelector(id)?.textContent?.slice(0, 110);
            const gl = window.__scene?.ctx?.rendu?.getContext();
            const carte = gl?.getExtension("WEBGL_debug_renderer_info");
            let ms = null;
            if (gl && !gl.isContextLost()) {
              gl.finish();
              const t = performance.now();
              window.__scene.image();
              gl.finish();
              ms = Math.round(performance.now() - t);
            }
            return {
              soins: etat("#soins"),
              suite: etat("#suite"),
              progres: document.querySelector("#progres")?.getAttribute("value"),
              carte: String(
                carte ? gl.getParameter(carte.UNMASKED_RENDERER_WEBGL) : gl?.getParameter(gl.RENDERER),
              ).slice(0, 160),
              contextePerdu: gl?.isContextLost(),
              dureeImageMs: ms,
            };
          })
          .catch(() => null);
        console.log("Salon · diagnostic", JSON.stringify(infos));

        echecs.push("Salon");
      } finally {
        await essai.close();
      }
    }
    assert.deepEqual(problemes, []);
    console.log(
      langue,
      "· deux profils vierges, envoi simulé, lecteur réel isolé, victoire 3/3 et retrait simulé.",
    );
  } finally {
    await visite.close();
    await source.close();
  }
}
try {
  console.log("Chrome", navigateur.version(), "·", inventaire.length, "fichiers vérifiés");
  await essayer("fr");
  await essayer("en");
  assert.deepEqual(echecs, []);
} finally {
  await navigateur.close();
}
