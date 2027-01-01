# Modifier Ricochet

Pour changer le lecteur ou les outils, crée une branche dans ta copie. Lance
`node --test programmes/essais.test.mjs verification.mjs`, puis essaie le jeu au clavier et au
pavé tactile. Vérifie la pause et la sortie. Si tu modifies le dessin, joins des
captures avant et après. Indique les éléments repris et leur licence.

Ouvre une demande de fusion vers la branche principale. Le responsable compare
les changements et examine leur provenance avant de décider. Les contrôles
automatiques ne fusionnent rien et ne déploient rien.

Sur Linux, depuis une copie de confiance, prépare un dossier neuf avec
`git archive` de la révision à contrôler. Lance `bash controle/isoler dossier`.
Il faut Node.js 20 ou plus, Bubblewrap et les espaces de noms Linux. Les tests
ne reçoivent ni jeton ni accès réseau. Ils écrivent dans un espace temporaire
en mémoire. Le code de la proposition reste en lecture seule.

Pour proposer un jeu, utilise [Découvrir](programmes/publier.md). Les demandes de fusion sont réservées aux modifications de Ricochet.
