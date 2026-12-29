<img src="assets/reka-mark.png" width="260" alt="Logo RK de REKA Advanced">

# REKA Advanced

**[Télécharger pour Windows](https://github.com/1337133713377/Reka-advanced/releases/download/build-latest/RekaAdvanced.exe)** · [pour Linux](https://github.com/1337133713377/Reka-advanced/releases/download/build-latest/RekaAdvanced-linux-x86_64) ·
 un seul fichier, rien à installer, mises à jour automatiques. Développé par **Regrettable et Zerka**, comme
[REKA](https://github.com/1337133713377/reka).

Console de mixage virtuelle pour Windows et Linux, d'après l'ergonomie de la **the t.mix
xmix 1202 FX USB**, avec un rack d'effets VST2/VST3.

![Mixeur](docs/images/mixeur.png)

- **Windows** : pilote [Voicemeeter Banana](https://vb-audio.com/Voicemeeter/banana.htm) ou
  [Potato](https://vb-audio.com/Voicemeeter/potato.htm) par son API Remote officielle. L'un des deux doit être installé.
- **Linux** : crée ses propres entrées et sorties virtuelles dans PipeWire, ou se replie sur JACK. Ni
  Wine, ni émulation.
- **Même console partout** : mêmes voies, mêmes bus A1–A5 et B1–B3, mêmes scènes.
- **VST dans chaque colonne** : voies, retour USB, quatre bus d'effets et master. Les effets
  s'ajoutent, se glissent d'une colonne à l'autre, en série ou en parallèle, latence compensée.
- **VST3 et VST2** : les deux se chargent, en 64 bits, sans rien ajouter.
- **Bibliothèque** : tous vos VST, toutes vos chaînes REKA et tous vos projets REAPER, trouvés en un instant dans vos dossiers ou sur tout le PC,
  avec recherche immédiate.
- **Fichiers `.reka` et `.rekafx`** : les chaînes d'effets de [REKA](https://github.com/1337133713377/reka) s'ouvrent
  ici, plugins et réglages compris. **Ctrl+S** enregistre toute votre console dans un `.reka`.
- **Projets REAPER (`.rpp`)** : l'application en sort les VST, avec leurs réglages, et vous les répartissez sur les colonnes de votre choix.
- **Lecteur de musique** : sous le logo, la pochette, le titre et l'artiste de ce qui joue dans Spotify, Deezer ou le navigateur,
  avec précédent, pause et suivant.
- **Studio** : pistes, clips, enregistrement, automation et export, à la manière d'un Cubase simplifié.
- **Platines DJ** : deux platines avec tempo détecté, synchro, boucles, repères et effets, à la manière
  de Virtual DJ.
- **Retour de la voix réglable** : le retard entre le micro et A1, A2, A3, affiché à côté de chaque sortie et
  ramené au minimum d'un bouton, sans quitter la console.
- **Correction du casque** : la courbe de votre modèle, cherchée dans la base libre
  [AutoEq](https://github.com/jaakkopasanen/AutoEq), appliquée à la sortie de votre choix.
- **Le mélangeur toujours là** : à côté du studio et des platines, il reste affiché avec son bouton
  COUPER TOUT. Changer de vue n'arrête rien de ce qui joue.
- **Six thèmes, et vos couleurs** : sombre, clair, néon, bois, nordique ou à fort contraste, d'un clic ; puis chaque couleur de
  l'application au choix, voie par voie si vous voulez.
- **Toujours à jour** : une nouvelle version est signalée en bas à droite, et s'installe d'un clic.

[Installer](#installer) · [Bibliothèque](#trouver-ses-vst) · [Fichiers .reka](#ouvrir-un-fichier-reka) · [Projets REAPER](#ouvrir-un-projet-reaper) · [Thèmes](#thèmes) ·
[Studio](#studio) · [Platines DJ](#platines-dj) · [Raccourcis](#raccourcis) · [Compiler](#compiler) · [Documentation](#documentation) · [Licence](#licence)

## Trouver ses VST

![Bibliothèque](docs/images/bibliotheque.png)

Bouton **Bibliothèque**, ou **Ctrl+L**.

1. **Où chercher.** Ajoutez un ou plusieurs dossiers, avec le bouton ou en les déposant dans la liste. Sans dossier, ou si vous
   cochez **Scanner tout le PC**, tous les disques de l'ordinateur sont parcourus.
2. **ANALYSER** (F5). La progression, le nombre d'éléments trouvés, le chemin en cours de lecture et le temps écoulé s'affichent
   en direct. **ANNULER** arrête tout, et garde ce qui est déjà trouvé. La console continue de jouer pendant ce temps.
3. **Chercher.** Tapez un nom, un éditeur, un dossier, ou un effet contenu dans une chaîne. Les boutons VST3, VST2, .reka,
   .rekafx et .rpp filtrent par type, le menu par dossier, et un clic sur une colonne trie.
4. **Utiliser.** Double-clic ou Entrée : un plugin rejoint la voie de votre choix, une chaîne s'ouvre.

| | |
|---|---|
| **Vitesse** | plusieurs dossiers lus à la fois, sans ouvrir ce qui n'est pas un plugin. Les dossiers habituels des plugins sont lus à chaque démarrage |
| **Déjà vu** | un fichier inchangé n'est jamais rouvert : seuls les nouveaux et les modifiés sont vérifiés |
| **Laissés de côté** | Windows, WinSxS, corbeille, `node_modules`, `.git`, caches et dossiers temporaires |
| **Dossier interdit, raccourci brisé** | compté, puis passé. L'analyse continue |
| **Plugin en panne** | chaque plugin est ouvert dans un programme à part : s'il plante ou se fige, il apparaît en rouge avec la raison, et **Réessayer** lui redonne sa chance |

## Ouvrir un fichier .reka

![Charger une chaîne](docs/images/chaine.png)

Un `.reka` est une sauvegarde complète de REKA, un `.rekafx` la chaîne d'effets d'une seule entrée. La bibliothèque les trouve
comme les VST, et montre leur date, leur version et les effets qu'ils contiennent.

- **Ouvrir** : double-clic dans la bibliothèque, **Ctrl+O** dans la bibliothèque, ou déposez le fichier sur la fenêtre.
- **Choisir** : chaque entrée du fichier propose sa voie, changez-la ou laissez-la de côté. Décochez **Remplacer les effets déjà en
  place** pour ajouter la chaîne à la suite.
- **CHARGER** : ordre, bypass, surnoms et réglages des plugins sont rétablis. **Annuler** revient en arrière.

Un plugin absent garde sa place et ses réglages, et se charge dès qu'il est installé. Les fichiers enregistrés par REKA avec
REAPER ou Equalizer APO s'ouvrent aussi ; les effets propres à ces logiciels, eux, sont signalés et laissés de côté.

**Ctrl+S** enregistre aussi vos propres scènes en `.reka` : toute la console, à rouvrir ou à partager. Elles s'ouvrent dans
REKA Advanced, à partir de la version 0.0.3, mais pas dans REKA, dont la console est différente.

## Ouvrir un projet REAPER

![Répartir les VST d'un projet REAPER](docs/images/projet-reaper.png)

**Ctrl+O**, un double-clic dans la bibliothèque, ou déposez le `.rpp` sur la fenêtre. Seuls les effets **VST3 et VST2** sont pris, avec
leurs réglages, leur ordre et leur bypass.

- **Une piste, une voie** : choisissez la colonne de chaque piste. **Répartir dans l'ordre** met la piste 1 sur la voie 1, la 2 sur
  la voie 2, et ainsi de suite.
- **Un seul VST ailleurs** : cliquez dessus et donnez-lui une autre colonne, un bus d'effets par exemple.
- **CHARGER** : tout se met en place. **Annuler** revient en arrière. Le projet REAPER n'est jamais modifié.

## Thèmes

![Les six thèmes](docs/images/themes.png)

*Réglages > Apparence et thèmes...* Un clic applique le thème à toute l'application ; il est enregistré et revient à chaque ouverture.

*Réglages > Couleurs...* va plus loin : une teinte pour toute l'application, puis la couleur de chaque élément, partout ou dans une
seule colonne.

![Couleurs](docs/images/couleurs.png)

Dans la page Apparence, **Choisir une image...** met votre photo derrière la console, avec plus ou moins de flou. Le son n'en souffre pas : l'image
est préparée une seule fois, à l'écart du moteur audio.

## Studio

![Studio](docs/images/studio.png)

Déposez des fichiers audio sur la ligne de temps, ou armez une piste (R) et enregistrez une voie de la
console. Chaque piste arrive dans la voie du mélangeur de votre choix et profite de ses VST.

## Platines DJ

![Platines DJ](docs/images/platines.png)

Choisissez un morceau dans la liste, bouton A ou B, puis PLAY. SYNC cale son tempo et ses temps sur
l'autre platine.

## Vous vous entendez en retard ?

![Retour de la voix et délais](docs/images/delais.png)

Cliquez sur les millisecondes affichées à côté de A1, A2 ou A3, ou Réglages > Retour de la voix et délais.
RETARD AU MINIMUM fait tout d'un coup : délais à zéro, tampons au plus court, cartes sorties du pilote MME.
Si le son décroche, la console allonge les tampons toute seule, et un VST en retard ne coupe plus le son. Un tampon de 512 échantillons dure 10,7 ms, et il en faut un pour le
micro et un pour la sortie.

## Corriger le son du casque

![Correction du casque](docs/images/casque.png)

Le bouton EQ d'une sortie A ouvre la recherche. Tapez le modèle, double-cliquez : le profil est téléchargé et
appliqué. Le bouton EQ sert ensuite à comparer avec et sans. Un fichier « ParametricEQ.txt », ou une
correction d'Equalizer APO ou de REW, s'importe aussi. Les enregistrements et les sorties B gardent le son d'origine.

## Console fidèle

![Console fidèle](docs/images/console-fidele.png)

Les seules commandes de la console d'origine.

## Installer

**[Le guide complet](docs/GUIDE.md)** : installation, premier lancement, recettes (Discord, OBS, DJ, studio) et dépannage.

### Linux

Ubuntu 24.04 et suivantes, Mint 22, Debian 12 et 13 ; [Fedora, Arch et openSUSE sont dans le guide](docs/GUIDE.md#installer-sous-linux).

```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build pkg-config git \
  libpipewire-0.3-dev libasound2-dev libjack-jackd2-dev \
  libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev \
  libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev libcurl4-openssl-dev

git clone https://github.com/1337133713377/Reka-advanced.git
cd Reka-advanced
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DREKA_ADVANCED_BUILD_TESTS=OFF
cmake --build build
sudo cmake --install build --component reka-advanced

RekaAdvanced
```

Pour qui préfère ne rien compiler, le [programme tout prêt](docs/GUIDE.md#sans-compiler).

### Windows

Installez [Voicemeeter Banana](https://vb-audio.com/Voicemeeter/banana.htm), redémarrez, puis lancez
[`RekaAdvanced.exe`](https://github.com/1337133713377/Reka-advanced/releases/download/build-latest/RekaAdvanced.exe) : [le détail](docs/GUIDE.md#installer-sous-windows).

## Raccourcis

| | |
|---|---|
| **F12** | couper ou remettre tout le son |
| Ctrl+L · Ctrl+, | bibliothèque · réglages |
| Ctrl+N · Ctrl+O · Ctrl+S · Ctrl+Maj+S | scène : nouvelle, ouvrir, enregistrer, enregistrer sous |
| Dans la bibliothèque | Ctrl+F chercher · F5 analyser · Ctrl+O ouvrir un fichier · flèches et Entrée · Échap annuler ou effacer la recherche |

Ceux du studio et des platines sont dans [le guide](docs/GUIDE.md#raccourcis).

## Compiler

C++20, CMake 3.24 ou plus récent, et Visual Studio 2022 sous Windows ou GCC 12 sous Linux.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release     # Windows : cmake -S . -B build -A x64
cmake --build build                                         # Windows : ajoutez --config Release
ctest --test-dir build --output-on-failure                  # Windows : ajoutez -C Release
./build/src/app/RekaAdvanced_artefacts/Release/RekaAdvanced --demo   # sans Voicemeeter ni serveur audio
```

| Dépendance | Version | D'où |
|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) | 9.0.7 | téléchargée par CMake |
| [nlohmann/json](https://github.com/nlohmann/json) | 3.11.3 | téléchargée par CMake |
| [doctest](https://github.com/doctest/doctest) | 2.4.12 | téléchargée par CMake, pour les tests seulement |
| [PL_MPEG](https://github.com/phoboslab/pl_mpeg) | copie dans `third_party` | fournie |
| PipeWire, JACK, ALSA, X11, FreeType, Fontconfig, libcurl | celles du système | Linux : paquets de la section [Installer](#linux) |

Options, dépannage et compilation hors ligne : [BUILD.md](docs/BUILD.md).

## Documentation

| | |
|---|---|
| [**GUIDE.md**](docs/GUIDE.md) | **installer et utiliser la console, de A à Z** |
| [ARCHITECTURE.md](docs/ARCHITECTURE.md) | trajet du signal, threads, moteurs de routage, arborescence, scènes |
| [COMPROMIS.md](docs/COMPROMIS.md) | licences de JUCE et du VST2, X11 et Wayland, latence, écarts avec la console |
| [UI_SPEC.md](docs/UI_SPEC.md) | composants et gestes |
| [BUILD.md](docs/BUILD.md) | compilation, options, dépannage de développement |
| [TEST_PLAN.md](docs/TEST_PLAN.md) | tests automatiques et vérifications à faire sur de vraies machines |

## État

Les premières versions : le studio et les platines sont testés avec le moteur simulé et sous Linux ; ils restent à
essayer avec de vraies cartes son. La logique Voicemeeter, Banana et Potato, est testée contre un simulateur, **pas encore
contre un vrai Voicemeeter**. Les VST2 sont essayés avec 214 vrais plugins sous Linux, et avec des plugins de test sous Windows. Le détail est dans le plan de tests.

## Licence

REKA Advanced suit la même licence que [REKA](https://github.com/1337133713377/reka) : il est **gratuit à utiliser**, même pour un
stream monétisé, mais il **n'est pas open source**. © 2026 Regrettable et Zerka, tous droits réservés.

- ✅ Télécharger REKA Advanced depuis les [releases officielles](https://github.com/1337133713377/Reka-advanced/releases), lire le code, le compiler
  pour soi, proposer une pull request, partager ses scènes, ses `.reka` et ses `.rekafx`.
- ❌ Reprendre le code, l'interface, les thèmes ou le nom dans un autre logiciel, ou redistribuer REKA Advanced (modifié ou
  non) ailleurs.

Le texte complet est dans [LICENSE](LICENSE), celui des composants tiers dans [LICENCES-TIERCES.md](LICENCES-TIERCES.md). L'application les
affiche aussi : *Réglages > À propos et licence...* Pour une autorisation, ouvrez une [issue](https://github.com/1337133713377/Reka-advanced/issues).
Il n'y a ni compte, ni clé d'activation.

### Composants et marques

Les profils de casque viennent d'[AutoEq](https://github.com/jaakkopasanen/AutoEq) (licence MIT), téléchargés à
la demande et non fournis ici.

La vidéo d'ouverture est lue par [PL_MPEG](https://github.com/phoboslab/pl_mpeg), de Dominic Szablewski (licence MIT),
dont une copie est dans `third_party`.

Projet indépendant, sans lien avec Thomann, VB-Audio ni Steinberg. « the t.mix », « Voicemeeter » et
« VST » appartiennent à leurs propriétaires respectifs. Voicemeeter est un donationware : ce projet
respecte sa licence et ne la contourne d'aucune façon.
