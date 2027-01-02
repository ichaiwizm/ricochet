// Seul le fichier choisi et sa fiche partent. Aucun chemin ou dossier de travail.
import { randomBytes } from "node:crypto";
import { mkdirSync, lstatSync, readFileSync, writeFileSync, realpathSync } from "node:fs";
import { homedir } from "node:os";
import { join } from "node:path";
import { setTimeout as patienter } from "node:timers/promises";
import { fileURLToPath } from "node:url";
import { interpreter } from "./lire.mjs";

const adresse = "https://ricochet-jeux.pages.dev";
const max = 256 * 1024;
const valide = /^[a-f0-9]{32}$/;
const avantEnvoi =
  "Après vérification, ton jeu, son fichier et ton nom de créateur seront publics. Ricochet refuse les contenus sexuels, haineux ou choquants, les arnaques, les copies évidentes, les jeux vides ou en panne, les fichiers trop lourds et le code suspect.";
const aide = `node programmes/publier.mjs mon-jeu.ricochet "Que doit faire le joueur ?" --droits
node programmes/publier.mjs mon-jeu.ricochet "Que doit faire le joueur ?" --droits --reprise NUMERO
node programmes/publier.mjs etat NUMERO
node programmes/publier.mjs reprendre NUMERO --confirmer
node programmes/publier.mjs retirer NUMERO --confirmer
${avantEnvoi}
--droits confirme que tu as le droit de diffuser toutes les ressources et que le fichier peut être public.`;

const warning =
  "Once approved, your game, its file and your creator name will be public. Ricochet rejects sexual, hateful or shocking content, scams, obvious copies, empty or broken games, oversized files and suspicious code.";
const help = `node programmes/publier.mjs --en my-game.ricochet "What should the player do?" --droits
node programmes/publier.mjs --en my-game.ricochet "What should the player do?" --droits --reprise NUMBER
node programmes/publier.mjs --en etat NUMBER
node programmes/publier.mjs --en reprendre NUMBER --confirmer
node programmes/publier.mjs --en retirer NUMBER --confirmer
${warning}
--droits confirms you may distribute every asset and want this file made public.`;

function compte(creation, t) {
  const dossier = join(homedir(), ".ricochet");
  const fichier = join(dossier, "ricochet-cle-privee.txt");
  try {
    mkdirSync(dossier, { recursive: true, mode: 0o700 });
    if (!lstatSync(dossier).isDirectory()) throw Error();
    if (creation) {
      try {
        writeFileSync(fichier, randomBytes(32).toString("base64url"), { mode: 0o600, flag: "wx" });
      } catch (e) {
        if (e.code !== "EEXIST") throw e;
      }
    }
    const s = lstatSync(fichier);
    if (!s.isFile() || s.size > 64 || (process.platform !== "win32" && s.mode & 0o077)) throw Error();
    const cle = readFileSync(fichier, "utf8").trim();
    if (/^[A-Za-z0-9_-]{43}$/.test(cle)) return cle;
  } catch {}
  throw Error(
    t(
      "Compte indisponible. Vérifie le fichier privé .ricochet/ricochet-cle-privee.txt de ton dossier personnel.",
      "Account unavailable. Check your private .ricochet/ricochet-cle-privee.txt file in your home folder.",
    ),
  );
}

class Coupure extends Error {}

async function appel(t, route, cle, corps, reprise) {
  const headers = { "Accept-Language": t("fr", "en"), Authorization: "Bearer " + cle };
  if (corps) headers["Content-Type"] = "application/json";
  if (reprise) headers["X-Ricochet-Reprise"] = reprise;
  let r, d;
  try {
    r = await fetch(adresse + "/api/envois" + route, {
      method: corps ? "POST" : "GET",
      headers,
      body: corps,
      redirect: "error",
      signal: AbortSignal.timeout(20000),
    });
    d = await r.json();
  } catch {
    throw new Coupure(
      t(
        "Connexion interrompue. Vérifie tes envois dans Découvrir avant de renvoyer le jeu.",
        "Connection interrupted. Check My games before you resubmit.",
      ),
    );
  }
  if (!r.ok)
    throw Error(
      d.erreur ||
        t("Ricochet est indisponible. Réessaie plus tard.", "Ricochet is unavailable. Try again later."),
    );
  return d;
}

