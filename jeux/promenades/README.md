# Trois promenades à jouer

Ouvre le terminal à la racine du dépôt, avec Node.js 20 ou plus récent. La première commande télécharge une archive commune d’environ 21 Mo et en vérifie l’empreinte. Ensuite tu peux jouer sans connexion.

| Monde | Commande | Premier geste |
| --- | --- | --- |
| Les îles de verre | `node jeux/promenades/jouer.mjs estuaire` | Clique dans le cercle sur la plage pour y mener le voilier. Après la traversée, essaie la régate. |
| La poste de poche | `node jeux/promenades/jouer.mjs postier` | Touche l’enveloppe près du colis. Utilise **Demi-tour** pour chercher au dos du comptoir. Il y a deux lettres à livrer. |
| Le mouvement | `node jeux/promenades/jouer.mjs rouages` | Clique sur une roue et regarde les étoiles s’allumer. Après les quatre suites, le balancier lance le défi à rebours. |

Fais glisser la maquette avec un doigt sur le pavé tactile ou tourne-la avec les flèches. Les touches + et − règlent la distance. **À pied** permet de se promener dans le décor. **Échap** affiche les commandes, la pause et la sortie. Au port, le son est coupé jusqu’à ce que tu l’actives.

## Changer une règle

Dans `scene/mondes/<lieu>/decouverte.json`, change un indice ou l’ordre des étapes. Relance la commande. Les [règles du jeu](moteur-web/moteur/escales/) utilisent le même code C++ que la maquette de bureau. Le navigateur exécute ce moteur avec WebAssembly. Le [dessin WebGL 2](scene/rendu.js), les [gestes](scene/promenade.js) et le [son](scene/rivage.js) ont leur propre mise en œuvre pour le navigateur. Les reflets et le mixage peuvent différer.

Pour modifier le [moteur](moteur-web/), travaille dans une seconde copie neuve du dépôt. Depuis `jeux/promenades`, avec GNU Make, Emscripten 3.1.69 et Python 3 disponibles, lance ces trois commandes.

```sh
node extraire.mjs
make -C moteur-web -j2
python3 -m http.server 8021 --bind 127.0.0.1 --directory scene
```

Ouvre `http://127.0.0.1:8021/promenade.html?lieu=rouages`. L’extraction vérifie les empreintes des fichiers et s’arrête si l’un d’eux existe déjà. La compilation remplace uniquement `lecteur.mjs` et `lecteur.wasm` dans la scène. Arrête le serveur avec Ctrl+C. Le lanceur habituel garde le lecteur vérifié de la version.

## Sources et crédits

- [La côte, le bateau et les poissons](scene/sources/escales/estuaire/ORIGINES.md)
- [Les personnages et la poste](scene/sources/escales/postier/ORIGINES.md)
- [L’horloge et ses engrenages](scene/sources/escales/rouages/ORIGINES.md)

Ces notices expliquent la reconstruction des formes depuis `scene/` et indiquent les références visuelles. Les images du catalogue sont des captures du jeu. Les modèles déjà convertis, les vignettes d’origine, les bruitages et le lecteur compilé sont identifiés dans [l’inventaire de la version](ressources.json). Les sources Ricochet relèvent de la [licence MIT](../../LICENSE).

Les 37 bruitages du port ont leurs propres droits. Les [crédits par prise](scene/sources/escales/estuaire/prises.json) et [par variante](scene/mondes/commun/sons/sons.json) donnent les pages des auteurs et les empreintes. Eelke, Nicholas A. Judy, callumgrgbrrgbrvb, monte32, pflanigan et tec studios (tec_studio) ont fourni des prises sous [CC0](https://creativecommons.org/publicdomain/zero/1.0/). Les deux extraits de [Simpson Lake Shore](https://archive.org/details/aporee_51993_59367) de Pierrot Desperes portent la [marque Domaine public](https://creativecommons.org/publicdomain/mark/1.0/).

Les notices du lecteur compilé sont conservées pour [Emscripten](LICENCES/Emscripten.txt) (option MIT), [musl](LICENCES/musl.txt), [libc++](LICENCES/libcxx.txt), [libc++abi](LICENCES/libcxxabi.txt), [libunwind](LICENCES/libunwind.txt) et [compiler-rt](LICENCES/compiler-rt.txt).
