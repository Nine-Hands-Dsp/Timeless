# Timeless — NINE HANDS | DSP

Delay VST3 (Windows et macOS) qui réunit en un seul rack les douze delays les plus célèbres : les bandes et le tambour magnétique des années 60-70, les pédales analogiques à BBD, la pédale numérique de scène et les racks numériques des grands studios.

<p align="center">
  <a href="https://github.com/Nine-Hands-Dsp/Timeless/releases/latest/download/Timeless-VST3-Windows.zip"><img alt="Télécharger pour Windows" src="https://img.shields.io/badge/%E2%AC%87%20T%C3%A9l%C3%A9charger-Windows-0078D6?style=for-the-badge"></a>
  <a href="https://github.com/Nine-Hands-Dsp/Timeless/releases/latest/download/Timeless-VST3-macOS.zip"><img alt="Télécharger pour macOS" src="https://img.shields.io/badge/%E2%AC%87%20T%C3%A9l%C3%A9charger-macOS-111111?style=for-the-badge&logo=apple&logoColor=white"></a>
  <br>
  <a href="https://github.com/Nine-Hands-Dsp/Timeless/releases/latest/download/Timeless-Notice.pdf"><img alt="Télécharger la notice (PDF)" src="https://img.shields.io/badge/%F0%9F%93%96%20Notice-PDF-919496?style=for-the-badge"></a>
  <br>
  <a href="https://github.com/Nine-Hands-Dsp/Timeless/releases/latest"><img alt="Dernière version" src="https://img.shields.io/github/v/release/Nine-Hands-Dsp/Timeless?label=derni%C3%A8re%20version&color=ffa040"></a>
</p>

## Les douze machines

| Famille | Machine | D'après |
|---|---|---|
| Bande et tambour | Space Tape | Roland RE-201 Space Echo (3 têtes, wow et flutter, auto-oscillation) |
| | Plex Tape | Maestro Echoplex EP-3 (préampli FET, slapback) |
| | Drum Echo | Binson Echorec 2 (tambour magnétique, 4 têtes, préampli à lampe) |
| BBD analogiques | Memory Lane | Electro-Harmonix Deluxe Memory Man (2 x MN3005, compander, chorus / vibrato) |
| | Bucket 300 | Boss DM-2 (MN3005, 300 ms) |
| | Green Copy | MXR Carbon Copy (600 ms, modulation triangle) |
| Pédale numérique | Compact Digital | Boss DD-3 (12 bits, 7 kHz) |
| Racks de studio | Dynamic Digital | TC Electronic 2290 (16 bits, ducking) |
| | Rack 42 | Lexicon PCM42 (12 bits à gain variable, VCO) |
| | British Digital | AMS DMX 15-80S (18 kHz constants) |
| | Eighties Rack | Roland SDE-3000 (12 bits compandés, 17 kHz) |
| | Ultra Mod | Eventide H3000 (modulation stéréo) |

## Moteur

- **Suréchantillonnage x2** à phase linéaire, avec compensation exacte : l'écho tombe pile au temps réglé et le plugin n'ajoute **aucune latence**.
- **Bandes et tambour** : têtes de lecture réelles (1 / 2 / 3 pour le Space Echo, 4 têtes en noire, croche, croche pointée et double croche pour l'Echorec), glissé de vitesse de bande quand le temps change, wow et flutter, bosse de tête, saturation asymétrique dans la boucle.
- **BBD** : bande passante qui suit l'horloge (plus l'écho est long, plus il est sombre, comme les puces MN3005), compander 2:1 façon NE570 à chaque passage, bruit d'horloge.
- **Numériques** : passage strictement linéaire (perte à 10 kHz identique à 1 kHz sur les racks propres), quantification d'époque (12, 13, 14 ou 16 bits, gain variable sur PCM42 et SDE-3000), entrée analogique saturée sans repliement, fondu sans clic quand le temps change.
- **Saturations sans repliement** (ADAA + x2) : bruit hors harmoniques entre −53 et −90 dB, même entrée poussée de +18 dB.
- **Stabilité** : réinjection jusqu'à 120 % (auto-oscillation), sortie bornée à 0 dBFS, jamais d'emballement.
- **Stéréo** : Mono, Stereo (modulation en quadrature), Ping-Pong, Wide (côté droit 7 % plus long).
- **Jeu** : synchro au tempo (1/32 à la ronde, pointées et triolets), TAP tempo, FREEZE (répétition infinie), TRAILS, KILL DRY, inversion de la réinjection, DUCK (l'écho s'efface sous le jeu).
- Charge processeur : 2 à 5 % d'un cœur (48 kHz, stéréo, 4 têtes, modulation).

## Commandes

DRIVE (entrée), TIME, FEEDBACK, LOW CUT, HIGH CUT, WOW / MOD, RATE, AGE (usure de la bande, des têtes et des puces), DUCK, MIX. Écran : carte des échos, tonalité des répétitions, mouvement, têtes de lecture. MIDI Learn sur tous les réglages (aucun CC par défaut), 20 presets d'usine, presets utilisateur (`Documents/Nine Hands DSP/Timeless`), fenêtre de 60 à 150 %, réglage Glow.

## Installation

Les boutons ci-dessus téléchargent toujours la dernière version.

- **Windows** : décompresser et copier `Timeless.vst3` dans `C:\Program Files\Common Files\VST3`.
- **macOS** : décompresser et copier `Timeless.vst3` dans `~/Library/Audio/Plug-Ins/VST3` (le plugin est signé ad hoc ; au premier lancement, autoriser si besoin dans Réglages Système > Confidentialité et sécurité).

Dans Reaper, le plugin apparaît sous le nom **Timeless (NINE HANDS | DSP)**.

## Compilation

JUCE 8.0.15 (récupéré par CMake) :

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

`tools/manual.py` génère la notice PDF à partir des captures de `tools/render`. `tools/render` compile le plugin sous Linux, vérifie le moteur (temps de chaque machine, niveau, stabilité à 120 %, charge, bypass) et exporte des captures ; `TimelessRender analyse` mesure la perte par répétition et le repliement des saturations.

Interface : anti-gel v2 (rendu logiciel sous Windows, aucun calcul lourd dans `paint`, chien de garde), aucun appel à l'hôte depuis le thread audio.
