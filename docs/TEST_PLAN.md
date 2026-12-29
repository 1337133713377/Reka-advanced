# Plan de tests

## 1. Tests automatiques

`ctest` les lance tous ; la CI (`.github/workflows/build.yml`) fait de même sous Windows et Linux à
chaque envoi.

| Suite | Vérifie | Windows | Linux |
|---|---|:-:|:-:|
| `unit.scene` | aller-retour JSON exact, fichiers abîmés ou incomplets, valeurs hors plage, accents | ✓ | ✓ |
| `unit.reka` | lecture des `.reka` et `.rekafx` de REKA, REAPER, Equalizer APO et Banana ; fichiers abîmés, tronqués ou trop gros refusés ; scène écrite en `.reka` et relue ; projets `.rpp` : pistes, master, VST gardés, autres formats laissés de côté | ✓ | ✓ |
| `unit.scan` | dossiers écartés, liens brisés et en boucle, dossiers interdits, raccourcis Windows, en-têtes des plugins, annulation, mémoire des fichiers déjà vus | ✓ | ✓ |
| `unit.library` | recherche, filtres, tri ; thèmes complets et assez contrastés ; couleurs choisies : partout, par colonne, teinte lisible quelle qu'elle soit, réglages abîmés | ✓ | ✓ |
| `unit.dsp` | loi de fader réversible, courbes d'égaliseur, 16 programmes bornés et sans clic, retard changé sans claquer, saturation évitée sans marche de volume | ✓ | ✓ |
| `unit.eq` | profils AutoEq, Equalizer APO et REW, refus expliqués, son conforme à la courbe, fondu sans clic, sortie seule corrigée ; recherche, liste gardée, hors ligne, avec un **faux réseau** | ✓ | ✓ |
| `unit.rack` | série, parallèle, dry/wet, bypass, PDC à l'échantillon près, NaN, surcharge, modification pendant l'audio, effet ajouté, déplacé ou retiré sans claquer ; plugin bloqué ou trop lent : ni attente, ni claquement, le son de l'effet se prolonge ; résultat presque prêt attendu un instant ; avance qui ne bouge pas pendant que le son joue ; craquement attribué au bon effet | ✓ | ✓ |
| `unit.mix` | matrice, gains, mute, solo du moteur Linux | ✓ | ✓ |
| `unit.engine` | gain, PAD, PAN, AUX pré/post, insert post-fader, insert USB, cœur de REKA (VST dans le bloc reçu, aucun retard ni limiteur, même son que REKA à l'échantillon près), passage d'un cœur à l'autre, retours FX et leurs sorties, PFL, LINE/USB, changement de fréquence, onze gestes sans claquement | ✓ | ✓ |
| `unit.voicemeeter` | connexion, Banana et Potato, synchronisation, inserts audio, voies internes, délais et tampons, cartes et pilotes, cartes relues seulement si besoin, décrochages comptés, un seul bloc perdu compris, blocs livrés par paquets, reconnexion — avec un **faux Voicemeeter** | ✓ | ✓ |
| `unit.controller` | qui fait foi à la connexion, platine jouée à travers un faux Banana jusqu'à A1, retour de la voix et retard au minimum, sortie trop forte baissée une seule fois, scènes hors ligne, racks, effet déplacé d'une colonne à l'autre, plugins absents, puis chargés en fin d'analyse, chaîne chargée puis annulée, tampons rallongés cran par cran, à la main ou tout seuls, réglage refusé qui n'est pas redemandé, tampon refusé par un pilote ASIO, sauvegarde qui n'interroge que les plugins modifiés, journal du son | ✓ | ✓ |
| `unit.media` | lecture à vitesse variable, tempo détecté à 0,03 % près, WAV écrits et relus, fichier interrompu ; vidéo d'ouverture : images, son, durée, fichier abîmé | ✓ | ✓ |
| `unit.dj` | calage de la synchro, boucles, repères, CUE, scratch, égaliseur, crossfader, casque, enregistrement ; colonnes cachées avec Banana | ✓ | ✓ |
| `unit.studio` | édition et annulation, fichiers de projet, lecture exacte, fondus, automation, prises recalées, export | ✓ | ✓ |
| `unit.nowplaying` | lecteur de musique : pause, commandes, pochettes, application fermée ou figée, avec un **faux système** | ✓ | ✓ |
| `unit.wallpaper` | image de fond : réduction, flou, assombrissement, copie, fichier illisible refusé, réglages abîmés corrigés | ✓ | ✓ |
| `unit.update` | description des mises à jour, refus de celles qui sont abîmées ou mènent ailleurs | ✓ | ✓ |
| `packaging.version` | numéro de version plus grand à chaque publication, refus sinon (si Python est installé) | ✓ | ✓ |
| `integration.PipeWire` | vrai serveur : son joué dans VAIO, capté sur B1 et A1, serveur tué puis relancé, nettoyage ; platine et piste du studio captées aux haut-parleurs, prise enregistrée, COUPER TOUT ; son de l'ouverture hors de la console | | ✓ |
| `integration.JACK` | vrai serveur `jackd`, repli et reconnexion | | ✓ |
| `integration.Scanner` | vraie analyse : plugins bon, planteur et figé, seconde passe sans rien rouvrir, annulation, fichiers effacés ou modifiés, catalogue gardé | ✓ | ✓ |
| `integration.Chains` | `.rpp` réparti sur les voies, VST2 et VST3 ensemble ; `.reka` ouvert puis chargé dans un vrai plugin VST3, réglages retrouvés, plugin absent gardé en place ; scène enregistrée en `.reka` et rouverte, ancienne scène `.json`, dossier interdit | ✓ | ✓ |
| `integration.NowPlaying` | vrai D-Bus et faux lecteur sous Linux, vrais contrôles média sous Windows : morceau, pochette, commandes | ✓ | ✓ |
| `integration.PluginHost` | vrais plugins VST3 et VST2, plugin qui plante, plugin figé, état, latence, fenêtre ; sous Windows, les mêmes dans l'hôte de REKA, et leurs réglages passés d'un hôte à l'autre ; fichiers WAV, AIFF, FLAC, OGG, MP3 et fichiers abîmés ; téléchargement depuis un serveur local, qui se coupe, se tait ou déborde ; mise à jour complète d'un faux programme, fichier abîmé, annulation | ✓ | ✓ |

Les tests PipeWire et JACK lancent leur propre serveur, isolé : votre session audio n'est pas touchée.

L'installation Linux du [guide](GUIDE.md) est essayée ligne par ligne sur Ubuntu, Debian, Fedora, Arch et openSUSE neufs, jusqu'à
l'ouverture de la fenêtre (`.github/workflows/guide.yml`).

La vraie base AutoEq demande Internet : la CI l'essaie à part, sans bloquer.

```bash
./build/tests/reka_advanced_host_tests --no-skip "--test-case=*AutoEq*"
```

Recherche d'erreurs mémoire et d'accès concurrents (Linux) :

```bash
cmake -S . -B build-tsan -G Ninja -DREKA_ADVANCED_BUILD_APP=OFF -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_CXX_FLAGS="-fsanitize=thread" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=thread"
cmake --build build-tsan && ctest --test-dir build-tsan --output-on-failure
# même chose avec -fsanitize=address,undefined
```

## 2. Windows, avec un vrai Voicemeeter

**À faire avant toute diffusion**, avec Banana puis avec Potato : ces points n'ont été vérifiés qu'avec le
faux Voicemeeter.

| # | Action | Résultat attendu |
|---|---|---|
| W1 | Lancer sans Voicemeeter installé | l'assistant propose la page officielle ; aucun plantage |
| W2 | Installer Banana ou Potato, redémarrer, lancer la console | un bouton « Démarrer » par édition installée, puis connexion |
| W3 | Lancer avec Voicemeeter Standard ouvert | « mauvaise édition », en clair |
| W4 | Bouger les faders de Voicemeeter, puis ceux de la console | l'autre suit, sans à-coup ni retour en arrière |
| W5 | Jouer de la musique vers « Voicemeeter Input » | voie 7/8 active, égaliseur audible |
| W6 | Ajouter une réverbération en insert, puis sur FX 1 | audible ; latence affichée ; pas de craquement |
| W7 | Fermer Voicemeeter, attendre 10 s, le rouvrir | perte signalée, reconnexion seule, réglages de Voicemeeter conservés |
| W8 | Changer la taille de bloc et la fréquence dans Voicemeeter | l'audio reprend en moins d'une seconde |
| W9 | Laisser une autre application prendre les inserts | son nom apparaît ; reprise dès qu'elle les rend |
| W10 | Fenêtre d'activation de Voicemeeter affichée | la console attend ou signale, et **n'interagit pas** avec elle |
| W11 | Débrancher puis rebrancher la carte son A1 | l'audio reprend sans relancer la console |
| W12 | Banana : jouer une platine dans la voie 9/10, puis 4, puis USB | on l'entend en A1 chaque fois ; la colonne apparaît avec le morceau, son fader et son MUTE agissent |
| W13 | Éteindre A1 sur la voie de la platine qui joue | bandeau rouge avec la raison ; il part quand on rallume A1 |
| W14 | Mettre 500 ms à A1 dans System Settings, puis SUPPRIMER LES DÉLAIS | le retard s'affiche en rouge, puis disparaît, à l'oreille aussi ; System Settings montre 0 |
| W15 | RAPIDE, puis SÛR | brève coupure, bloc de la barre d'état à 128 puis 512 ; mêmes valeurs dans System Settings |
| W16 | Banana : piste du studio dans USB, SOLO sur cette voie pendant qu'un micro est ouvert | seul le retour USB s'entend |
| W17 | Carte et micro en MME, s'écouter au casque sur A1, puis RETARD AU MINIMUM | cartes en WDM dans Voicemeeter, tampons à 128, « swift » actif ; la voix revient nettement plus tôt, les millisecondes baissent |
| W18 | Même chose avec une carte ASIO sur A1 | la carte reste en ASIO. Si le son décroche, son tampon passe à 512 ; si elle le refuse, le son revient en dix secondes |
| W27 | Dix plugins lourds sur plusieurs voies, ouvrir et fermer leurs fenêtres, dix minutes | aucun craquement ; « retards d'effets rattrapés » peut monter |
| W28 | Pousser tous les gains de deux voies vers A1 | fort, mais sans grésillement |
| W19 | EQ sur A2, chercher son casque, l'appliquer, comparer | différence audible sur A2 seulement ; ni clic ni retard ; profil retrouvé au lancement suivant |
| W20 | Lancer la console | vidéo et son ensemble, fluides ; un clic la passe ; puis la console, déjà connectée |
| W21 | Lancer un ancien `RekaAdvanced.exe`, attendre dix secondes, **Mise à jour**, **Mettre à jour** | téléchargement, redémarrage sur la nouvelle version, réglages gardés, plus de `RekaAdvanced.old.exe` |
| W22 | Musique dans le VAIO, fenêtre réduite, puis un jeu en plein écran, dix minutes | aucun craquement ; décrochages inchangés en bas à droite |
| W23 | Tampons à 128, puis charger le processeur | décrochages comptés ; sans rien toucher, tampons à 512, « swift » décoché, et un message le dit |
| W24 | Musique en cours : ajouter, déplacer, retirer des VST | aucun claquement |
| W25 | Spotify, puis YouTube dans le navigateur : regarder le lecteur, puis ses trois boutons | pochette, titre et artiste justes ; l'application obéit |
| W26 | Ctrl+S, fermer, rouvrir le `.reka` par Ctrl+O, puis en le déposant | même console ; une confirmation est demandée au dépôt |

## 3. Linux

| # | Action | Résultat attendu |
|---|---|---|
| L1 | Ubuntu, Fedora et Arch, sessions X11 et Wayland | la console s'ouvre, le son passe |
| L2 | Réglages du son du système | trois sorties et trois micros « REKA Advanced » |
| L3 | Choisir « REKA Advanced - Sortie B1 » comme micro dans Discord ou OBS | le mixage y arrive |
| L4 | `systemctl --user restart pipewire` pendant la lecture | reconnexion seule |
| L5 | Brancher et débrancher une carte USB affectée à A1 | la liaison revient avec elle |
| L6 | `PIPEWIRE_LATENCY=128/48000` | bloc de 128 affiché ; peu ou pas de décrochages |
| L7 | Quitter | plus aucun périphérique « REKA Advanced » |
| L8 | JACK seul, sans PipeWire | connexion, et avertissement sur les entrées virtuelles |
| L9 | Spotify, VLC, Firefox : regarder le lecteur, puis ses trois boutons | pochette, titre et artiste justes ; l'application obéit |

## 4. Plugins

À essayer sur chaque OS avec cinq plugins au moins : un gratuit simple, un à forte latence (limiteur
à anticipation), un à grande interface OpenGL, un protégé par un gestionnaire de licence, un ancien.

| # | Action | Résultat attendu |
|---|---|---|
| P1 | Analyse complète | chaque plugin apparaît, ou figure parmi les bloqués avec une raison |
| P2 | Ouvrir, redimensionner, fermer l'interface ; retirer le plugin fenêtre ouverte | aucun plantage |
| P3 | Régler, enregistrer la scène, relancer, rouvrir | réglages identiques |
| P4 | Ouvrir cette scène sur l'autre OS | plugins présents retrouvés ; absents signalés, état gardé |
| P5 | Plugin à forte latence sur une seule voie, même source sur deux voies | aucun effet de peigne |
| P6 | Tuer l'application pendant l'utilisation, relancer | la session revient sans plugins et propose de les recharger |
| P7 | Glisser un plugin d'une colonne à l'autre, fenêtre ouverte, pendant la lecture ; puis avec Ctrl | il suit avec ses réglages ; la copie est indépendante ; pas de coupure |
| P8 | Supprimer `plugins.xml` du dossier de réglages, relancer avec une session contenant un plugin | rouge pendant l'analyse, puis vert sans intervention |
| P9 | Bibliothèque : « Scanner tout le PC » pendant la lecture d'un morceau, annuler, relancer | pas de coupure ; l'annulation répond aussitôt ; la seconde analyse est bien plus courte |
| P10 | Ouvrir un `.reka` enregistré sur ce PC par REKA, puis Annuler | mêmes effets, mêmes réglages ; l'annulation rend la console d'avant |
| P11 | Déposer un `.rekafx` sur la fenêtre, et un dossier dans la liste de la bibliothèque | la chaîne s'ouvre ; le dossier s'ajoute |
| P12 | Passer les six thèmes, une fenêtre de plugin et une plaque détachée ouvertes, puis relancer | tout change aussitôt, le choix est retrouvé |
| P12b | *Réglages > Couleurs* : une teinte, puis le MUTE et le fond d'une seule voie, dans les quatre vues ; relancer | tout change à mesure, le choix est retrouvé, « Tout remettre » rend le thème |
| P13 | Ouvrir un vrai `.rpp`, « Répartir dans l'ordre », envoyer un VST sur un bus d'effets, CHARGER | mêmes effets et mêmes réglages que dans REAPER ; Annuler rend la console d'avant |
| P14 | Sous Windows, plusieurs VST2 du commerce : fenêtre, son, scène enregistrée et rouverte | ils se comportent comme les VST3 |
| P15 | Ouvrir un plugin et la bibliothèque, cliquer sur la console, la réduire, la ramener, puis passer à un autre logiciel | les deux restent devant la console, partent et reviennent avec elle, sans rester devant l'autre logiciel |

## 5. Studio et platines, avec une vraie carte son

| # | Action | Résultat attendu |
|---|---|---|
| S1 | Enregistrer sa voix sur une piste pendant que d'autres jouent, puis tout réécouter | la voix tombe en place ; sinon, noter l'écart et le pilote |
| S2 | Enregistrer 30 minutes sur quatre pistes | aucune coupure ; fichiers complets |
| S3 | Tuer l'application pendant une prise, relancer | le WAV de la prise est lisible, le projet revient |
| S4 | Exporter, puis ouvrir le WAV ailleurs | même mixage, sans saturation |
| D1 | Charger vingt morceaux variés, comparer le tempo à une valeur connue | exact, ou corrigé par ×2 ou ÷2 |
| D2 | Mixer deux morceaux avec SYNC pendant cinq minutes | les temps restent ensemble |
| D3 | Écouter la platine B au casque pendant que A joue en salle | B ne sort que dans le casque |
| D4 | Passer d'une vue à l'autre pendant la lecture | aucune coupure |
| U1 | COUPER TOUT (F12) dans chaque vue, puis de nouveau | silence immédiat sur toutes les sorties ; tout revient comme avant |

## 6. Fidélité à la console

Avec la console ou son manuel sous les yeux : ordre des 16 effets, valeur du PAD, seuils et nombre
des LED, teintes des potards, sérigraphie. Corriger `src/core/model/ConsoleSpec.h` et `src/ui/Theme.h`.

## 7. Endurance et performance

- Huit heures de lecture avec huit plugins : décrochages, mémoire et CPU stables.
- Bloc de 128 à 48 kHz : CPU de la barre d'état sous 50 %, aucun slot coupé pour surcharge.
