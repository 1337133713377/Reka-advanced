# Spécification de l'interface

## Gestes communs à tous les potards et faders

| Geste | Effet |
|---|---|
| Glisser verticalement | régler ; la valeur s'affiche à côté |
| Maj + glisser | réglage fin |
| Double-clic, ou Suppr | valeur d'origine |
| Clic droit, ou Entrée | saisie au clavier (virgule ou point) |
| Molette, flèches | pas à pas ; Maj pour des pas cinq fois plus fins |

Attraper le capuchon d'un fader ne le fait jamais sauter. Une valeur changée ailleurs (Voicemeeter,
scène) déplace la commande, sauf pendant qu'on la tient.

## Quatre vues

| | Mixeur (par défaut) | Console fidèle | Studio | Platines DJ |
|---|---|---|---|---|
| Contenu | tout, une colonne par source et par bus | les commandes de la console d'origine | pistes, clips, mixage des pistes | deux platines, leur table, la liste des morceaux |
| Effets | dans chaque colonne | par INS, RACK FX et INS MASTER | ceux de la voie d'arrivée | un par platine, plus ceux de la voie |
| Mélangeur | c'est lui | c'est elle | **toujours affiché, à droite** | **toujours affiché, à droite** |
| Taille | s'étire avec la fenêtre | 892 × 720, mise à l'échelle sans changer les proportions | s'étire ; réduite sous 1070 × 560 | s'étire ; réduite sous 1110 × 690 |

STUDIO et PLATINES DJ sont deux boutons de la barre d'outils ; un second clic revient au mixeur.
Changer de vue n'arrête rien : un morceau, une prise ou un set continuent.

« Rack détaillé » ajoute à n'importe quelle vue le panneau `RackView`, ancré à droite (380 px) ou dans
sa propre fenêtre.

## L'ouverture

La vidéo remplit la fenêtre, sans être déformée ni coupée. Un clic ou une touche la passe ; F12 la passe et coupe tout. Elle finit en
fondu vers la console. *Réglages > Vidéo au démarrage* la retire.

Une mise à jour ne s'impose jamais : un bouton vert apparaît à droite de la barre d'état, et sa fenêtre ne s'ouvre que sur un clic.

## Le mixeur

Même principe que la table de mixage de REAPER : tout ce qui a un fader a sa colonne, avec sa liste
d'effets en haut et son nom en bas.

    8 voies │ USB / 2-TRACK │ FX 1-4 ║ L MIX R │ SORTIES A1..B3

Les sections sont à la même hauteur dans toutes les colonnes, pour se lire en ligne :

| Section | Voie | USB | FX 1–4 | L MIX R |
|---|---|---|---|---|
| Entrée | choix de l'entrée, canal si mono | entrée | – | choix du bus de sortie |
| **Effets** | avant et après le fader | avant le fader | le rack du bus | insert master, AUX SEND, casque |
| Départs | AUX et PRE, FX 1–4 | – | retour vers AUX | logo, lecteur de musique |
| Tonalité | GAIN, PAD, 80 Hz ou USB, égaliseur | – | SEND, PARAM | suite du lecteur, +48 V, POWER |
| Sorties | A1–B3 | A1–B3 | A1–B3 | SANS EFFETS (bypass global) |
| | PAN, MUTE, SOLO, PFL, PEAK | MUTE | MUTE | MUTE |
| Fader | niveau et afficheur | idem | retour vers le mixage | sortie principale |

- **Largeur** : 88 à 150 px par colonne, selon la fenêtre. En dessous, les voies défilent ; L MIX R
  et SORTIES restent visibles.
- **Hauteur** : la place libre va pour 45 % aux effets, le reste au fader. La vue est réduite sous
  660 px de haut et agrandie au-delà de 1500 × 800.
- **Afficheur** : à la même échelle que le fader, après fader. Vert, jaune dès −12 dB, rouge dès −3 dB.
- La valeur sous le fader se clique pour être saisie ; le nom d'une voie se double-clique pour être changé.

