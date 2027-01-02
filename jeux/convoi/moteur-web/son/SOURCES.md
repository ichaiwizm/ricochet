# D'où viennent les valeurs du son
Dans l'atelier, l'épisode et la maison muette, aucun enregistrement : tout est calculé. Les promenades, elles, font entendre de vraies prises, dont les sources et licences sont dans [les crédits des promenades](../../../promenades/README.md#sources-et-crédits). Une seule mesure y entre, celle d'une tête (ci-dessous). Les prises ci-dessous ont servi à comparer.

## La tête, livrée dans l'app
- `TeteDonnees.hpp` est tiré de **SADIE II**, version 2-2 (18/06/2024), sujet D2, une tête KEMAR : réponses de deux oreilles à 8802 directions, à 1,20 m. Audio Lab, University of York (Cal Armstrong, Lewis Thresh, Gavin Kearney).
- Licence **Apache 2.0**, lue à la source le 31/12/2026 : [page de la base](https://www.york.ac.uk/sadie-project/database.html), [dépôt Zenodo, doi 10.5281/zenodo.12092466](https://zenodo.org/records/12092466), et l'en-tête du fichier. Elle permet l'usage commercial et la redistribution, modifiée ou non.
- Ce qu'elle demande : joindre le texte de la licence ([licences/SADIE-II.txt](licences/SADIE-II.txt)), garder « Copyright 2018, University of York », dire que c'est modifié. La base demande aussi de citer : Armstrong, Thresh, Murphy, Kearney, *A Perceptual Evaluation of Individual and Non-Individual HRTFs: A Case Study of the SADIE II Database*, Applied Sciences 8(11), 2029, 2018, [doi 10.3390/app8112029](https://doi.org/10.3390/app8112029).
- Fichier pris : `D2_HRIR_SOFA.zip` (md5 f555491d1b6b1a108bb4d26b63ad84a4), dedans `D2_48K_24bit_256tap_FIR_SOFA.sofa` (sha256 bb4f3d4126e686f438c4dcd8c11541e62393c0d90db1da6f17d1dd13d01c8ef7).
- Modifications, faites par `outils/tete/graver.py` : tête rendue symétrique, spectres lissés au douzième d'octave, phase minimale en 48 points, une direction tous les 10° de tour et 15° de hauteur, retard entre oreilles rangé à part, volume ajusté par direction.

## Mesures
- Coup de feu à 3 m dans l'axe, .308 et 9 mm (4000 et environ 3000 Pa, claquement 1500 Pa) : Maher et Routh, AES 141, 2016.
- Claquement d'une balle supersonique : formule de Whitham. Explosion : formule de Sadovsky.
- Durée d'un choc : Hertz. Notes d'une pièce : poutre et plaque libres, corrigées pour les pièces trapues.
- Obstacles : loi de masse à travers, Maekawa par le bord. Air : ISO 9613-1, courbe approchée.
- Pertes : bois 1,6 à 1,8 % (Gilford et Gibbs, IOA) ; brique et béton 1 % (ICSV 2017).
- Coups de feu, crête à l'oreille du tireur : 9 mm 160 à 163 dB, calibre 12 152 à 161, 5,56 159 à 171, .308 159 à 173 (relevés publiés sur les armes de chasse et d'ordonnance).
- Moteur : chaque combustion pousse une bouffée dans l'échappement, qui résonne dans le collecteur, le pot et le silencieux. Même méthode que Baldan et al. (2015), engine-sim (AngeTheGreat), enginesound (DasEtwas), le pont de BeamNG, Pulse-Train-Resonator (arXiv 2603.09391) et le brevet US 5835605 ; claquement du diesel : travaux de Purdue.
- Roulement d'un pneu : CNOSSOS-EU, coefficients de 2020 (lus dans NoiseModelling, `RoadCnossos_2020.json`) : 102,8 dB pour une voiture et 105,8 dB pour un camion moyen à 70 km/h, répartis sur leurs roues.
- Un jet chante autour de 0,2 fois sa vitesse sur son diamètre (Strouhal) ; sa puissance suit la cinquième puissance du nombre de Mach.
- Un feu bat à 1,5 sur la racine de son diamètre (Cetegen).

## Estimations
Six décibels de moins pour un pneu sur l'herbe ou la terre ; part d'un feu, d'un frein, d'un ressort à lames et d'un frottement qui part en bruit ; nombre et force des craquements du bois ; débit d'air de la mèche et des trous d'un fumigène ; froissement d'une étoffe et des grains d'un sac ; part de l'air chassé par une porte qui claque ; énergie d'une amorce qui s'entend. Toutes calées à l'oreille des courbes, jamais sur un seul enregistrement.
Part d'un choc qui part en vibration (0,3 %), en bruit de surface, part du frottement qui s'entend, vitesse d'une fissure, ce que renvoie le paysage (12 %), souffle du plomb et du .22, pertes de la pomme, vent dans l'oreille.

Niveau d'un feuillage au vent (65 dB à cinq mètres par 10 m/s), part du bruit d'un feuillage écrasé, course d'un sac de sable qui s'étale (150 kPa), part du bord d'une porte qui touche vraiment (un quart) et part de ses planches qui claquent.

## Prises comparées, toutes CC0
- The Free Firearm Sound Library (Still North Media) : AR-15, Mosin, Ruger, S&W 642, Tikka, Walther.
- Freesound : 655622 et 418861 (brique), 709665 (brique sur la terre), 577455 et 723568 (bois), 537755 (planches), 540913 (briques), 149418 (pommes), 181277 (tôle), 789388 (balle dans la terre).
- Freesound, licence relue sur chaque page le 29/12/2026 :
  - camion 435656, 487161, 406885, 443319, 438098 ; jeep 234902, 840649, 772236, 726654, 438109 ;
  - pistolet 828786, 377786 ; pompe 882375, 408099, 233044 ; fusil d'assaut 184750, 395572 ; mitrailleuse 538302, 387692, 486042 ; .308 764954 ; roquette 249298, 675581, 438531 ;
  - grenade 520053, 554807 ; grenade à gaz 551429 ; feu de camp 536935, 588401 ; grand feu 698209, 483323 ;
  - corps 504626, 266346 ; sac de sable 623691, 481107 ; portière 842580, 379916, 538947 ; porte en bois 232931, 136537, 389811, 330395, 138084 ;
  - arbre qui tombe 515313, 515312, 494071, 139952 ; branche qui casse 354104, 444007, 379211 ; feuilles au vent 848978, 865353, 864398, 627528 ; fusil manié 675009, 725403 ;
  - freins 188174, 513360 ; pneus sur gravier 251662, 251661, 529225.