function source(fichier, description, t) {
  if (!/\.ricochet$/i.test(fichier))
    throw Error(t("Choisis un fichier .ricochet.", "Choose a .ricochet file."));
  let donnees;
  try {
    const stat = lstatSync(fichier);
    if (!stat.isFile() || stat.size > max) throw Error();
    donnees = readFileSync(fichier);
  } catch {
    throw Error(t("Fichier ordinaire requis, limité à 256 Kio.", "Choose a regular file up to 256 KiB."));
  }
  let jeu;
  try {
    jeu = interpreter(donnees);
  } catch (e) {
    throw Error(
      e instanceof SyntaxError
        ? t("Le fichier ne contient pas de JSON lisible.", "The file does not contain valid JSON.")
        : e.message,
    );
  }
  if (jeu.format !== 2)
    throw Error(
      t(
        "La publication accepte le format 2. Le format 3 reste local.",
        "Publish a format 2 file. Format 3 is local only.",
      ),
    );
  if (description.trim().length > 240)
    throw Error(
      t("Écris une description de 240 caractères au plus.", "Use up to 240 characters for the description."),
    );
  const corps = JSON.stringify({ jeu, description: description.trim(), droits: true });
  if (Buffer.byteLength(corps) > max)
    throw Error(t("Le jeu et sa fiche dépassent 256 Kio.", "The game and its listing exceed 256 KiB."));
  return corps;
}

export async function publier(args, langue = "fr") {
  if (args[0] === "--en" || args[0] === "--fr") {
    langue = args[0].slice(2);
    args = args.slice(1);
  }
  const anglais = /^en(?:$|[-_])/i.test(langue);
  const t = (fr, en) => (anglais ? en : fr);
  const [a, b, accord, option, suite] = args;
  const consultation = a === "etat" && args.length === 2;
  const gestion = ["reprendre", "retirer"].includes(a) && accord === "--confirmer" && args.length === 3;
  const relance = args.length === 5 && option === "--reprise" && valide.test(suite);
  const envoi = accord === "--droits" && (args.length === 3 || relance) && b.trim() && a.endsWith(".ricochet");
  if ((!envoi && !consultation && !gestion) || (!envoi && !valide.test(b))) throw Error(t(aide, help));
  const corps = envoi ? source(a, b, t) : null;
  const cle = compte(Boolean(envoi), t);
  let ticket = b;
  if (envoi) {
    console.log(t(avantEnvoi, warning));
    // Connu avant l’envoi. Le même numéro avec le même fichier retrouve le
    // premier envoi, il n’en crée jamais un second.
    const numero = relance ? suite : randomBytes(16).toString("hex");
    console.log(
      t(
        "Numéro de reprise, à garder si la connexion coupe :",
        "Recovery number, keep it in case the connection drops:",
      ),
      numero,
    );
    let reponse;
    try {
      reponse = await appel(t, "", cle, corps, numero);
    } catch (e) {
      if (!(e instanceof Coupure)) throw e;
      throw Error(
        t(
          "Connexion interrompue, l’envoi est peut-être arrivé. Refais la même commande avec --reprise " +
            numero +
            ". Il ne partira pas deux fois.",
          "Connection interrupted, your game may have arrived. Run the same command with --reprise " +
            numero +
            ". It will not be sent twice.",
        ),
      );
    }
    ticket = reponse.ticket;
    if (!valide.test(ticket))
      throw Error(
        t(
          "Reçu illisible. Vérifie tes envois dans Découvrir.",
          "Missing submission ID. Check My games in Discover.",
        ),
      );
    console.log(t("Envoi reçu. Numéro de l’envoi", "Submitted. Submission number"), ticket);
  }
  if (gestion) {
    const r = await appel(t, "/" + ticket + "/" + a, cle, "{}");
    console.log(r.motif);
    return 0;
  }
  const fin = Date.now() + (envoi ? 90000 : 0);
  let attente = 3000;
  for (;;) {
    const d = await appel(t, "/" + ticket, cle);
    if (d.etat !== "attente" || Date.now() >= fin) {
      console.log(d.motif);
      if (d.etat === "visible") {
        console.log(adresse + t("/#jeu-", "/?lang=en#jeu-") + ticket);
        return 0;
      }
      if (d.etat === "attente")
        console.log(
          t(
            "Suivre cet envoi avec node programmes/publier.mjs etat",
            "Check progress with node programmes/publier.mjs --en etat",
          ),
          ticket,
        );
      if (["doute", "refuse"].includes(d.etat))
        console.log(
          t(
            "Tu peux corriger et renvoyer le fichier maintenant.",
            "You can fix your file and resubmit it now.",
          ),
        );
      // Un agent ne peut annoncer une publication que pour un jeu visible.
      return ["attente", "doute"].includes(d.etat) ? 2 : 1;
    }
    await patienter(attente);
    attente = Math.min(12000, attente + 2000);
  }
}

if (
  process.argv[1] &&
  process.argv[1] !== "-" &&
  realpathSync(process.argv[1]) === fileURLToPath(import.meta.url)
) {
  try {
    process.exitCode = await publier(process.argv.slice(2), Intl.DateTimeFormat().resolvedOptions().locale);
  } catch (e) {
    console.error(e.message);
    process.exitCode = 1;
  }
}
