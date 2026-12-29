<img src="../assets/reka-mark.png" width="200" alt="Logo RK de REKA Advanced">

# Guide de REKA Advanced

Tout pour installer la console et s'en servir, du premier lancement au set DJ. Pas besoin de tout lire : allez à ce qui vous intéresse.

- **Installer** : [Linux](#installer-sous-linux) · [Windows](#installer-sous-windows)
- **Commencer** : [premier lancement](#premier-lancement) · [comprendre en deux minutes](#comprendre-en-deux-minutes) · [recettes](#recettes)
- **Tout utiliser** : [mixeur](#le-mixeur) · [effets et VST](#effets-et-vst) · [bibliothèque](#bibliothèque) ·
  [fichiers .reka](#ouvrir-un-fichier-reka) · [retour de la voix](#entendre-sa-voix-sans-retard) ·
  [correction du casque](#corriger-le-son-du-casque) · [platines DJ](#platines-dj) · [studio](#studio) · [thèmes](#thèmes) · [scènes et fichiers](#scènes-et-fichiers) · [mises à jour](#mises-à-jour)
- **Au besoin** : [raccourcis](#raccourcis) · [dépannage](#dépannage) · [ce que la console ne fait pas](#ce-que-la-console-ne-fait-pas)

---

## Installer sous Linux

Copiez les lignes dans un terminal, dans l'ordre. Comptez cinq à quinze minutes, surtout de compilation, et 2 Go de
disque. Les lignes des étapes 1 et 2 sont essayées automatiquement sur chacune de ces distributions.

### 1. Les paquets, selon votre distribution

**Ubuntu 24.04 et suivantes, Linux Mint 22, Debian 12 et 13**

<!-- essai: debian -->
```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build pkg-config git \
  libpipewire-0.3-dev libasound2-dev libjack-jackd2-dev \
  libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev \
  libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev libcurl4-openssl-dev
```

**Fedora**

<!-- essai: fedora -->
```bash
sudo dnf install -y gcc-c++ cmake ninja-build pkgconf git \
  pipewire-devel alsa-lib-devel pipewire-jack-audio-connection-kit-devel \
  freetype-devel fontconfig-devel libcurl-devel libX11-devel libXcomposite-devel \
  libXcursor-devel libXext-devel libXinerama-devel libXrandr-devel libXrender-devel libXi-devel
```

**Arch, Manjaro, EndeavourOS**

<!-- essai: arch -->
```bash
sudo pacman -Syu --needed --noconfirm base-devel cmake ninja git \
  pipewire pipewire-jack alsa-lib freetype2 fontconfig curl libx11 \
  libxcomposite libxcursor libxext libxinerama libxrandr libxrender libxi
```

Si `pacman` signale un conflit avec `jack2`, retirez `pipewire-jack` de la ligne : `jack2` suffit.

**openSUSE Tumbleweed**

<!-- essai: opensuse -->
```bash
sudo zypper --non-interactive install gcc-c++ cmake ninja pkgconf-pkg-config git \
  pipewire-devel alsa-devel libjack-devel \
  freetype2-devel fontconfig-devel libcurl-devel libX11-devel libXcomposite-devel \
  libXcursor-devel libXext-devel libXinerama-devel libXrandr-devel libXrender-devel libXi-devel
```

Ubuntu 22.04 et Linux Mint 21 sont trop anciens, même pour le [programme tout prêt](#sans-compiler).

### 2. L'application

<!-- essai: compiler -->
```bash
git clone https://github.com/1337133713377/Reka-advanced.git
cd Reka-advanced
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DREKA_ADVANCED_BUILD_TESTS=OFF
cmake --build build
sudo cmake --install build --component reka-advanced
```

### 3. La lancer

```bash
RekaAdvanced
```

Elle est aussi dans le menu des applications, sous le nom **REKA Advanced**. S'il ne la montre pas, fermez puis rouvrez
votre session.

Pour regarder l'interface sans toucher au son de l'ordinateur : `RekaAdvanced --demo`.

### Le son : PipeWire

La console crée ses entrées et ses sorties dans PipeWire, déjà en place sur les distributions récentes. Pour vérifier :

```bash
systemctl --user status pipewire wireplumber
```

Les deux doivent être « active (running) ». Sinon, ces paquets les apportent, puis il faut fermer et rouvrir la session :

| Distribution | Ligne |
|---|---|
| Ubuntu, Mint, Debian | `sudo apt install pipewire pipewire-pulse wireplumber` |
| Fedora | `sudo dnf install pipewire pipewire-pulseaudio wireplumber` |
| Arch | `sudo pacman -S pipewire pipewire-pulse wireplumber` |
| openSUSE | `sudo zypper install pipewire pipewire-pulseaudio wireplumber` |

```bash
systemctl --user enable --now pipewire pipewire-pulse wireplumber
```

### Mettre à jour

Depuis le dossier `Reka-advanced` :

```bash
git pull
cmake --build build
sudo cmake --install build --component reka-advanced
```

Le [programme tout prêt](#sans-compiler), lui, se met à jour [tout seul](#mises-à-jour).

### Vous aviez Mixeur 2027, ou Console 1202 ?

C'est la même application, sous son nouveau nom. Installez REKA Advanced comme ci-dessus, puis effacez l'ancienne :

```bash
sudo rm -f /usr/local/bin/Mixeur2027 /usr/local/share/applications/mixeur2027.desktop \
  /usr/local/share/icons/hicolor/scalable/apps/mixeur2027.svg \
  /usr/local/bin/Console1202 /usr/local/share/applications/console1202.desktop
```

- Vos réglages sont repris au premier lancement. Vos scènes, projets et enregistrements restent où ils sont.
- Dans Discord, OBS et les autres, rechoisissez les entrées et sorties : elles s'appellent maintenant « REKA Advanced - ... ».

### Désinstaller

```bash
sudo rm -f /usr/local/bin/RekaAdvanced /usr/local/share/applications/reka-advanced.desktop \
  /usr/local/share/icons/hicolor/512x512/apps/reka-advanced.png
sudo rm -rf /usr/local/share/doc/reka-advanced
```

Vos réglages restent dans `~/.config/RekaAdvanced` ; supprimez ce dossier pour repartir de zéro.

### Sans compiler

Un programme tout prêt existe pour les PC 64 bits (x86-64) sous Ubuntu 24.04, Mint 22, Debian 13, Fedora 39 ou plus récent, Arch et
Tumbleweed :

```bash
mkdir -p ~/.local/bin
curl -L -o ~/.local/bin/RekaAdvanced https://github.com/1337133713377/Reka-advanced/releases/download/build-latest/RekaAdvanced-linux-x86_64
chmod +x ~/.local/bin/RekaAdvanced
~/.local/bin/RekaAdvanced
```

Dans votre dossier personnel, il peut se [mettre à jour tout seul](#mises-à-jour) ; dans `/usr/local/bin`, il n'en a pas le droit.

S'il ne démarre pas, cette ligne nomme ce qui manque : `ldd ~/.local/bin/RekaAdvanced | grep "not found"`

---

## Installer sous Windows

Windows 10 ou 11, 64 bits.

1. **Voicemeeter** : installez [Banana](https://vb-audio.com/Voicemeeter/banana.htm) ou
   [Potato](https://vb-audio.com/Voicemeeter/potato.htm), puis **redémarrez le PC**. La console s'en sert pour le son ; la
   version simple de Voicemeeter ne suffit pas.
2. **REKA Advanced** : téléchargez [`RekaAdvanced.exe`](https://github.com/1337133713377/Reka-advanced/releases/download/build-latest/RekaAdvanced.exe) et lancez-le. Rien ne
   s'installe : gardez-le où vous voulez, sauf dans `Program Files`, où il ne pourrait pas se mettre à jour.

- **Vous aviez `Mixeur2027.exe` ou `Console1202.exe` ?** Supprimez-le et lancez le nouveau : il reprend vos réglages.
- **« Windows a protégé votre ordinateur »** : le programme n'est pas signé. *Informations complémentaires*, puis *Exécuter quand même*.

**Banana ou Potato ?** Banana a trois entrées et trois sorties réelles (A1 à A3), Potato cinq de chaque. Avec Banana, les
trois colonnes que seul Potato possède (CH 4, CH 5 et USB / 2-TRACK) sont cachées ; elles reviennent quand vous ouvrez Potato. Le reste de la
console est identique, platines et studio compris.

---

## Premier lancement

La **vidéo d'ouverture** dure quinze secondes, le temps que la console se mette en marche derrière. Un clic ou une touche la
passe ; *Réglages > Vidéo au démarrage* la retire.

1. **L'assistant** s'affiche tant que le moteur audio n'est pas prêt. Il montre ce qui bloque, avec un bouton quand il peut le réparer.
   Il disparaît seul. Un clic sur la barre d'état, en bas, le rouvre.
2. **Choisissez vos appareils** : *Réglages > Périphériques...*
   - **Entrée 1** : votre micro.
   - **A1** : votre casque ou vos enceintes. A1 est la sortie principale.
   - Sous Linux, « Automatique » suit le micro et la sortie par défaut du système.
3. **Parlez** : l'afficheur de **CH 1** bouge. Réglez **GAIN** pour que la voix monte vers le jaune sans toucher le rouge.
4. **Vous vous entendez trop tard ?** Voyez [entendre sa voix sans retard](#entendre-sa-voix-sans-retard).

> **Micro et enceintes ouverts ensemble : attention au larsen.** Éteignez **A1** sur la voie du micro, ou mettez un casque.
> Si ça siffle : **COUPER TOUT**, ou la touche **F12**.

---

## Comprendre en deux minutes

![Mixeur](images/mixeur.png)

Chaque **colonne** est une source : un micro, un jeu, Discord, une platine. Le son y descend : entrée, effets, tonalité, fader. Les
boutons **A1 à B3** disent ensuite où il va.

| Sortie | Va vers | Rôle au départ |
|---|---|---|
| **A1** | un vrai appareil | la sortie principale, ce que vous entendez (L MIX R) |
| **A2** | un vrai appareil | l'écoute au casque : PFL et pré-écoute des platines |
| **A3** | un vrai appareil | le départ AUX |
| A4, A5 | un vrai appareil | libres ; absentes de Banana |
| **B1** | un **micro virtuel** | ce que les autres entendent : Discord, OBS |
| B2, B3 | un micro virtuel | libres ; B3 est absent de Banana |

**À retenir : A, c'est pour vos oreilles ; B, c'est pour les autres.**

| Colonne | Ce qui y arrive au départ |
|---|---|
| CH 1 à CH 5 | Entrée 1 à 5 : micros, instruments. Avec Banana, qui n'a pas les entrées 4 et 5, CH 4 et CH 5 sont cachées |
| CH 6 | rien ; à choisir en cliquant sur son entrée |
| CH 7/8 | le son des applications envoyé vers l'entrée virtuelle (VAIO) |
| CH 9/10 | le son envoyé vers l'entrée AUX, et **les deux platines** |
| USB / 2-TRACK | la troisième entrée virtuelle, et **les pistes du studio**. Cachée avec Banana tant que le studio n'a rien à y jouer |
| FX 1 à FX 4 | les effets partagés, comme une réverbération pour plusieurs voies |
| L MIX R | la sortie principale |

Noms à choisir dans les autres applications :

| | Sous Linux | Sous Windows, avec Voicemeeter |
|---|---|---|
| **Sortie** d'une application, vers CH 7/8 | REKA Advanced - Entrée virtuelle (VAIO) | Voicemeeter Input |
| Sortie d'une application, vers CH 9/10 | REKA Advanced - Entrée AUX | Voicemeeter AUX Input |
| **Micro** d'une application, depuis B1 | REKA Advanced - Sortie B1 | Voicemeeter Out B1, ou Voicemeeter Output selon la version |
| Micro d'une application, depuis B2 | REKA Advanced - Sortie B2 | Voicemeeter Out B2, ou Voicemeeter AUX Output selon la version |

---

## Recettes

### Parler sur Discord avec une voix traitée
1. Dans Discord, *Voix et vidéo* : **périphérique d'entrée** = la sortie B1, **périphérique de sortie** = l'entrée virtuelle (VAIO).
2. CH 1 (micro) : **B1** allumé. **A1** seulement si vous voulez vous entendre.
3. CH 7/8 (Discord) : **A1** allumé, **B1 éteint**. Sinon vos amis s'entendent eux-mêmes.
4. Ajoutez vos effets sur CH 1 avec **+ VST**.

### Partager de la musique avec ses amis
Envoyez le lecteur de musique vers l'entrée **AUX** (CH 9/10), avec A1 et B1 allumés. Discord reste seul sur CH 7/8, sans B1. Le fader de
CH 9/10 règle le volume de la musique pour tout le monde.

### Streamer ou enregistrer avec OBS
Dans OBS, ajoutez une *Capture audio (entrée)* et choisissez la sortie **B1**. Pour deux pistes séparées, par exemple voix et jeu,
mettez la voix sur B1 et le jeu sur B2, avec une capture pour chaque.

### Envoyer une seule application dans la console, sous Linux
Pendant qu'elle joue, ouvrez le contrôle du volume (`pavucontrol`, onglet *Lecture*) et choisissez « REKA Advanced - Entrée virtuelle (VAIO) ».

### Mettre de la réverbération sur sa voix
FX 1 contient déjà HALL 1. Sur la voie du micro, montez la barre **FX 1**. Le fader de la colonne FX 1 règle la quantité pour toutes les voies.

### S'enregistrer
**STUDIO** > **+ Piste** > *Piste d'enregistrement, déjà armée* > votre voie. Touche **R** pour enregistrer, **Espace** pour arrêter.

### Mixer deux morceaux
**PLATINES DJ** > un morceau sur **A**, un autre sur **B** > **PLAY** sur A > **SYNC** puis **PLAY** sur B > glissez le crossfader vers B.

---

## Le mixeur

| Geste | Sur un potard ou un fader |
|---|---|
| Glisser verticalement | régler ; Maj pour un réglage fin |
| Double-clic | revenir à la valeur d'origine |
| Clic droit | taper la valeur |
| Molette ou flèches | pas à pas |

De haut en bas, dans une voie :

| Commande | Rôle |
|---|---|
| Entrée | choisir la source. Voies 1 à 6, mono : canal gauche, droit, ou les deux |
| Effets | la chaîne de VST et d'effets internes |
| AUX, PRE | départ vers la sortie AUX ; PRE le prend avant le fader |
| FX 1 à FX 4 | dose envoyée à chaque effet partagé |
| GAIN | niveau d'entrée, de −10 à +34 dB. À régler en premier |
| PAD (voies mono) | −20 dB, si la source est trop forte |
| 80Hz (voies mono) | enlève les grondements : à allumer sur une voix |
| USB (voies stéréo) | prendre le retour USB à la place de l'entrée |
| HIGH, MID, LOW | aigus, médiums, graves, ±10 dB ; pas de MID sur les voies stéréo |
| A1 à B3 | où va le son |
| PAN ou BAL | gauche, droite |
| Bouton de l'entrée (dans la console : clic sur le nom) | l'entrée de Voicemeeter ; pour les voies 1 à 6, un seul côté, les deux mélangés, ou **Stéréo, comme dans REKA** (pour une musique) |
| MUTE, SOLO | couper la voie ; n'entendre qu'elle |
| PFL | l'écouter dans le bus casque, même fader baissé |
| PEAK | s'allume quand ça sature : baissez GAIN |
| Nom, en bas | double-clic pour le changer |

**À droite, SORTIES** : le niveau de chaque bus et **M** pour le couper. Un clic sur son nom change son rôle : sortie principale, casque ou AUX.
Sur les sorties A, les **millisecondes** ouvrent le réglage du retour de la voix, et **EQ** la correction du casque.

**Les boutons d'urgence**
- **COUPER TOUT** (F12, dans toutes les vues) coupe toutes les sorties. Un second appui les remet comme avant.
- **SANS EFFETS** contourne tous les effets, si l'un d'eux siffle ou sature.
- **STOP LECTURE**, à côté des platines et du studio, les arrête sans couper vos micros.

### Le lecteur de musique

Sous le logo : la pochette, le titre et l'artiste du morceau en cours, avec **précédent**, **lecture ou pause** et **suivant**. Il commande
l'application qui joue : Spotify, Deezer, VLC, YouTube dans le navigateur... Laissez la souris dessus pour lire un titre trop long.

- Un bouton grisé n'est pas proposé par l'application. Beaucoup de sites n'ont pas de « précédent ».
- Il ne change pas le son : pour entendre la musique dans la console, envoyez-la dans une de ses entrées.
- Pour le cacher : *Réglages > Lecteur de musique, sous le logo*.

**Les autres vues** : *Console fidèle* montre seulement les commandes de la console d'origine. *Rack détaillé* ouvre les effets dans un panneau
ou une fenêtre à part. Changer de vue n'arrête jamais le son.

**Les fenêtres ouvertes restent devant la console** : plugins, bibliothèque, réglages, rack détaché. Un clic sur la console ne les cache plus. Elles se
déplacent et se réduisent avec elle, et n'encombrent pas la barre des tâches ; les autres logiciels passent toujours devant quand vous y allez.

![Console fidèle](images/console-fidele.png)

---

## Effets et VST

**Ajouter** : **+ VST** dans la colonne, tapez quelques lettres, Entrée.

| Geste | Effet |
|---|---|
| Clic sur le nom | ouvrir la fenêtre du plugin, ou choisir le programme d'un effet interne |
| Clic sur la pastille | activer ou contourner |
| Glisser | changer l'ordre ou la colonne ; Ctrl pour copier |
| Clic droit | dosage dry/wet, en parallèle, avant ou après le fader, retirer |

**16 effets internes**, sans rien installer : HALL 1 et 2, ROOM 1 et 2, PLATE 1 et 2, SPRING, DELAY 1 et 2, CHORUS 1 et 2, FLANGER, PHASER,
GATED REV, FLANGER+REV, VOCAL ECHO.

**Vos VST3 et vos VST2** sont cherchés tout seuls au démarrage dans les dossiers du système :

| | Linux | Windows |
|---|---|---|
| VST3 | `~/.vst3`, `/usr/lib/vst3`, `/usr/local/lib/vst3` | `C:\Program Files\Common Files\VST3` |
| VST2 | `~/.vst`, `/usr/lib/vst`, `/usr/local/lib/vst` | `C:\Program Files\VstPlugins`, `C:\Program Files\Steinberg\VstPlugins`, `C:\Program Files\Common Files\VST2` |

Sur Fedora et openSUSE, `lib64` remplace `lib` dès que `/usr/lib64/vst3` existe. Dans le doute, `~/.vst3` marche partout.

Beaucoup de VST2 s'installent ailleurs. Pour un autre dossier, ou tout l'ordinateur : la [bibliothèque](#bibliothèque).

- Sous Linux, il faut la **version Linux** du plugin : un VST de Windows ne s'y charge pas.
- Les plugins **32 bits** ne se chargent pas : installez leur version 64 bits.
- Les effets de REAPER (ReaEQ, ReaComp...) se chargent hors de REAPER avec **ReaPlugs**, le paquet gratuit de son éditeur.
- Une **ligne rouge** signale un plugin absent ou en panne ; laissez la souris dessus pour lire pourquoi.

---

## Bibliothèque

Tous vos plugins, vos chaînes d'effets REKA et vos projets REAPER, au même endroit. Bouton **Bibliothèque** en haut, ou **Ctrl+L**.

![Bibliothèque](images/bibliotheque.png)

### Analyser

1. **Ajouter un dossier...**, autant de fois qu'il faut, ou déposez des dossiers dans la liste. La croix en retire un. Aucun dossier : tout
   l'ordinateur est analysé, comme en cochant **Scanner tout le PC**.
2. **ANALYSER**, ou F5. La barre, le nombre d'éléments trouvés, le chemin lu et le temps écoulé suivent en direct.
3. **ANNULER**, ou Échap, arrête l'analyse. Ce qui est déjà trouvé reste.

La console joue pendant ce temps, et vous pouvez fermer la fenêtre : un message annonce la fin.

- **Rapide** : seuls les fichiers nouveaux ou modifiés sont ouverts. La première analyse d'un gros disque prend quelques secondes à quelques
  minutes, selon le disque et le nombre de plugins ; les suivantes, bien moins.
- **Tout le PC** : disques internes et externes, pas les lecteurs réseau. Windows, la corbeille, les caches, `.git` et `node_modules` sont
  passés, puisqu'on n'y trouve jamais de plugin. Un plugin rangé dans un tel endroit se trouve en ajoutant son dossier.
- **Dossiers interdits et raccourcis brisés** : comptés sous la barre, puis passés.
- **Plugin en panne** : point rouge et raison à droite. **Réessayer**, en bas, ouvre à nouveau tous ceux qui ont échoué.

### Chercher et utiliser

| Geste | Effet |
|---|---|
| Taper dans la recherche | nom, éditeur, dossier, ou effet contenu dans une chaîne ; les accents ne comptent pas |
| VST3, VST2, .reka, .rekafx, .rpp | afficher ou cacher ce type |
| Tous les dossiers | n'en garder qu'un |
| Clic sur un titre de colonne | trier |
| Double-clic, Entrée | ajouter le plugin à une voie, ou ouvrir la chaîne |
| Clic droit | ajouter, ouvrir le dossier, copier le chemin |

Point jaune : la chaîne contient des effets que vous n'avez pas. Point rouge : le fichier est inutilisable.

---

## Ouvrir un fichier .reka

[REKA](https://github.com/1337133713377/reka) enregistre toute sa console dans un `.reka`, et la chaîne d'effets d'une entrée dans un `.rekafx`.
REKA Advanced en reprend les chaînes d'effets : l'ordre, les bypass, les surnoms et les réglages de chaque plugin.

![Charger une chaîne](images/chaine.png)

1. **Ouvrez-le** : double-clic dans la [bibliothèque](#bibliothèque), **Ouvrir un fichier...** (Ctrl+O dans la bibliothèque), ou déposez-le sur la fenêtre.
2. **Choisissez la voie** de chaque chaîne, ou « Ne pas charger ». Vert : prêt. Gris : contourné. Rouge : absent de cet ordinateur.
3. **Remplacer les effets déjà en place** : décochez pour ajouter à la suite.
4. **CHARGER**. Un message confirme, avec un bouton **Annuler** pour revenir à ce que vous aviez.

- Un plugin **absent** garde sa place et ses réglages. Installez-le, analysez : il se charge tout seul.
- Les fichiers que REKA enregistre avec **REAPER** ou **Equalizer APO** s'ouvrent aussi, sans les réglages dans le second cas. Les effets
  propres à REAPER (JS, CLAP) et les instruments sont signalés et laissés de côté. Avec **FL Studio**, REKA ne joint pas les effets au fichier.
- Les niveaux, les sorties et les volumes de REKA ne sont pas repris : seulement les effets.
- Un `.reka` enregistré par REKA Advanced est une [scène](#scènes-et-fichiers) : l'ouvrir remet toute la console.

---

## Ouvrir un projet REAPER

Un `.rpp` est un projet REAPER. REKA Advanced y prend les effets **VST3 et VST2** de chaque piste et du master, avec leurs réglages, leur
ordre, leur surnom et leur bypass. Le projet n'est jamais modifié.

![Répartir les VST d'un projet REAPER](images/projet-reaper.png)

1. **Ouvrez-le** : **Ctrl+O**, double-clic dans la [bibliothèque](#bibliothèque), ou déposez-le sur la fenêtre.
2. **Répartissez les pistes** : à droite, la voie de chacune, ou « Ne pas charger ». **Répartir dans l'ordre** met la piste 1 sur la voie 1, la 2
   sur la voie 2, et le master sur le master. Une piste qui porte le nom d'une voie y est déjà placée.
3. **Déplacez un seul VST** si besoin : cliquez dessus et choisissez une autre voie, un bus d'effets ou le master.
4. **CHARGER**, avec ou sans **Remplacer les effets déjà en place**. **Annuler**, dans le message, revient à ce que vous aviez.

- Deux pistes sur la même voie : leurs effets se suivent, dans l'ordre du projet.
- **Rouge** : ce VST n'est pas sur cet ordinateur. Il garde sa place et ses réglages, et se charge une fois installé et analysé.
- **Laissés de côté**, et comptés en haut : les instruments, les effets JS, CLAP et autres formats. Les clips, volumes, envois et
  automations du projet ne sont pas repris.
- Les copies de secours de REAPER (`.rpp-bak`) n'apparaissent pas dans la bibliothèque : renommez-en une en `.rpp` pour l'ouvrir.

---

## Entendre sa voix sans retard

Entre le micro et le casque, chaque étape prend un peu de temps. Sous 15 ms, on ne le remarque presque pas.

![Retour de la voix et délais](images/delais.png)

### Sous Windows
1. Cliquez sur les **millisecondes** à côté de A1, A2 ou A3.
2. Cliquez sur **RETARD AU MINIMUM**. Le son se coupe un instant, c'est normal.
3. **Ça craque ?** Cliquez sur **LE SON CRAQUE ?** : les tampons s'allongent d'un cran.

Dans la même fenêtre, **Cœur audio de REKA (VST en direct)** est coché : vos VST n'ajoutent que leur propre retard. Décoché, ils calculent à part, avec
21 ms d'avance au moins par rack qui en contient. Sous Windows, cette case choisit aussi ce qui fait tourner les VST : le système de REKA si elle est
cochée, un autre sinon. Pour les VST déjà ouverts, ce second changement attend le prochain démarrage.

| Réglage | À savoir |
|---|---|
| Pilote | **MME** est le plus lent, affiché en jaune. **WDM** convient à presque tous. **KS** et **ASIO** peuvent descendre plus bas |
| Tampon | 128, 256 ou 512 échantillons, soit 2,7, 5,3 ou 10,7 ms à 48 kHz. Il en faut un pour le micro et un pour la sortie |
| Délai | un retard ajouté exprès, de 0 à 500 ms. Zéro, sauf pour aligner des enceintes ou une vidéo |
| Mode exclusif | aussi rapide que « swift », mais les autres applications n'ont plus accès au micro |

### Sous Linux
Le retard dépend du tampon de PipeWire. La console en demande un de 512 échantillons ; pour 128 :

```bash
PIPEWIRE_LATENCY=128/48000 RekaAdvanced
```

Si ça craque, essayez `256/48000`.

### Si le retard reste
- **Casque Bluetooth** : il ajoute souvent 100 à 250 ms, que rien ne peut enlever. Prenez un casque filaire.
- **Vous vous entendez deux fois** : coupez « Écouter ce périphérique » dans les propriétés du micro de Windows, ou le retour audio d'OBS.
- **Branchez le casque sur A1**, la sortie la plus directe.
- **Un VST** peut ajouter du retard : il est affiché dans son infobulle.

---

## Corriger le son du casque

Chaque casque a ses défauts : trop de graves, des aigus agressifs. La console peut les compenser à partir des mesures de la base libre
[AutoEq](https://github.com/jaakkopasanen/AutoEq), qui couvre des milliers de modèles.

![Correction du casque](images/casque.png)

1. Cliquez sur **EQ**, à côté de la sortie où est branché le casque.
2. Tapez le modèle, par exemple `hd 600`, puis Entrée. La première recherche demande Internet.
3. Double-cliquez sur le premier résultat : les mesures les plus fiables sont en tête.
4. Le bouton **EQ** du mixeur sert ensuite à comparer avec et sans.

- **Le volume baisse un peu** : c'est voulu, pour ne jamais saturer. Remontez la sortie.
- **Modèle introuvable** : essayez une version proche, ou **IMPORTER UN FICHIER...** avec un `ParametricEQ.txt`, une correction d'Equalizer APO ou de REW.
- Seule la sortie choisie est corrigée. Les sorties B et vos enregistrements gardent le son d'origine.
- Le réglage appartient à l'ordinateur, pas à la scène.

---

## Platines DJ

![Platines DJ](images/platines.png)

**Charger** : choisissez un dossier à gauche, puis **A** ou **B** au bout de la ligne, un double-clic, ou un glisser sur la platine. La recherche descend dans
les sous-dossiers. WAV, AIFF, FLAC, Ogg et MP3 sont lus partout.

| Commande | Rôle |
|---|---|
| PLAY | lecture, arrêt |
| CUE | à l'arrêt, pose le repère, et le fait écouter tant qu'on le tient ; en lecture, y revient |
| SYNC | prend le tempo de l'autre platine et aligne les temps |
| Grand fader | la vitesse, sur ±8, ±16 ou ±50 %. Cliquez sur le pourcentage pour revenir à zéro |
| Plateau | au centre, scratch ; sur le bord, pousse ou freine un peu |
| 1 à 8 | repères : un clic pose ou rejoint, un clic droit efface |
| IN, OUT, BOUCLE | boucles, avec ÷2 et ×2 ; −4 et +4 sautent de quatre temps |
| EFFET, DOSE, RÉGL. | l'effet de la platine, sa quantité, sa durée |
| GAIN, AIGU, MÉDIUM, GRAVE, FILTRE | le son de la platine |
| CASQUE | l'écouter dans le bus casque avant de la passer |
| Crossfader | de A à B ; DOUX pour un fondu, FRANC pour scratcher |
| REC | enregistrer le set, en WAV |

**Le tempo est faux ?** Cliquez sur les BPM : moitié, double, saisie, ou tapez en rythme. La correction est retenue.

**« On n'entend pas cette platine »** : le bandeau rouge donne la raison, le plus souvent A1 éteint sur sa voie. Les platines arrivent dans CH 9/10 ;
le bouton « → Voie » en choisit une autre.

**Écouter la suivante au casque** : il faut deux sorties. Enceintes sur **A1**, casque sur **A2**, puis **CASQUE** sur la platine à préparer.

---

## Studio

![Studio](images/studio.png)

**Enregistrer**
1. **+ Piste** > *Piste d'enregistrement, déjà armée*, puis la source : une voie avec ses effets, une entrée brute, ou un mélange de la console.
2. Touche **R**. Le métronome (**C**) et **Décompte**, une mesure pour se préparer, sont en haut.
3. **Espace** pour arrêter. La prise est aussi un fichier WAV, dans votre dossier Musique.

**Monter**

| Geste | Effet |
|---|---|
| Déposer des fichiers | une piste par fichier |
| Glisser un clip | le déplacer ; Alt pour le copier ; Ctrl pour ignorer la grille |
| Glisser un bord, ou un carré blanc | rogner ; régler le fondu |
| S | couper à la tête de lecture |
| Clic droit | volume, normaliser, muet, fondu croisé |
| Glisser au-dessus de la règle | définir la boucle |
| AUTO, sur la piste | dessiner le volume : un clic pose un point, un clic droit le retire |

Rien de tout cela ne modifie vos fichiers, et tout s'annule avec Ctrl+Z.

**Exporter** : menu du projet, en haut > *Exporter le mixage en WAV...* L'export contient les pistes **sans** les VST de la console. Pour les garder,
enregistrez **L MIX R** sur une piste.

---

## Thèmes

*Réglages > Apparence et thèmes...* Un clic change toute l'application aussitôt, sans rien couper. Le choix revient à chaque ouverture.

![Les six thèmes](images/themes.png)

| Thème | Pour |
|---|---|
| **Studio sombre** | la pénombre ; celui d'origine |
| **Clair net** | le plein jour |
| **Minuit cyber** | la scène et les sets |
| **Studio analogique** | bois, cuivre et ambre |
| **Nord** | des tons froids et doux |
| **Contraste élevé** | lire sans effort |

### Choisir vos couleurs

*Réglages > Couleurs...*

![La page Couleurs](images/couleurs.png)

1. **Teinte de toute l'application** : une seule couleur, et tout le thème la suit. **Retirer** rend celles du thème.
2. **Couleur de chaque élément** : cliquez sur un carré, puis choisissez dans le nuancier ou tapez un code comme `ff8800`. Le résultat se voit
   aussitôt.
3. Pour ne changer qu'une colonne, choisissez-la dans la liste (Voie 1, USB, FX 2, L MIX R...). Sa couleur passe avant celle de toute
   l'application.

**Défaut** rend une couleur au thème, **Tout remettre** les rend toutes. Si vous changez un fond, les textes que vous n'avez pas choisis
s'éclaircissent ou s'assombrissent pour rester lisibles. Changer de thème garde vos couleurs, mais pas la teinte.

### Mettre une image en fond

1. *Réglages > Apparence et thèmes...*, puis **Choisir une image...** (PNG, JPG, WebP ou GIF).
2. Réglez-la, le résultat se voit aussitôt :

| Réglage | Effet |
|---|---|
| Flou | 0 % : image nette. Plus il est fort, moins elle attire l'œil |
| Assombrir l'image | Plus elle est sombre, plus les textes se lisent facilement. Avec un thème clair, elle s'éclaircit |
| Opacité des panneaux | Plus elle est basse, plus l'image se voit à travers les voies |

**Retirer** rend le fond du thème. L'image est copiée dans le dossier de réglages : vous pouvez déplacer ou effacer l'original.

---

## Scènes et fichiers

Une **scène** garde toute la console : niveaux, sorties, effets et réglages des plugins. **Ctrl+S** l'enregistre dans un fichier `.reka`, **Ctrl+O** la
rouvre ; tout est aussi dans le menu en haut à gauche. Elle s'ouvre aussi bien sous Windows que sous Linux, depuis la bibliothèque ou en la déposant sur
la fenêtre. Les appareils, eux, restent propres à chaque ordinateur.

- Vos anciennes scènes `.json` s'ouvrent toujours. Ctrl+S les enregistre alors en `.reka`, à côté : l'ancien fichier reste.
- REKA refuse ces fichiers, car sa console est différente. REKA Advanced les ouvre à partir de la version 0.0.3.

À la fermeture, tout est enregistré, et retrouvé au lancement suivant. Avec Voicemeeter, ses propres niveaux et routes l'emportent à la connexion.

| | Linux | Windows |
|---|---|---|
| Réglages et session | `~/.config/RekaAdvanced` | `%APPDATA%\RekaAdvanced` |
| Prises du studio | `Musique/REKA Advanced/Studio` | `Musique\REKA Advanced\Studio` |
| Sets des platines | `Musique/REKA Advanced/Sets DJ` | `Musique\REKA Advanced\Sets DJ` |

Si vous avez déjà un dossier `Musique/Mixeur 2027` ou `Musique/Console 1202`, il continue de servir.

Après un arrêt brutal, vos réglages reviennent sans les plugins, au cas où l'un d'eux serait en cause. La console propose alors de les recharger.

### Mises à jour

REKA Advanced regarde peu après l'ouverture, puis toutes les six heures, si une version plus récente est en ligne. Rien ne
s'interrompt : un bouton vert **Mise à jour** apparaît en bas à droite. Il ouvre les nouveautés, avec quatre choix :

| Bouton | Effet |
|---|---|
| **Mettre à jour** | télécharge, vérifie, remplace le programme et redémarre dessus. Le son s'arrête quelques secondes ; les réglages restent |
| **Navigateur** | télécharge le fichier, à remplacer vous-même |
| **Plus tard** | ferme la fenêtre ; le bouton vert reste |
| **Ignorer cette version** | plus rien jusqu'à la suivante |

Pour chercher tout de suite : *Réglages > Rechercher une mise à jour...* Un programme compilé sur votre ordinateur ne se met pas à jour
seul : voir [Linux](#mettre-à-jour).

---

## Raccourcis

| Partout | |
|---|---|
| **F12** | couper ou remettre tout le son |
| Ctrl+L | bibliothèque |
| Ctrl+, | réglages |
| Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Maj+S | scène : nouvelle, ouvrir, enregistrer, enregistrer sous |
| Tab | passer d'une commande à l'autre |

| Bibliothèque | |
|---|---|
| Ctrl+F | chercher |
| F5 | analyser |
| Échap | annuler l'analyse, ou effacer la recherche |
| Haut, Bas, Entrée | choisir, utiliser |
| Ctrl+O | ouvrir un fichier `.reka`, `.rekafx` ou `.rpp` |

| Réglages | |
|---|---|
| Ctrl+Tab, Ctrl+Maj+Tab | page suivante, précédente |

| Studio | |
|---|---|
| Espace, R, Début | lecture ou arrêt, enregistrer, retour au début |
| S, Suppr, Ctrl+D | couper, supprimer, dupliquer |
| Ctrl+Z, Ctrl+Y | annuler, rétablir |
| Ctrl+C, Ctrl+V, Ctrl+A | copier, coller, tout sélectionner |
| Ctrl+I | importer des fichiers |
| L, C, M, F | boucle, métronome, mixage des pistes, tout voir |
| Ctrl+N, Ctrl+O, Ctrl+S | dans le studio, ils portent sur le **projet** |

| Platines | A | B |
|---|---|---|
| CUE, PLAY, SYNC | F1, F2, F3 | F5, F6, F7 |

---

## Dépannage

### On n'entend rien
1. **COUPER TOUT** est-il allumé ? Appuyez sur F12.
2. L'afficheur de la voie bouge-t-il ? Sinon, vérifiez l'entrée dans *Réglages > Périphériques...*
3. **A1** est-il allumé sur la voie, son fader levé, et aucune autre voie en **SOLO** ?
4. **A1** a-t-il un appareil, et n'est-il pas coupé par **M**, dans SORTIES ?
5. *Réglages > Diagnostic du moteur audio...* dit ce qui manque.

### Le son

| Symptôme | Quoi faire |
|---|---|
| Craquements | [le son craque](#le-son-craque) |
| Sifflement qui monte | larsen : F12, puis éteignez A1 sur la voie du micro |
| Vos amis s'entendent parler | éteignez **B1** sur la voie qui reçoit Discord |
| Vos amis ne vous entendent pas | **B1** allumé sur la voie du micro ; dans Discord, le micro doit être la sortie B1 |
| Un plugin siffle ou sature | **SANS EFFETS**, puis rallumez-les un à un |
| Voix en retard | [entendre sa voix sans retard](#entendre-sa-voix-sans-retard) |

### Le son craque

**« A2 était trop fort et crépitait »** : la console vient de baisser cette sortie pour qu'elle ne dépasse plus le maximum. Montez le volume du casque ou
des enceintes à la place. Pour entendre plus fort sans ça, baissez plutôt la sortie du VST qui pousse le son.

Dans *Réglages > Retour de la voix et délais...*, cliquez sur **LE SON CRAQUE ?** Si ça ne suffit pas, essayez l'autre cœur audio, en décochant **Cœur
audio de REKA (VST en direct)**. Un VST en retard ne coupe alors plus le son, et les tampons s'allongent tout seuls. En
échange, la voix revient un peu plus tard. À côté s'affichent les retards rattrapés et le VST le plus lent : c'est lui qu'il faut alléger en premier.

**Pour savoir d'où ça vient**, dans la même fenêtre, cliquez sur **COPIER LE RAPPORT** juste après un craquement, puis collez-le à qui vous aide. Il donne
l'heure de chaque accident et le VST en cause, le niveau de chaque sortie, et ce qui fait tourner chaque VST (*hôte REKA* ou *hôte JUCE*). Pour chaque VST, il compte aussi les craquements **nés ici** et ceux **déjà à l'entrée**. Rien n'est envoyé tout seul.

Si ça continue, regardez les **décrochages**, en bas à droite :

1. **Sous Linux**, essayez `PIPEWIRE_LATENCY=1024/48000 RekaAdvanced`.
2. **Le compteur monte** : l'ordinateur ne suit pas. Dans *Rack détaillé*, retirez l'effet dont le CPU est le plus haut.
3. **Le compteur ne bouge pas** : le défaut vient d'ailleurs. Appuyez sur **SANS EFFETS** ; si le bruit s'arrête, un effet en est la cause.
   Sinon, essayez un autre port USB, sans multiprise, et réglez Windows et Voicemeeter sur la même fréquence, par exemple 48 000 Hz.
4. **Voix de robot ou grésillement, même console fermée** : le défaut est entre Windows et Voicemeeter. VB-Audio
   [conseille](https://voicemeeter.com/quick-tips-stutters-crackling-sound-robot-voice/) d'ouvrir le Gestionnaire des tâches en administrateur, onglet
   *Détails*, puis un clic droit sur `audiodg.exe` : priorité **Haute**, et **Définir l'affinité** sur un seul cœur. À refaire après chaque redémarrage.

### Le lecteur de musique

| Symptôme | Quoi faire |
|---|---|
| « Rien en lecture » alors qu'un morceau joue | l'application ne s'annonce pas au système. Sous Windows, elle doit apparaître avec les touches de volume ; sous Linux, dans les commandes multimédias du bureau |
| Il montre une autre application | mettez-la en pause : le lecteur suit celle qui joue |
| Pas de pochette | l'application n'en donne pas, ou, sous Linux, elle est en ligne et la connexion manque |

### Plugins, fichiers .reka et projets REAPER

| Symptôme | Quoi faire |
|---|---|
| REKA dit « Ce fichier n'est pas une sauvegarde REKA » | c'est une scène de REKA Advanced : ouvrez-la ici |
| Un plugin n'apparaît pas | dans la [bibliothèque](#bibliothèque), ajoutez son dossier et analysez ; vérifiez qu'aucun filtre n'est éteint |
| Il apparaît avec un point rouge | lisez la raison à droite, réinstallez-le, puis **Réessayer** |
| Un `.dll` n'apparaît pas | ce n'est pas un VST2 |
| « Plugin 32 bits : non pris en charge » | installez la version 64 bits du plugin |
| ReaEQ, ReaComp ou un autre effet de REAPER reste rouge | installez **ReaPlugs**, gratuit, puis analysez |
| « aucun VST dans ce projet » | ses pistes n'ont que des instruments ou des effets d'un autre format |
| « Ce fichier de REKA est abîmé » | il est incomplet : reprenez l'original |
| Une chaîne faite avec Equalizer APO s'ouvre sans ses réglages | Equalizer APO ne les donne pas : réglez les effets, puis enregistrez une scène |

### Sous Windows

| Symptôme | Quoi faire |
|---|---|
| « En attente du moteur audio » | lancez Voicemeeter Banana ou Potato, ou suivez l'assistant ; redémarrez le PC après son installation |
| Mauvaise édition | Voicemeeter simple est ouvert : fermez-le et ouvrez Banana ou Potato |
| « Les points d'insertion sont déjà pris » | une autre application s'en sert : fermez celle que nomme la console |
| Le micro reste muet partout | *Paramètres > Confidentialité et sécurité > Microphone* : autorisez les applications de bureau |
| Rien ne passe malgré tout | choisissez un appareil pour A1 : c'est lui qui donne l'horloge à Voicemeeter |

### Sous Linux

| Symptôme | Quoi faire |
|---|---|
| `RekaAdvanced : commande introuvable` | refaites la ligne `sudo cmake --install ...`, puis essayez `/usr/local/bin/RekaAdvanced` |
| « En attente du moteur audio » | `systemctl --user restart pipewire pipewire-pulse wireplumber` |
| Les entrées « REKA Advanced » n'apparaissent pas | elles n'existent que quand la console est ouverte ; WirePlumber doit tourner |
| La fenêtre ne s'ouvre pas, sous Wayland | installez XWayland : `xwayland`, `xorg-x11-server-Xwayland` ou `xorg-xwayland` selon la distribution |
| La recherche de casques est indisponible | installez le paquet de développement de curl de l'étape 1, supprimez le dossier `build`, recompilez |
| Compilation arrêtée par « Killed » | la mémoire manque : `cmake --build build -j2` |
| Compilation refusée, « CMake 3.24 or higher is required » | distribution trop ancienne : mettez-la à jour ; le programme tout prêt n'y marche pas non plus |
| `git pull` puis une erreur étrange | supprimez le dossier `build` et reprenez l'étape 2 à partir de `cmake -S` |

### Rien n'y fait
[Ouvrez un ticket](https://github.com/1337133713377/Reka-advanced/issues) avec votre système, votre carte son et ce qu'affiche *Diagnostic du moteur audio*.

---

## Ce que la console ne fait pas

- Pas de MIDI, ni d'instruments virtuels, ni de contrôleur DJ.
- Les scènes `.reka` enregistrées ici ne s'ouvrent pas dans REKA.
- Aux platines, changer la vitesse change aussi la hauteur du son, comme sur un vinyle.
- **+48 V** n'est qu'un témoin : l'alimentation du micro se commute sur votre carte son.
- Sous Linux, JACK seul fonctionne, mais sans entrées virtuelles visibles par les autres applications.
- La partie Voicemeeter est testée contre un simulateur, et reste à éprouver sur de vraies machines.

Pour aller plus loin : [compilation et options](BUILD.md) · [fonctionnement interne](ARCHITECTURE.md) · [compromis techniques](COMPROMIS.md) ·
[interface en détail](UI_SPEC.md) · [plan de tests](TEST_PLAN.md)