### `MusicPlayer`, le lecteur de musique
Une carte sous le logo : pochette, titre, artiste, trois boutons ronds. Elle prend la place libre des départs, puis celle des effets, qui gardent
trois lignes. La pochette rétrécit avant de disparaître. Rien ne bouge du +48 V au fader.
- Le bouton du milieu change dès le clic, puis suit l'application. Une commande qu'elle ne propose pas est grisée.
- Sans musique : une note, « Rien en lecture », boutons grisés. Au survol : titre entier, album, application.
- Les boutons ne prennent pas le clavier : la barre d'espace reste au studio et aux platines.

### Liste d'effets

| Geste | Effet |
|---|---|
| « + VST » | choisir un plugin ou un effet interne ; on tape pour chercher, Entrée pour ajouter |
| Clic, ou Entrée | ouvrir la fenêtre du plugin, ou choisir le programme d'un effet interne |
| Clic sur la pastille, ou Espace | activer, contourner |
| Glisser | changer l'ordre ou la colonne ; Ctrl pour copier. Le son des autres effets ne s'interrompt pas |
| Clic droit | dry/wet, parallèle, avant ou après le fader, réglages détaillés, retirer |
| Suppr | retirer |

Pastille verte : actif. Noire : contourné. Ligne rouge : plugin absent ou en défaut, la raison est
dans l'infobulle. Trait bleu sous le nom : dosage dry/wet. Trait bleu à gauche : en parallèle.

## Le mélangeur latéral

Il n'existe pas de commande pour le fermer. Il prend 32 % de la largeur, entre 210 et 512 px ; quand la
place manque, les voies défilent et L MIX R reste visible.

| Bouton | Effet |
|---|---|
| **COUPER TOUT** (F12, dans toutes les vues) | coupe toutes les sorties d'un coup. Un second appui remet chaque sortie comme avant |
| STOP LECTURE | arrête le studio et les deux platines, sans toucher aux micros |
| SANS EFFETS | contourne tous les effets et VST, si l'un d'eux siffle ou sature |

Une étiquette en haut d'une voie dit qui y joue : STUDIO, DJ A, DJ B. Dans les vues Mixeur et Console
fidèle, COUPER TOUT est dans la barre d'outils.

## Le studio

De haut en bas : transport, outils, pistes et ligne de temps, mixage des pistes.

| Geste sur la ligne de temps | Effet |
|---|---|
| Déposer des fichiers | une piste par fichier, ou sur la piste visée |
| Clic dans le vide ou sur la règle | placer la tête de lecture |
| Glisser dans le vide | sélectionner plusieurs clips ; Ctrl ou Maj pour ajouter |
| Glisser un clip | déplacer, aussi d'une piste à l'autre ; Alt pour copier ; Ctrl sans magnétisme |
| Glisser un bord | rogner, sans jamais modifier le fichier |
| Glisser un carré blanc | régler le fondu |
| Clic droit | couper, dupliquer, volume, normaliser, rendre muet, fondu croisé |
| Double-clic sur un clip | la boucle prend ses limites |
| Bande au-dessus de la règle | glisser pour définir la boucle, cliquer pour l'activer |
| Molette | défiler ; Maj à l'horizontale ; Ctrl pour zoomer |

- **Tête de piste** : nom, M, S, R (armer), volume, entrée à enregistrer, voie d'arrivée. AUTO montre
  la courbe de volume : un clic pose un point, un clic droit le retire.
- **Entrée** : une voie avec ses effets, l'entrée brute, ou un bus de la console.
- **Fichier** : un projet s'enregistre en `.c1202studio`. L'export donne un WAV 24 bits et prévient
  s'il sature.

## Les platines

- **Forme d'onde** : rouge pour les graves, vert pour les médiums, bleu pour les aigus, et leurs
  mélanges : jaune, blanc. Les traits marquent les temps, les plus hauts les mesures. On la glisse pour se placer.
