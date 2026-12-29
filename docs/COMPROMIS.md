# Compromis techniques

## Licence de JUCE

JUCE 9 est sous double licence : **AGPLv3** ou commerciale. Distribuer l'application gratuitement
sous AGPLv3 oblige à publier tout le code sous cette licence, que chacun peut alors reprendre.

Le fichier `LICENSE` est aligné sur celui de REKA : « tous droits réservés ». **Ce choix suppose que les auteurs ont une licence
JUCE commerciale**, au moins pour distribuer les programmes. JUCE en vend plusieurs niveaux, selon le chiffre d'affaires ; leurs
conditions sont sur [juce.com](https://juce.com/get-juce/). Sans elle, il faut passer le dépôt sous AGPLv3. REKA, écrit en Python, n'a pas
cette contrainte.

## Fichiers .reka

- **Une scène est un `.reka`, mais pas une sauvegarde de REKA.** Même archive, autre contenu : REKA refuse le fichier avec un message clair. Le lui
  faire accepter obligerait à inventer des niveaux et des réglages, et son import remplacerait ceux de la personne.
- **Seules les chaînes d'effets sont reprises**, pas les niveaux ni les sorties : les deux consoles n'ont pas les mêmes voies.
- **Pas d'association de fichiers** : un `.reka` s'ouvre depuis l'application ou en le déposant sur sa fenêtre, pas d'un double-clic dans
  l'explorateur.

## Projets REAPER

- **Seuls les effets VST3 et VST2 sont repris**, piste par piste. Ni clips, ni volumes, ni envois, ni automations : REKA Advanced n'est pas REAPER.
- Les effets rangés dans un conteneur de REAPER sont mis à la suite des autres. Ceux de l'entrée d'une piste ne sont pas repris.
- Un VST2 qui n'enregistre pas ses réglages d'un bloc retrouve la valeur de chacun de ses paramètres.
- Les réglages passent d'un ordinateur à l'autre tant que le plugin est le même. Certains plugins changent de format entre leur version VST2 et
  VST3 : la version installée doit être celle du projet.

## Lecteur de musique

- Il montre ce que les applications annoncent au système. Un programme qui n'annonce rien reste invisible.
- Une pochette donnée par une adresse internet (Spotify sous Linux) est téléchargée à cette adresse. Rien d'autre n'est envoyé.
- Une lecture par seconde, seulement quand le mixeur est affiché : un changement fait ailleurs apparaît donc avec une seconde de retard au plus.

## Analyse de tout l'ordinateur

- Les dossiers écartés le sont par leur nom ou leur place, sans être ouverts. Un plugin rangé dans un dossier nommé `cache` n'est donc pas trouvé par
  l'analyse du PC ; il l'est en choisissant son dossier.
- Un disque lent reste lent : la première analyse d'un gros disque dur dépend surtout de lui.
- Les lecteurs réseau et les disques optiques ne sont pas parcourus. Un dossier réseau peut être ajouté à la main.

## VST2

Steinberg ne délivre plus de licence VST2 depuis 2018 et ne distribue plus son SDK. **Le dépôt n'en contient aucun fichier.** Il a sa propre
description de l'interface, écrite pour REKA Advanced : les nombres et les structures dont un hôte a besoin
(`src/host/vst2`), comme [REKA](https://github.com/1337133713377/reka) en a déjà une (`src/host/reka/Vst2Abi.h`, avec son hôte). JUCE se sert de la première.

- C'est un choix courant chez les logiciels libres, mais pas une autorisation de Steinberg. Avant une distribution commerciale, faites-le
  vérifier par un juriste. Pour s'en passer, il suffit de retirer `JUCE_PLUGINHOST_VST` de `src/host/CMakeLists.txt` : plus aucun VST2 n'est alors analysé, donc chargé.
- **64 bits seulement.** Charger un plugin 32 bits demanderait un second programme et un pont entre les deux.
- **Essayé** avec 214 plugins libres sous Linux : son, réglages enregistrés puis relus, et 16 fenêtres ouvertes. Sous Windows, avec les plugins de test
  de la CI seulement.

## Interfaces de plugins sous Linux : X11 ou Wayland

Les plugins VST Linux dessinent dans une fenêtre X11 que l'hôte leur fournit. JUCE utilise lui aussi X11.

- Session X11 : fonctionnement natif.
- Session Wayland : l'application passe par **XWayland**, présent par défaut sur les grandes
  distributions. À l'échelle fractionnaire, l'image peut être légèrement floue.
- Session Wayland sans XWayland : l'application ne s'ouvre pas.
- **Debian 12** : son PipeWire n'annonce pas les décrochages. Le compteur, en bas à droite, reste donc à zéro.

## Taille de bloc et latence

| | Qui la fixe | Où la changer |
|---|---|---|
| Windows | le pilote de la sortie A1 de Voicemeeter | Réglages > Retour de la voix et délais, ou System Settings de Voicemeeter |
| Linux | PipeWire ; l'application demande 512 échantillons | `PIPEWIRE_LATENCY=128/48000 RekaAdvanced` |

**Décrochages sous Windows** : l'API de Voicemeeter ne les annonce pas. La console les compte elle-même, quand elle a mis plus de temps que
le bloc n'en dure, quand le bloc suivant arrive bien trop tard, ou quand des échantillons manquent par rapport à l'heure. Un craquement né après Voicemeeter, dans la carte ou son pilote, lui échappe.

À 48 kHz, un bloc de 512 dure 10,7 ms, un bloc de 128, 2,7 ms. Plus il est court, moins un plugin a
de temps pour calculer.

**Le cœur audio de REKA**, en service au départ : les VST d'une voie passent les uns après les autres dans le bloc de Voicemeeter. C'est le plus simple et le
plus direct, mais un VST qui dépasse la durée du bloc fait décrocher tout le son. Un VST lent à répondre (Pro-L 2 avec un long lookahead : 65 ms) met sa
voie en retard sur les autres.

**Sous Windows, ce cœur vient avec l'hôte de plugins de REKA**, à la place de celui de JUCE. Il est plus simple : il ne redémarre jamais un plugin qui
tourne, et ne transmet pas à sa fenêtre les valeurs que son calcul renvoie par des paramètres (quelques VU-mètres peuvent rester immobiles).
Changer de cœur ne change l'hôte que des plugins chargés ensuite : au prochain démarrage pour ceux déjà ouverts.

**Le cœur de REKA Advanced**, si on décoche celui de REKA : chaque rack qui contient un plugin ajoute 1 024 échantillons de retard au moins (21 ms), et
davantage si l'un d'eux est souvent en retard, mais sans changer pendant que le son joue : les premiers retards s'entendent donc un peu, et la session
suivante part avec assez d'avance. Le moteur peut aussi attendre un plugin, un quart du bloc au plus. Une voix qui passe par un VST de sa voie, puis un autre du master, compte donc deux marges. C'est le prix
d'un son qui ne coupe pas ; sans VST, rien n'est ajouté. Il ne peut rien contre un craquement né
dans la carte son, son pilote ou un autre logiciel.

**Craquements dans le rapport** : une cassure d'onde nette est repérée, pas une distorsion ni un souffle. Un gate qui s'ouvre d'un coup en est une aussi. Un
craquement qui naît après la console, dans Voicemeeter ou la carte son, n'y figure pas.

**Réglages d'un VST** : la sauvegarde automatique les prend quand sa fenêtre se ferme, pas avant. Si l'ordinateur s'éteint d'un coup avec la fenêtre
ouverte, ce qu'on venait d'y régler est perdu. Enregistrer la scène ou quitter normalement garde tout.

**Une sortie trop forte est baissée, pas compressée.** Un égaliseur poussé de 10 dB suffit à dépasser le maximum, et la sortie crépite. La console baisse
alors le fader de cette sortie juste sous le maximum, et l'y laisse : le son garde ses nuances, mais il est moins fort, à rattraper sur le casque ou les
enceintes. Le premier dixième de seconde peut encore crépiter. Le fader ne remonte jamais seul et ne descend pas sous −24 dB. *Réglages > Baisser une
sortie trop forte* l'éteint. Dans le cœur de REKA, rien d'autre ne retient le volume.

**Les voies 1 à 6 sont mono au départ**, avec le côté gauche de leur entrée, comme sur la console d'origine. REKA garde les deux côtés : *Stéréo,
comme dans REKA*, dans le menu de l'entrée de la voie, fait pareil. Le studio enregistre quand même ces voies en mono.

**Au-dessus du maximum**, le cœur de REKA Advanced baisse aussi le son un court instant au lieu de le laisser saturer. Pour le faire en douceur, il retient toujours le son 1,5 ms. Un enregistrement du studio garde le niveau d'avant.

**Le retour de la voix affiché est un minimum** : délai ajouté à la sortie, tampon du micro, tampon de la
sortie et latence des effets. En WDM partagé, Windows livre le micro au mieux toutes les 10 ms ; le mode
« swift » ou exclusif descend plus bas, au risque de craquements sur certaines cartes. La carte son, son pilote et un casque Bluetooth (souvent 100 à 250 ms) s'y ajoutent sans que rien
ne permette de les lire. Sont hors de portée aussi : « Écouter ce périphérique » de Windows, et le retour
audio d'OBS ou de Discord, qui font entendre le son une seconde fois.

Au-delà de 16 384 échantillons de latence pour un slot, la compensation s'arrête.

## Limites de l'API Voicemeeter

- Les inserts audio ne servent qu'une application à la fois.
- L'API donne le nom des cartes, pas leur pilote. La console ne l'affiche que s'il se déduit sans ambiguïté.
- **MME** ne descend pas sous 512 échantillons ici : c'est la valeur basse conseillée par VB-Audio.
- **Banana** : les effets laissés dans une voie cachée (4, 5 ou USB) par une scène faite sous Potato y restent chargés ; le menu du rack détaillé y
  mène encore. Un solo posé sur une voie interne tait les voies de Voicemeeter dans l'insert,
  sans toucher à leurs boutons ; sa fenêtre ne le montre donc pas. À l'inverse, un solo posé dans
  Voicemeeter tait bien les voies internes.
- Les entrées virtuelles ont 8 canaux : les effets traitent les deux premiers, les autres passent intacts.
- Fader, mute et solo restent dans Voicemeeter : un mute coupe donc aussi la queue de réverbération
  placée en insert, mais pas celle des bus FX.
- L'état de la licence n'est pas exposé (voir ARCHITECTURE.md).

## Correction du casque

- Elle vaut pour un modèle, pas pour votre exemplaire ni vos oreilles : c'est un point de départ.
- Le préampli du profil baisse le volume, souvent de 5 à 8 dB, pour ne jamais saturer.
- Les corrections différentes à gauche et à droite et les fichiers `GraphicEQ` sont refusés, avec une explication.
- Elle passe par l'insert de sortie de Voicemeeter : si une autre application le tient, elle ne s'entend pas.
- La recherche demande Internet la première fois. Sous Linux, elle demande aussi libcurl ; sans elle, reste l'import.

## Studio : ce qu'il ne fait pas

- **Ni MIDI, ni instruments virtuels, ni partition** : c'est un studio audio, pas un Cubase complet.
- **Changer le tempo du projet ne change pas la vitesse des clips** : seule la grille bouge.
- **Les VST sont ceux des voies de la console**, pas des pistes. L'export mélange les pistes avec leur
  volume, panoramique, égaliseur et automation, **sans** les effets de la console. Pour les garder,
  enregistrez L MIX R sur une piste.
- **Deux clips qui se chevauchent s'additionnent** ; « Fondu croisé » les raccorde.
- **Prises** : le recalage suit la latence annoncée par le système. Un pilote qui l'annonce mal laisse
  un décalage de quelques millisecondes, à corriger en glissant le clip sans magnétisme (Ctrl).
- **Métronome** : il passe par le retour USB, donc aussi dans les sorties cochées sur cette voie.

## Platines : ce qu'elles ne font pas

- **Le tempo change aussi la hauteur du son**, comme sur un vinyle : pas de « key lock ».
- **Tempo détecté** : fiable sur une musique à rythme régulier. Sinon, le menu BPM le corrige, et la
  correction est retenue. Un morceau dont le tempo varie ne peut pas rester calé.
- **Deux platines**, sans échantillonneur, vidéo, contrôleur MIDI ni service de streaming.
- **Pré-écoute** : il faut une sortie casque distincte, réglée comme bus d'écoute.

## Fichiers audio

- Lus partout : WAV, AIFF, FLAC, Ogg Vorbis et MP3. L'AAC (`.m4a`) et le WMA ne le sont que sous
  Windows, par ses propres décodeurs.
- Chargés entiers en mémoire : environ 23 Mo par minute de stéréo à 48 kHz, 3 Go au plus par fichier.

## Écarts avec la console d'origine

- **Ajouts** : le mixeur en colonnes, MUTE et SOLO par voie, FX 2 à 4, inserts, matrice A1–B3. Seuls
  MUTE, SOLO et INS apparaissent dans la vue « Console fidèle ».
- **GAIN** : −10 à +34 dB, la course « ligne ». La préamplification micro reste celle de la carte son.
- **+48 V** : simple témoin. Aucune interface logicielle standard ne commande l'alimentation fantôme.
- **À confirmer** sur la console ou son manuel complet : valeur du PAD, seuils des LED, ordre des 16
  effets, largeur de la bande MID, teintes exactes. Tout est dans `ConsoleSpec.h` et `Theme.h`.
- Les algorithmes des 16 effets sont originaux : même famille que ceux de la console, pas une copie de son DSP.
