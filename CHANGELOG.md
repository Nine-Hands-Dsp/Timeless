# Timeless - historique des modifications

## 1.2.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 1.2.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 1.1.1 (25 déc. 2026)
- Barre de presets : les flèches ◀ ▶ restent toujours affichées, même pendant un réglage, et un clic agit aussi à ce moment-là.
- Le menu des presets s'ouvre centré sur la barre.
- L'écran des presets n'est plus jamais vide.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Menus communs avec une majuscule à chaque mot.

## 1.1.0 - 25/12/2026

- Nouveau réglage SPRING : réverbe à ressort réglable, mélangée aux échos.
- Nouveau réglage DIFFUSE : adoucit et épaissit les répétitions, des échos nets jusqu'à une nappe d'ambiance.
- Nouveau bouton de suréchantillonnage (OS) dans l'en-tête : OFF, 2X (par défaut) ou 4X, aussi dans le menu clic droit et assignable en MIDI ; changement sans clic.
- Machines numériques plus propres : plus de distorsion ni de repliement quand les répétitions sont fortes, son parfaitement transparent en dessous de 0 dBFS.
- Rack 42 et Eighties Rack : coloration d'entrée plus fidèle, plus de grain parasite à faible niveau.
- Machines à bande : saturation plus naturelle dans les aigus, souffle constant quel que soit le suréchantillonnage.
- Machines analogiques : léger sifflement d'horloge réaliste qui suit l'âge.
- Retard exact au sample près sur les machines numériques sans modulation.
- Changement de machine plus propre, sans discontinuité.
- Changement de preset sans creux de niveau.
- Trois nouveaux presets : Space Tape - Echo + Spring, Ultra Mod - Diffused Ambience, Rack 42 - Diffused Vocal ; Dub Echo et Drum Echo Swell utilisent les nouveaux réglages.
- Interface : plus de cadres autour des boutons et des zones ; potards nets (sans flou) ; ligne d'état sans scintillement.
- Compilation locale : scripts Windows et macOS mis à jour (JUCE téléchargé sans git).

## 1.0.5 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.0.4 (18 déc. 2026)
- Fusion de la version GitHub et de la version du NAS.
- Repris de GitHub : menu Plugin size > Default size (taille des nouvelles fenêtres), ligne d'état sans scintillement.
- Repris du NAS : vu-mètres sans scintillement (dernière valeur gardée entre deux paquets audio de REAPER), nom du preset affiché tout de suite au changement de preset, taille de fenêtre gardée pour la session seulement, compilation locale sans git (JUCE local ou archive zip).

## 1.0.3 (6 déc. 2026)
- Changement de preset (flèches, menu, A / B, MIDI) : le nom du preset s'affiche tout de suite, sans ligne d'état d'un réglage ni étoile « modifié » (plus de 2 réglages qui bougent dans la même image = changement de preset).

## 1.0.2 (6 déc. 2026)
- Ligne d'état : plus de clignotement en touchant un réglage. Son fondu repartait vers le bas dès qu'il atteignait 100 %, puis remontait (opacité 100 % / 89 % une image sur deux, nom du preset visible en transparence) ; il reste maintenant immobile une fois arrivé.
- Vu-mètres : plus de scintillement. REAPER envoie l'audio par paquets : quand aucun paquet n'arrivait entre deux images, les vu-mètres retombaient puis remontaient à l'image suivante. Ils gardent maintenant la dernière valeur reçue en attendant le paquet suivant (jusqu'à ~165 ms).

## 1.0.1 (30 nov. 2026)
- Taille de la fenetre : a chaque ouverture d'un projet, d'une chaine ou d'un preset, la fenetre s'ouvre a la taille par defaut choisie (clic droit > Plugin size > Default size). Une taille choisie pour une seule fenetre reste valable jusqu'a la fermeture de REAPER.

