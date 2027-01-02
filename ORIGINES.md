# Crédits et licences

Chaque jeu garde ses crédits dans son dossier.

| Jeu | Crédits | À citer |
| --- | --- | --- |
| Catastrophes | cette page et [les bruitages](catastrophes/CREDITS-SONS.md) | selon chaque bruitage |
| Chut | [crédits de Chut](jeux/chut/ORIGINES.md) | SADIE II, Apache 2.0 |
| Le marteau | [crédits du marteau](jeux/marteau/ORIGINES.md) | SADIE II, Apache 2.0 |
| Le Village et la Maison des marées | [crédits du Village](jeux/village/ORIGINES.md), [bruitages](jeux/village/SONS.md) | 100STYLE, CC BY 4.0 |
| La ruelle du port | [crédits de la ruelle](jeux/ruelle/ORIGINES.md), [bruitages](jeux/ruelle/SONS.md) | 100STYLE, CC BY 4.0 |
| Les petits mondes | [crédits des petits mondes](jeux/petits-mondes/ORIGINES.md), [bruitages](jeux/petits-mondes/SONS.md) | base de mouvements de la CMU |
| Le renard qui boude | [crédits du renard](jeux/renard/ORIGINES.md), [bruitages](jeux/renard/SONS.md) | base de mouvements de la CMU |
| La descente aux lanternes | [origines de la descente](jeux/lanternes/ORIGINES.md) | Three.js, MIT ; tout le reste est original |
| L’atelier | [origines de L’atelier](jeux/atelier/ORIGINES.md) | SADIE II, Apache 2.0 ; Jolt Physics et meshoptimizer, MIT ; tout le reste est original |
| La route aux pastèques | [crédits de la route](jeux/pasteques/ORIGINES.md) | Jolt Physics et meshoptimizer, MIT ; tout le reste est original |
| Le convoi | [crédits du convoi](jeux/convoi/ORIGINES.md) | base de mouvements de la CMU ; 100STYLE, CC BY 4.0 |
| Les promenades | [la côte](jeux/promenades/scene/sources/escales/estuaire/ORIGINES.md), [la poste](jeux/promenades/scene/sources/escales/postier/ORIGINES.md), [l’horloge](jeux/promenades/scene/sources/escales/rouages/ORIGINES.md) | voir chaque page |
| Le relais des toits | [crédits du relais](jeux/relais/ORIGINES.md) | voir la page |
| Le salon de soin | [crédits du salon](jeux/soin/ORIGINES.md) | voir la page |
| L’île-cube | [présentation de l’île-cube](jeux/cube/README.md) | Three.js, MIT |

## Catastrophes et le lecteur programmable

Les sources originales de Ricochet, le décor de Catastrophes, ses formes
calculées, les défis et les exemples du lecteur programmable sont fournis
sous [licence MIT](LICENSE). La capture montre le jeu en fonctionnement.

Les éléments suivants conservent leurs licences propres, même lorsqu’ils
sont fournis dans le fichier de ressources de la version.

- Three.js 0.188.0, les auteurs de three.js, [licence MIT](catastrophes/vendor/LICENCE-three.txt).
  Le lecteur utilise les modules principaux, GLTFLoader, BufferGeometryUtils
  et SkeletonUtils.
- Rapier 3D 0.21.0 de Dimforge calcule la physique. L’[interface JavaScript](catastrophes/vendor/LICENCE-rapier.txt) et le [moteur Rust](catastrophes/vendor/LICENCE-rapier-rust.txt) sont sous licence Apache 2.0.
  Le [relevé Rust](catastrophes/vendor/DEPENDANCES-rapier-rust.txt) distingue les onze versions repérées dans le binaire WebAssembly des versions de référence des notices. Le paquet amont ne donne pas de liste exhaustive des bibliothèques liées.
  Il comprend aussi [base64-js 1.5.1](catastrophes/vendor/LICENCE-base64-js.txt) de Jameson Little et [tslib 2.4.1](catastrophes/vendor/LICENCE-tslib.txt) de Microsoft.
- Bruitages de papier, de carton et d’environnement, [auteurs, sources,
  licences et transformations](catastrophes/CREDITS-SONS.md).
  Les familles grave, tôle, roulement et souffle sont des synthèses originales.

Les bateaux, les véhicules et le mobilier utilisent six fichiers GLB produits
pour cette ville. Les formes des météores sont calculées. Le fichier
[ressources.json](ressources.json) identifie les fichiers extérieurs à Git
et leurs empreintes SHA-256. Le lanceur confirme leur correspondance avant
de les ouvrir. Cette vérification ne remplace pas la vérification des droits.

Le jeu de la ville est un programme intégré après relecture. Le lecteur de
créations personnelles utilise un format distinct. Aucune soumission extérieure
ne peut rejoindre les scripts de la ville à travers ce lecteur.
