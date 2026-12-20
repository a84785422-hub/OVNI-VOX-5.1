# OVNI VOX v5 — VOCAL LOOPS et VOCAL PRE-DROP (VST3)

Plugin instrument VST3 / Standalone (JUCE 8, C++17) dédié aux **vocals** : tu écris un texte, OVNI VOX le dit avec une
voix neuronale studio 44,1 kHz (français ou anglais, femme ou homme) et le **monte directement sur le BPM**, soit en
**boucle vocale** prête à tourner, soit en **montée pré-drop** qui accélère jusqu'au drop. Pas de kick ni de batterie.

## Nouveautés v5
* **Fonction CHANTER retirée** (et tout le moteur de mélodie / correction de hauteur).
* **Aucun effet** : la section FX (pitch, filtre, EQ, delay, reverb) et le MIDI PITCH sont supprimés. La voix sort
  sèche, telle que le modèle la produit. Seuls restent des gestes techniques neutres : passe-haut 50 Hz anti-rumble,
  un gain unique pour tout le rendu (crête à -1 dBFS, aucune compression) et des fondus anti-clic de 2 à 8 ms.
* **Deux modes** : `VOCAL LOOP` et `VOCAL PRE-DROP` (voir plus bas).
* **Beaucoup plus rapide** :
  * moteur préchargé à l'ouverture du plugin ;
  * chaque prise est **mémorisée** (texte + voix + débit + qualité) : changer de BPM, de forme, de longueur,
    de placement ou de blanc avant le drop ne relance **pas** la voix, le nouveau montage sort en quelques millisecondes ;
  * pendant une génération longue, un **aperçu rapide** arrive d'abord puis est remplacé par la version STUDIO ;
  * toutes les modifications en cours sont annulées dès que tu changes un réglage (plus d'attente inutile) ;
  * le moteur utilise tous les cœurs physiques du processeur.
* **Qualité** : `RAPIDE` (5 étapes), `STUDIO` (10, par défaut), `ULTRA` (16).
* **EXPORTER WAV** (WAV 24 bits dans `Documents\OVNI VOX`) et **GLISSER LE WAV >** (maintenir le clic et déposer
  directement dans une piste du DAW).
* Nouveau titre en police **Black Ops One** et logo **tête d'alien**.

## VOCAL LOOP
* **1 ligne = 1 phrase** (retour à la ligne, `.`, `!` ou `?`). Les virgules restent dans la phrase (respiration).
* **PLACEMENT** :
  * `1 LIGNE = 1 MESURE` : chaque phrase démarre sur le temps 1 et remplit sa mesure (ou 2 / 4 mesures si elle est
    longue). Le débit est ajusté par le modèle lui-même (aucun time-stretch), la prise est mesurée puis corrigée si
    elle déborde.
  * `NATUREL` : phrases enchaînées au débit choisi, chaque phrase démarre sur une croche.
  * `CHOP 1/16`, `CHOP 1/8`, `CHOP 1/4` : un mot par case (mots dits un par un, attaque nette), avec SWING possible.
* **LONGUEUR** : `AUTO` (1, 2, 4 ou 8 mesures selon le texte) ou fixe.
* **ENERGIE FORTE** : les phrases sont dites en exclamation (intonation naturelle du modèle, aucun traitement).

## VOCAL PRE-DROP
La **dernière ligne** du texte est le hook. La voix est dite avec énergie.
* **FORME** :
  * `ROLL` : les dernières lignes qui tiennent dans la longueur choisie, puis le mot du roll répété en accélérant
    (noire, croche, double, triple croche).
  * `COUPE` : le hook entier, puis sa moitié x2, son quart x4, son huitième x8 (coupes sur les limites de mots).
  * `HOOK + ROLL` : le hook répété à chaque mesure, roll sur la dernière mesure.
  * `FIN AU DROP` : les phrases sont placées pour que la dernière se termine pile au blanc avant le drop.
* **LONGUEUR** : 2, 4 ou 8 mesures (respectée : si le texte est trop long, seules les dernières lignes sont gardées).
* **SILENCE** : blanc avant le drop (aucun, 1/16, 1/8, 1/4, 1/2 mesure).
* **MOT SUR LE DROP** : le mot du roll claque sur le temps 1 du drop (une mesure de plus est ajoutée au WAV).
* **DERNIER MOT / PREMIER MOT** : mot utilisé pour le roll.
* Le repère rouge **DROP** du slicer montre l'emplacement exact du drop.

## Installation (Windows x64)
1. Pousse ce dossier sur GitHub (y compris `.github/workflows/main.yml`) : l'action **Build OVNI VOX** compile tout (~10 min).
2. Onglet *Actions* > dernier run > artefact `OVNI_VOX_Windows_x64`.
3. Copie **le dossier complet** `OVNI VOX.vst3` dans `C:\Program Files\Common Files\VST3\` puis rescanne les plugins.
   Le moteur de voix est rangé à l'intérieur (`OVNI VOX.vst3\Contents\Resources\engine\`) : ne le sépare pas.
4. Version autonome : dossier `Standalone` (garder `OVNI VOX.exe` à côté du dossier `engine`).
5. Au premier usage, le modèle de voix est **téléchargé une seule fois** (~400 Mo) dans
   `C:\ProgramData\OVNI VOX\voices\supertonic3` ; ensuite tout fonctionne hors ligne.

## Entendre le vocal dans le DAW (v5.1)
Une fois le vocal généré (forme d'onde visible dans le slicer), trois façons de l'entendre :
* bouton **ECOUTER** (devient **STOP**) : joue la phrase sans lancer le DAW ;
* **lecture du DAW** : avec SYNC HOTE, la boucle est calée sur la grille du DAW ; sans SYNC HOTE, elle boucle librement ;
* **note MIDI** sur la piste (une note = une lecture de la phrase).

Si rien ne s'affiche ou que le slicer affiche une erreur, ouvre le journal
`%APPDATA%\OVNI VOX\ovnivox_log.txt` : il indique le DAW, le dossier du moteur, le dossier des voix et l'erreur exacte.

## Les 20 voix
| FEMME | Timbre | HOMME | Timbre |
|---|---|---|---|
| LUNA | medium, claire | LEO | medium, claire |
| NORA | aiguë, brillante | MARC | grave, brillante |
| ALIX | medium, neutre | HUGO | medium-grave, posée |
| MAYA | aiguë, douce | SACHA | medium, chaude |
| IRIS | grave, chaude | VICTOR | très grave, chaude |
| ELLA | medium, ronde | ADAM | medium, ronde |
| JADE | très aiguë, lumineuse | NOAH | medium-grave, chaude |
| ROSE | medium-grave, veloutée | ENZO | grave, profonde |
| LENA | medium-aiguë, nette | MILO | medium, souple |
| ZOE | grave, timbrée | RAY | très grave, timbrée |


## Autres réglages
* **BPM / SYNC HOTE** : tempo du DAW ou BPM manuel. **DEBIT** : débit de parole de base. **SWING** : contretemps.
* **REGENERER** : nouvelle prise (autre interprétation, mêmes réglages), mémorisée avec le projet.
* **Slicer** : une tranche par mot (ou par coup du roll). Clic = écouter + sélectionner.
* **Gros Beat** : 16 pas, presets, longueur, division, gate, probabilité, reverse. Lecture `PHRASE` (le vocal complet,
  bouclé sur le transport du DAW ou déclenché par une note MIDI) ou `GROS BEAT`.
* **VOCAL / SORTIE** : niveaux (simple gain, pas de traitement).
* **Fenêtre** redimensionnable (70 % à 140 %), taille mémorisée avec le projet.

## Licences
* Moteur de voix : [Supertonic](https://github.com/supertone-inc/supertonic) (code MIT) avec le modèle
  [Supertonic 3](https://huggingface.co/Supertone/supertonic-3) (licence OpenRAIL-M : usage commercial permis, avec
  restrictions d'usage — ne pas imiter une personne réelle ni produire de contenu trompeur). Inférence :
  [ONNX Runtime](https://github.com/microsoft/onnxruntime) (MIT). Plus aucun composant GPL (Piper/espeak retirés).

* Police du titre : [Black Ops One](https://fonts.google.com/specimen/Black+Ops+One) (SIL Open Font License 1.1,
  fichier `Resources/BlackOpsOne-OFL.txt`), intégrée au plugin.

## Compiler en local
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target OVNI_VOX_VST3 --config Release
```
Puis copier `onnxruntime.dll` renommé en `ovnivox_onnxruntime.dll` (archive officielle onnxruntime-win-x64-1.22.0) ou `libonnxruntime.so*` (Linux) dans
`Contents/Resources/engine/` du plugin. Pour les tests : `OVNI_ENGINE_DIR` (dossier d'onnxruntime) et
`OVNI_MODEL_DIR` (dossier du modèle déjà téléchargé).
Outils de test (`-DOVNI_BUILD_SNAPSHOT=ON`) : `ovni_audiotest <dossier>` (rend tous les placements de loop et toutes les
formes de pre-drop en FR/EN, vérifie le cache, les NaN, le plugin complet et l'export WAV) et
`ovni_snapshot sortie.png [échelle] [gros beat 0/1] [pre-drop 0/1]` (capture de l'interface).