- **Plateau** : le glisser fait un scratch ; sur le bord, il freine ou pousse légèrement.
- **CUE** : à l'arrêt, pose le repère ; tenu, il fait écouter. En lecture, il y revient.
- **SYNC** : suit le tempo de l'autre platine et aligne les temps.
- **1 à 8** : repères. Un clic pose ou rejoint, un clic droit efface.
- **BOUCLE** : de 1/8 à 32 temps, avec ÷2 et ×2 ; ou IN et OUT à la main.
- **BPM** : double, moitié, saisie, frappe en rythme et premier temps, si la détection s'est trompée.
- **CASQUE** : envoie la platine dans le bus d'écoute, avant son fader.
- **REC** : enregistre ce qui sort de L MIX R, avant son fader, dans « Sets enregistrés ».
- **RETARD** : ce qui sépare la console de la sortie principale. Vert jusqu'à 25 ms, jaune jusqu'à 60, rouge
  au-delà. Un clic ouvre « Retour de la voix et délais ».
- **On n'entend pas cette platine** : bandeau rouge sur la forme d'onde quand elle joue sans arriver à une
  sortie A, avec la raison (A1 éteint, MUTE, fader en bas, autre voie en solo...). Le bouton de sa voie rougit aussi.
- Une platine qui joue ne se laisse pas remplacer par erreur : il faut d'abord l'arrêter.

## Composants

### `Knob`
Course de 288°, onze graduations, repère blanc. Couleur du capuchon selon la section : gris clair
GAIN, bleu EQ, ambre AUX, rouge FX, gris PAN. Taille 41 px sur une tranche, jusqu'à 60 px au master.

### `Fader`
Course −∞ (−60 dB) à +12 dB, 0 dB à 76 % de la hauteur, 10 dB entre −10 et −20 sur 15 % de course.
La loi (`FaderTaper.h`) est exactement réversible, pour rester synchrone avec Voicemeeter.
Capuchon gris sur les voies, rouge sur L MIX R.

### `LedMeter`
12 LED : 7 vertes, 3 jaunes, 2 rouges. Montée immédiate, retombée de 20 dB/s, crête tenue 1 s.
Tranche : 1 colonne, avant fader. Master et bus : 2 colonnes, après traitement. Le mixeur utilise
`BarMeter`, continu, avec les mêmes temps.

