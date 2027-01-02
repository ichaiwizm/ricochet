import test from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, lstatSync, readFileSync, readdirSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { publier } from "./publier.mjs";

const source = (nom) => fileURLToPath(new URL("./exemples/" + nom + ".ricochet", import.meta.url));

test("L’agent envoie uniquement un fichier validé, sa fiche et la confirmation de droits", async (t) => {
  const origine = "https://ricochet-jeux.pages.dev/api/envois";
  const dossier = mkdtempSync(join(tmpdir(), "ricochet-profil-"));
  const home = process.platform === "win32" ? "USERPROFILE" : "HOME";
  const ancien = process.env[home];
  process.env[home] = dossier;
  t.after(() => {
    if (ancien == null) delete process.env[home];
    else process.env[home] = ancien;
  });
  const appels = [],
    messages = [];
  let etat = "visible";
  const ticket = "7".repeat(32);
  t.mock.method(console, "log", (...a) => messages.push(a.join(" ")));
  t.mock.method(globalThis, "fetch", async (adresse, options) => {
    appels.push([adresse, options]);
    return Response.json(adresse === origine ? { ticket } : { etat, motif: etat });
  });
  const proposition = [source("cible"), "Dans le cercle", "--droits"];
  await assert.rejects(publier(proposition.slice(0, 2)), /droits/);
  await assert.rejects(publier(["reprendre", ticket]), /confirmer/);
  await assert.rejects(publier(["etat", "inconnu"]), /etat/);
  assert.equal(appels.length, 0);
  assert.deepEqual(readdirSync(dossier), []);
  assert.equal(await publier(proposition), 0);
  const compte = join(dossier, ".ricochet", "ricochet-cle-privee.txt");
  const cle = readFileSync(compte, "utf8");
  assert.match(cle, /^[A-Za-z0-9_-]{43}$/);
  if (process.platform !== "win32") assert.equal(lstatSync(compte).mode & 0o077, 0);
  assert.equal(await publier(["etat", ticket]), 0);
  await assert.rejects(publier(["retirer", ticket]), /confirmer/);
  assert.equal(await publier(["reprendre", ticket, "--confirmer"]), 0);
  assert.equal(await publier(["retirer", ticket, "--confirmer"]), 0);
  assert.match(messages[0], /publics.*refuse/);
  assert.deepEqual(
    appels.map(([a, o]) => [a, o.method]),
    [
      [origine, "POST"],
      [origine + "/" + ticket, "GET"],
      [origine + "/" + ticket, "GET"],
      [origine + "/" + ticket + "/reprendre", "POST"],
      [origine + "/" + ticket + "/retirer", "POST"],
    ],
  );
  assert.deepEqual(JSON.parse(appels[0][1].body), {
    jeu: JSON.parse(readFileSync(proposition[0], "utf8")),
    description: proposition[1],
    droits: true,
  });
  for (const [, o] of appels) {
    assert.equal(o.headers.Authorization, "Bearer " + cle);
    assert.equal(o.redirect, "error");
  }
  for (const [statut, sortie] of [
    ["attente", 2],
    ["doute", 2],
    ["refuse", 1],
    ["masque", 1],
    ["retire", 1],
  ]) {
    etat = statut;
    const avant = messages.length;
    assert.equal(await publier(["etat", ticket]), sortie);
    assert.ok(messages.slice(avant).every((m) => !m.includes("/#jeu-")));
  }
  assert.ok(appels.every(([, options]) => options.headers["Accept-Language"] === "fr"));
  etat = "visible";
  const avant = messages.length;
  assert.equal(await publier(["--en", ...proposition]), 0);
  assert.match(messages[avant], /will be public.*rejects/);
  assert.ok(appels.slice(-2).every(([, options]) => options.headers["Accept-Language"] === "en"));
  assert.ok(messages.at(-1).endsWith("/?lang=en#jeu-" + ticket));
  assert.equal(await publier(["--fr", "etat", ticket], "en-US"), 0);
  assert.equal(appels.at(-1)[1].headers["Accept-Language"], "fr");
  assert.ok(messages.some((m) => m.includes(ticket)));
  assert.ok(messages.every((m) => !m.includes(cle) && !m.includes(dossier)));
  // Le numéro de reprise précède l’appel. Une coupure ne crée pas de second envoi.
  const debut = messages.length;
  let coupe = true;
  const vrai = globalThis.fetch;
  t.mock.method(globalThis, "fetch", async (...a) => {
    if (!coupe) return vrai(...a);
    assert.match(messages.at(-1), /^Numéro de reprise.* [0-9a-f]{32}$/);
    appels.push(a);
    throw TypeError("coupure");
  });
  const reprise = () => appels.findLast(([a]) => a === origine)[1].headers["X-Ricochet-Reprise"];
  await assert.rejects(publier(proposition), (e) => e.message.includes("--reprise " + reprise()));
  const numero = reprise();
  assert.equal(messages.at(-1).slice(-32), numero);
  assert.ok(debut < messages.length);
  coupe = false;
  const corps = appels.findLast(([a]) => a === origine)[1].body;
  assert.equal(await publier([...proposition, "--reprise", numero]), 0);
  assert.equal(reprise(), numero);
  assert.equal(appels.findLast(([a]) => a === origine)[1].body, corps);
  await assert.rejects(publier([...proposition, "--reprise", "faux"]), /--droits/);
  // Le format 3 part de la même façon. Le service dit s’il est ouvert.
  assert.equal(await publier([source("averse-3"), "Mon idée", "--droits"]), 0);
  assert.equal(JSON.parse(appels.findLast(([a]) => a === origine)[1].body).jeu.format, 3);
  t.mock.method(globalThis, "fetch", async () =>
    Response.json({ erreur: "Ce jeu utilise des possibilités qui ne sont pas encore ouvertes." }, { status: 503 }),
  );
  await assert.rejects(publier([source("averse-3"), "Mon idée", "--droits"]), /pas encore ouvertes/);
});
