# Ajouter un jeu pendant que Ricochet est ouvert

Cette branche ne sert qu'à un contrôle sur une machine Windows neuve de GitHub.

Ricochet s'ouvre avec un seul jeu, Col de braise. La recherche l'ouvre, puis ne trouve pas Perles jumelles. Pendant une nouvelle partie, une seconde sélection arrive sur le disque avec Perles jumelles. Au retour dans la galerie, la nouvelle carte doit être là, s'ouvrir et se jouer, dans la même application restée ouverte.

Les jeux, les images et les licences viennent, octet pour octet, de Ricochet Public 5. Seuls les index sont réduits aux deux cartes. Le programme est compilé à partir des mêmes sources que Ricochet, avec une option réservée à ce contrôle : il connaît deux sélections au lieu d'une et refuse toutes les autres. Ce n'est pas une édition à installer. `paquet/recu.json` donne l'empreinte de chaque fichier.