### `ChannelStrip`, de haut en bas
Nom (menu : renommer, choisir l'entrée, source mono) · PAD et 80 Hz, ou USB en stéréo · GAIN · HIGH ·
MID (mono seulement) · LOW · AUX et PRE · FX · PAN ou BAL · MUTE, SOLO · PFL, INS · PEAK · fader et afficheur.
Une voie sans entrée est grisée.

### `MasterSection`
- DIGITAL EFFECTS : afficheur, sélecteur 1–16 à crans, PARAMETER, ON, SIGNAL, accès au rack.
- SENDS / RETURNS : AUX SEND, FX SEND, retours vers AUX et vers MIX.
- USB / 2-TRACK IN, PHONES / CTRL ROOM, +48 V, POWER (allumé quand l'audio tourne), L MIX R.

Le sélecteur pilote l'effet interne du bus FX 1. S'il a été remplacé par des plugins, l'afficheur
montre « RACK VST » et les deux potards sont grisés.

### `RackView` et ses slots
- En-tête : choix de la chaîne, bypass global, détacher. Bus FX : SEND, TO MIX, TO AUX, ON.
- Slot : ON (bypass), nom (ouvre l'interface du plugin, ou le choix du programme), `//` (parallèle),
  monter, descendre, retirer, WET, PARAM pour un effet interne, CPU et latence.
- Slot en défaut : fond rouge et explication. ON réessaie ; « Réessayer » recharge un plugin absent.
- Un slot parallèle est décalé et relié au précédent par un trait bleu.

### `DiagnosticPanel`
Couvre la console tant que le moteur audio n'est pas connecté : une ligne par contrôle, un bouton
quand une action peut réparer. Il disparaît à la connexion. Un clic sur la barre d'état le rouvre.

### Sorties du mixeur (`BusPanel`)
Pour chaque bus : nom (menu : rôle, retour de la voix, correction du casque), niveau, M, mesure. Les sorties A ont aussi :
- **N ms** : le retour de la voix jusqu'à cette sortie. Vert jusqu'à 25 ms, jaune jusqu'à 60, rouge au-delà. Un
  clic ouvre « Retour de la voix et délais ».
- **EQ** : allume ou éteint la correction du casque. Sans profil, il ouvre la recherche.

### `LatencyPanel`, « Retour de la voix et délais »
Dans sa propre fenêtre, ouverte par une sortie du mixeur, Réglages, le bouton RETARD des platines ou le diagnostic.
- En haut, le retour de la voix sur la sortie la plus lente, et ses quatre parts : délai, micro, sortie, effets.
- **RETARD AU MINIMUM** : délais à zéro, tampons à 128, micros en mode « swift », cartes MME passées en WDM.
- Vos sorties : carte, délai de 0 à 500 ms avec les gestes communs, pilote, total. Vos micros : carte et pilote.
  Le pilote est en jaune quand c'est MME, le plus lent.
- Tampons : RAPIDE 128, ÉQUILIBRÉ 256, SÛR 512, ou un choix par pilote, en échantillons et en millisecondes.
- **LE SON CRAQUE ?** : un cran de plus à chaque clic, sans « swift », WDM et KS à 512 puis 1024, MME au double. Rien n'est jamais raccourci.
- **COPIER LE RAPPORT** : le journal du son dans le presse-papiers ; le bouton dit **COPIÉ** deux secondes.
- **Cœur audio de REKA (VST en direct)**, coché au départ. Décoché : les plugins calculent à part, et les tampons s'allongent tout seuls. Les
  retards d'effets rattrapés sont alors comptés à côté.
- En bas, la prochaine chose à essayer, selon ce qui retarde vraiment.

Quatre décrochages en trente secondes, ou huit en cinq minutes, mais pas dans les dix premières secondes (`DropoutWatch`) : les tampons gagnent un
cran, et un message le dit. Au plus long, un seul message renvoie au diagnostic. Avec le cœur de REKA, le message propose **Stabiliser** et ne touche à
rien, une fois toutes les dix minutes au plus.

Sous Linux, le panneau explique que seul compte le tampon du serveur audio.

### `EqPanel`, « Correction du casque »
Une sortie A à la fois. Case pour comparer, nom du profil, courbe de 20 Hz à 20 kHz, recherche, liste des mesures
(les plus fiables en tête). Double-clic ou UTILISER CE PROFIL : téléchargé puis appliqué. IMPORTER UN FICHIER lit un
« ParametricEQ.txt », Equalizer APO ou REW. RETIRER LE PROFIL rend la sortie d'origine.

### `LibraryPanel`, « Bibliothèque »
Fenêtre à part, ouverte par la barre d'outils ou Ctrl+L. De haut en bas :
- **`ScanPanel`** : dossiers choisis, « Scanner tout le PC », ANALYSER ou ANNULER, progression, compteurs, chemin lu (coupé au
  milieu, jamais à la fin), temps écoulé. Sans dossier, la case est cochée et ne se décoche pas.
- **Recherche et filtres** : le résultat suit chaque lettre. Un bouton par type, avec son nombre ; un menu des dossiers.
- **Tableau et détails** : nom, type, éditeur ou nombre d'effets, date, dossier. À droite, tout ce que l'on sait de l'élément, dont
  les effets d'une chaîne, et le bouton d'action.

| État | Ce qui s'affiche |
|---|---|
| Rien n'a encore été trouvé | une phrase qui dit quoi faire, et le bouton qui le fait |
| Aucun résultat | « Effacer les filtres » |
| Analyse en cours | les éléments arrivent dans le tableau au fur et à mesure |
| Fichiers en échec | point rouge, raison dans les détails, « Réessayer » en bas |

### `ChainPanel`, « Charger une chaîne »
Une carte par entrée du fichier : ses effets en pastilles (vert : prêt, gris : contourné, rouge : absent) et la voie où ils iront.
Un clic sur une pastille lui donne une autre voie, montrée par une flèche. Entrée charge, Échap ferme. Rien ne change dans la console avant
CHARGER.

Pour un projet REAPER, le titre devient « Répartir les VST d'un projet REAPER », avec deux boutons : « Répartir dans l'ordre » et « Tout retirer ».
Une piste sans voie est estompée. Au départ, seuls le master et les pistes qui portent le nom d'une voie sont placés.

### `SettingsPanel`, « Réglages »
Cinq pages : Périphériques, Plugins, Apparence, Couleurs, À propos / Licence. Les anciennes entrées du menu Réglages mènent à leur page.

### Fenêtres à part
Plugins, bibliothèque, réglages, rack détaché, messages : toujours devant la console, jamais devant les autres logiciels. Le système les déplace, les
réduit et les ramène avec elle ; elles n'ont donc ni bouton pour réduire, ni place dans la barre des tâches.

### `Toasts`
Messages courts en bas à droite, quatre au plus : 5 s, 10 s avec un bouton (« Annuler »), 12 s pour une erreur. Ils attendent tant que la
souris est dessus, se ferment d'un clic, et sont lus par les lecteurs d'écran. Une question ou une erreur qui bloque garde sa fenêtre.

### Voies et bus absents
Avec Banana, A4, A5 et B3 sont grisés partout. Les colonnes 4, 5 et USB sont cachées dans toutes les vues, et leurs entrées retirées des
menus. L'une d'elles revient tant qu'elle agit sur le son : une platine ou une piste du studio y joue, ou elle est en SOLO ou en PFL. Elle porte
alors « Interne » à la place de son entrée. Tout revient dès que Potato s'ouvre (`columnsToShow`).

### Barre d'état
Pastille (vert : actif, jaune : connecté sans audio, rouge : absent), moteur et version, fréquence,
bloc, retour de la voix sur la sortie principale, CPU, décrochages, et mention sur la licence Voicemeeter si la place le permet.

## Thèmes

Six palettes, dans `ThemeCatalog.cpp`. Un écran ne nomme jamais une couleur, mais un rôle (`colour::text`, `colour::accent`,
`colour::danger`...) : fonds, cartes, bordures, textes, états survolé et actif, ombres, commandes, mesures. Dans chaque thème :

- le texte principal a un contraste d'au moins 7:1 sur son fond, le texte secondaire d'au moins 4,5:1. `unit.library` le vérifie ;
- le vert, le jaune et le rouge gardent leur sens ;
- les couleurs choisies par l'utilisateur ne changent pas.

### `ColoursPanel`, « Couleurs »
Une teinte pour toute l'application, puis une soixantaine d'éléments en six groupes : fonds, textes, boutons, commandes, niveaux, platines et studio.
La liste « dans » passe de toute l'application à une colonne. Un carré montre la couleur et son code, en gras si elle est choisie ; « Défaut »
n'apparaît que dans ce cas. Un texte choisi qui se lit mal est signalé, jamais corrigé.

## Raccourcis

Ctrl+L bibliothèque · Ctrl+, réglages · Ctrl+N nouvelle scène · Ctrl+O ouvrir · Ctrl+S enregistrer en `.reka` · Ctrl+Maj+S enregistrer sous · Tab passer
d'une commande à l'autre · **F12 couper ou remettre le son**, dans toutes les vues.

| Studio | |
|---|---|
| Espace · R · Début | lecture ou arrêt · enregistrer · retour au début |
| S · Suppr · Ctrl+D | couper à la tête de lecture · supprimer · dupliquer |
| Ctrl+Z · Ctrl+Y | annuler · rétablir |
| Ctrl+S · Ctrl+O · Ctrl+N | enregistrer, ouvrir, nouveau : dans le studio, ils portent sur le **projet** et non sur la scène |
| Ctrl+C · Ctrl+V · Ctrl+A · Ctrl+I | copier · coller · tout sélectionner · importer |
| L · C · M · F | boucle · métronome · mixage des pistes · tout voir |

| Platines | A | B |
|---|---|---|
| CUE · PLAY · SYNC | F1 · F2 · F3 | F5 · F6 · F7 |

## Accessibilité

Une image choisie par l'utilisateur peut remplacer le fond de la fenêtre principale. Les textes restent posés sur des panneaux, jamais directement sur
l'image, et l'opacité de ces panneaux ne descend pas sous un minimum.

Le thème « Contraste élevé » est en noir et blanc francs. Chaque commande a un nom lu par les lecteurs d'écran (« Voie 1 · HIGH 12 kHz ») et se règle
entièrement au clavier. Le focus est entouré de la couleur d'accent du thème.
