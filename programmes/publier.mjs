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
const avertissement =
  "Après vérification, ton jeu, son fichier et ton nom de créateur seront publics. Ricochet refuse les contenus sexuels, haineux ou choquants, les arnaques, les copies évidentes, les jeux vides ou en panne, les fichiers trop lourds et le code suspect.";
const aide = `node programmes/publier.mjs mon-jeu.ricochet "Que doit faire le joueur ?" --droits
node programmes/publier.mjs etat NUMERO
node programmes/publier.mjs reprendre NUMERO --confirmer
node programmes/publier.mjs retirer NUMERO --confirmer
${avertissement}
--droits confirme que tu as le droit de diffuser toutes les ressources et que le fichier peut être public.`;

function compte(creation) {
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
    "Compte indisponible. Vérifie le fichier privé .ricochet/ricochet-cle-privee.txt de ton dossier personnel.",
  );
}

async function appel(route, cle, corps, reprise) {
  const headers = { Authorization: "Bearer " + cle };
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
    throw Error("Connexion interrompue. Vérifie tes envois dans Découvrir avant de renvoyer le jeu.");
  }
  if (!r.ok) throw Error(d.erreur || "Ricochet est indisponible. Réessaie plus tard.");
  return d;
}

function source(fichier, description) {
  if (!/\.ricochet$/i.test(fichier)) throw Error("Choisis un fichier .ricochet.");
  let donnees;
  try {
    const stat = lstatSync(fichier);
    if (!stat.isFile() || stat.size > max) throw Error();
    donnees = readFileSync(fichier);
  } catch {
    throw Error("Fichier ordinaire requis, limité à 256 Kio.");
  }
  let jeu;
  try {
    jeu = interpreter(donnees);
  } catch (e) {
    throw Error(e instanceof SyntaxError ? "Le fichier ne contient pas de JSON lisible." : e.message);
  }
  if (jeu.format !== 2) throw Error("La publication accepte le format 2. Le format 3 reste local.");
  if (description.trim().length > 240) throw Error("Écris une description de 240 caractères au plus.");
  const corps = JSON.stringify({ jeu, description: description.trim(), droits: true });
  if (Buffer.byteLength(corps) > max) throw Error("Le jeu et sa fiche dépassent 256 Kio.");
  return corps;
}

export async function publier(args) {
  const [a, b, accord] = args;
  const consultation = a === "etat" && args.length === 2;
  const gestion = ["reprendre", "retirer"].includes(a) && accord === "--confirmer" && args.length === 3;
  const envoi = accord === "--droits" && args.length === 3 && b.trim() && a.endsWith(".ricochet");
  if ((!envoi && !consultation && !gestion) || (!envoi && !valide.test(b))) throw Error(aide);
  const corps = envoi ? source(a, b) : null;
  const cle = compte(Boolean(envoi));
  let ticket = b;
  if (envoi) {
    console.log(avertissement);
    const numero = randomBytes(16).toString("hex");
    const reponse = await appel("", cle, corps, numero);
    ticket = reponse.ticket;
    if (!valide.test(ticket)) throw Error("Reçu illisible. Vérifie tes envois dans Découvrir.");
    console.log("Envoi reçu. Garde ce numéro", ticket);
  }
  if (gestion) {
    const r = await appel("/" + ticket + "/" + a, cle, "{}");
    console.log(r.motif);
    return 0;
  }
  const fin = Date.now() + (envoi ? 90000 : 0);
  let attente = 3000;
  for (;;) {
    const d = await appel("/" + ticket, cle);
    if (d.etat !== "attente" || Date.now() >= fin) {
      console.log(d.motif);
      if (d.etat === "visible") {
        console.log(adresse + "/#jeu-" + ticket);
        return 0;
      }
      if (d.etat === "attente") console.log("Suivre cet envoi avec node programmes/publier.mjs etat", ticket);
      if (["doute", "refuse"].includes(d.etat))
        console.log("Tu peux corriger et renvoyer le fichier maintenant.");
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
    process.exitCode = await publier(process.argv.slice(2));
  } catch (e) {
    console.error(e.message);
    process.exitCode = 1;
  }
}
