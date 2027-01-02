# Mettre ton jeu dans Découvrir

[English](publier.en.md) · [Ouvrir Découvrir](https://ricochet-jeux.pages.dev/?lang=fr#publier)

Après vérification, ton jeu, son fichier et ton nom de créateur seront publics.
Ricochet refuse les contenus sexuels, haineux ou choquants, les arnaques, les copies évidentes, les jeux vides ou en panne, les fichiers trop lourds et le code suspect.

## Avec ChatGPT, Claude ou une autre IA, sans terminal

Une simple discussion suffit. Tu n’as rien à installer.

1. Dans Découvrir, ouvre **Publier un jeu**, écris ton idée et clique sur **Copier le message pour mon IA**. Colle ce message dans ta discussion. Il contient toutes les règles et un exemple complet.
2. Ton IA te rend une page HTML, en fichier ou en code. Dépose le fichier dans Découvrir, ou colle le code dans **Ou colle le code**.
3. Découvrir traduit la page en jeu Ricochet, directement dans ton navigateur. Joue une partie. Tu essaies la traduction, celle que recevront les joueurs, et non ta page d’origine.
4. Clique sur **Continuer**, remplis la fiche, puis envoie le jeu. Il passe le même contrôle que les autres.

Si une partie du code n’est pas comprise, Découvrir refuse la page au lieu de publier un jeu différent. Il affiche alors un message à recopier dans ta discussion. Ton IA corrige, et tu déposes la nouvelle page. Il faut parfois plusieurs allers-retours, et certains jeux ne passent pas.

### Ce que la traduction accepte

- Un petit jeu en 2D, pour un ou deux joueurs, au clavier, à la souris ou au pavé tactile. Pour un jeu en 3D, envoie un fichier `.ricochet`.
- La page doit suivre la forme donnée dans le message. Une page HTML faite autrement est le plus souvent refusée. Donne alors le message affiché à ton IA pour qu’elle la réécrive.
- Les dessins sont faits de formes, de textes et de petits dessins en points. Les sons sont des notes simples. Les images, les sons, les polices et les bibliothèques à charger ailleurs ne passent pas.
- Une liste qui grandit pendant la partie garde 64 éléments au plus. Une image affiche moins de 400 formes et 20 textes au plus. Un jeu très long, ou qui calcule beaucoup à chaque image, est refusé.

Pour partir d’un jeu déjà publié, ouvre-le dans Découvrir et choisis **Modifier ce jeu**, si son auteur l’a permis.

## Avec un fichier `.ricochet`

1. Dépose ton fichier `.ricochet`, en 2D ou en 3D. Vérifie le titre, le pseudonyme et la version. Évite toute donnée personnelle.
2. En une phrase, dis au joueur quoi faire. Confirme que tes ressources sont à toi ou libres de diffusion. Conserve les crédits nécessaires.
3. Clique sur **Envoyer et publier après contrôle**. Le jeu apparaît dans **Mes jeux**. Ricochet joue, vérifie le programme, lit les textes et examine des images de la partie. Une capture sert de couverture.

Le contrôle rejoue le trajet enregistré dans ton fichier, puis essaie quelques touches. Sans trajet, il joue seul quelques secondes. Un dessin ou une couleur que ces images ne montrent pas ne bloque jamais la publication. Avant l’envoi, `node programmes/essayer.mjs mon-jeu.ricochet` joue la même partie chez toi et dit s’il y a quelque chose à corriger. Elle ne lit ni les textes ni les images.

Un contrôle favorable rend le jeu jouable dans Découvrir. La mise à jour peut prendre une minute ou plus. Si une correction est nécessaire, lis le motif et renvoie la fiche ou le fichier corrigé. Un doute ou une panne laisse le jeu hors ligne. Une version déjà publiée reste disponible pendant la vérification d’une mise à jour.

Le fichier et la fiche doivent tenir dans 256 Kio. Tu peux proposer dix jeux par heure. Les comptes d’une même connexion peuvent en proposer trente au total par heure. Le premier jeu accepté réserve ton pseudonyme à ton compte. Découvrir reçoit un fichier `.ricochet` ou une page HTML qu’il sait traduire. Le code de la page n’est ni exécuté ni publié, seul le jeu traduit l’est. Un fichier JavaScript seul et les ressources à télécharger ailleurs ne sont pas acceptés.

## Avec un agent qui a un terminal

Cette commande envoie un fichier `.ricochet`. Une page HTML se dépose dans Découvrir.

À la racine du dossier téléchargé, après ton accord explicite pour la publication, ton nom public et les droits des ressources, l’agent lance une seule commande.

```sh
node programmes/publier.mjs --fr mon-jeu.ricochet "Clique quand l’étoile est dans le cercle." --droits
```

Garde le numéro de l’envoi. Si la connexion coupe avant de l’afficher, refais la même commande avec `--reprise` et le numéro de reprise affiché juste avant. Le jeu ne part pas deux fois. Le code de sortie 0 accompagné du lien confirme la publication. Le code 2 indique une attente ou un doute, le code 1 un refus, une indisponibilité ou une erreur. Relis le statut avant de refaire un envoi interrompu.

```sh
node programmes/publier.mjs --fr etat NUMERO
```

## Garder la main sur ton jeu

Le navigateur et la commande créent chacun une clé privée au premier usage. Sauvegarde-la dans **Mes jeux**. Pour retrouver les envois de l’agent dans le navigateur, utilise **Importer ma clé** et choisis le fichier `.ricochet/ricochet-cle-privee.txt` de ton dossier personnel. La clé sert à identifier ton compte. Garde-la hors du dépôt, des conversations et du fichier du jeu. Sans elle, tu ne pourras plus modifier tes publications.

- **Mettre à jour** garde le même identifiant et le même pseudonyme. Augmente la version, par exemple de 1.0.0 à 1.0.1, puis renvoie le fichier.
- **Reprendre la version précédente** rétablit l’édition acceptée qui précède celle en ligne.
- **Retirer mon jeu** ferme l’accès à toutes ses versions dans Découvrir. Les copies déjà téléchargées restent chez les joueurs. Après ton propre retrait, tu peux renvoyer le même jeu avec un autre identifiant depuis ce compte. Tu peux aussi annuler un envoi en attente.

Ton agent peut reprendre la version précédente avec `node programmes/publier.mjs --fr reprendre NUMERO --confirmer` ou retirer ton jeu avec `node programmes/publier.mjs --fr retirer NUMERO --confirmer`. Donne-lui le numéro de l’envoi concerné et autorise explicitement le geste.

Un joueur peut **Signaler** un jeu. Deux signalements de la même version par des comptes et des connexions distincts la masquent en attendant son examen. Chaque compte et chaque connexion peuvent faire dix signalements par heure. Pour proposer un changement au logiciel Ricochet, passe par [une demande de fusion](../CONTRIBUTING.md).
