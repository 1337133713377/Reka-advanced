# Architecture

## Vue d'ensemble

```
┌──────────────────────────── UI JUCE (src/ui) ────────────────────────────┐
│ MainView : MixerView · ConsoleSurface · StudioView · DjView · SideMixer  │
└───────────────┬──────────────────────────────────────────┬───────────────┘
                │ edit() / pump() ~30 Hz                   │ fenêtres natives
┌───────────────▼───────────────┐            ┌─────────────▼───────────────┐
│ ConsoleController (src/control)│◄──────────►│ PluginHost (src/host)       │
│ état, scènes, synchronisation  │ IPluginLoader │ catalogue, analyse isolée │
└───────┬───────────────┬────────┘            └─────────────────────────────┘
        │ réglages      │ réglages, niveaux
┌───────▼────────┐  ┌───▼──────────────────── IAudioRouterBackend ─────────┐
│ ConsoleEngine  │◄─┤ VoicemeeterBackend │ PipeWireJackBackend │ Simulated  │
│ DSP + racks    │  │ (Windows)          │ (Linux)             │ (tests)    │
└────────────────┘  └──────────────────────────────────────────────────────┘
      ▲  processStrips() / processBuses(), thread audio du moteur
```

Une seule règle de dépendance : `src/core`, `src/routing` et `src/control` ignorent JUCE. Ils se
compilent et se testent seuls, et l'UI ne connaît ni Voicemeeter ni PipeWire.

## Trajet du signal

Voicemeeter impose l'endroit où une application peut intervenir : avant chaque strip, puis avant
chaque bus. Le moteur Linux reprend exactement les deux mêmes points. Tout le reste du code est donc
identique sur les deux systèmes.

```
entrée du strip
  │  processStrips()
  ├─ GAIN, PAD, coupe-bas, égaliseur ─ insert PRÉ ─ PAN ─ insert POST* ─┐
  │                      └─ départs AUX, FX 1-4, PFL                    │
  ▼                                                                     ▼
fader, mute, solo, matrice A1..B3   ← Voicemeeter, ou RouterMixEngine sous Linux
  │  processBuses()
  ├─ + retours FX, + AUX, PFL à la place de l'écoute, insert MASTER
  ├─ captation par le studio et les platines
  ├─ correction du casque (sorties A)
  ▼
gain et mute du bus → carte son (A1..A5) ou micro virtuel (B1..B3)
```

\* Le fader est appliqué par le moteur, après nous. Pour l'insert post-fader, on multiplie par le
gain du fader avant le plugin et on divise après : le plugin voit le bon niveau, la sortie est
exacte, et un fader au plancher donne du silence sans division par zéro.

**Deux cœurs audio**, au choix dans « Retour de la voix et délais » (`ConsoleEngine::setPluginsProtected`). Au départ, **celui de REKA** : chaque plugin
est calculé dans le bloc que Voicemeeter vient de donner. Rien n'est retenu ni limité à la sortie, la latence d'un plugin ne retarde que sa voie, et la
priorité du thread de Voicemeeter reste la sienne. Une voie au neutre et en stéréo rend le son de REKA à l'échantillon près (vérifié par `unit.engine`).
La suite décrit l'autre, où les plugins calculent à part.

**Deux hôtes de plugins** sous Windows. Avec le cœur de REKA, un plugin est tenu par **l'hôte de REKA** (`src/host/reka`, repris de `reka-host`) :
`NativeEffect` le met dans un slot et lui donne une fenêtre Windows, gardée devant la console. **JUCE** (`HostedPlugin`) prend ceux dont il ne veut pas
(sans fenêtre, réglages refusés), tous les plugins avec l'autre cœur, et tous sous Linux. Le choix se fait au chargement. La scène garde toujours les
réglages au format de JUCE : `PluginState` traduit dans les deux sens, et un plugin passe d'un hôte ou d'un système à l'autre sans rien perdre.

La console et ses effets internes sont calculés dans le bloc en cours. Un rack qui contient un plugin ajoute sa marge contre les
craquements à la latence propre de ses plugins. Le tout est compensé (voir [Racks et latence](#racks-et-latence)).

Tout au bout, `PeakGuard` empêche un bus de dépasser le maximum, en tenant compte de son fader : au-delà, la carte son couperait le haut des
ondes, et ça craquerait. Il retient le son 1,5 ms pour voir venir les pointes et baisser en douceur ; sous le maximum, il ne touche à rien.
Avant lui, et avec les deux cœurs, `ConsoleController::keepOutputsClean` baisse une fois pour toutes le fader d'un bus qui dépasse le maximum. Rien n'est
calculé sur le son : c'est le fader de la sortie qui bouge.
À l'entrée des voies et des bus, une valeur impossible (NaN, infini) reçue d'un pilote est remplacée par du silence : elle resterait à jamais
dans la mémoire des filtres.

## Studio et platines : les invités de la console

`StudioEngine` et `DjEngine` sont des `IConsoleGuest`. À chaque bloc, le moteur les appelle avant ses
propres calculs et ils ajoutent leur son **à l'entrée des voies**, juste avant le GAIN :

```
StudioEngine ─┐                       ┌─ voie choisie (GAIN, EQ, VST, fader, sorties)
              ├─ IConsoleGuest::render ┤
DjEngine ─────┘                       └─ casque : platines en pré-écoute, dans le bus d'écoute
```

Tout le reste de la console s'applique donc sans code en plus : VST, départs, fader, mute, COUPER TOUT.
Par défaut, les platines arrivent dans la voie 9/10 et les pistes du studio dans le retour USB.

| Partie | Rôle | Thread |
|---|---|---|
| `StudioProject` | pistes, clips, automation : de simples valeurs. Annuler remet une copie | messages |
| `StudioController` | édition, annulation, transport, prises, imports, export | messages |
| `StudioEngine` | lecture des clips, fondus, automation, métronome, capture des prises | audio |
| `DjController` | platines, tempo, synchro, boucles, repères, bibliothèque | messages |
| `DjEngine` | lecture à vitesse variable, scratch, égaliseur, filtre, effet, crossfader | audio |
| `MediaPool` | décodage et analyse (forme d'onde, tempo, niveau), une seule fois par fichier | son propre thread |
| `DiskRecorder` | écriture des WAV par une file sans verrou | son propre thread |

- **Les fichiers sont lus en entier en mémoire** : l'audio ne touche jamais au disque, et le scratch ou
  un saut de boucle sont immédiats.
- **Vitesse variable** : sinus cardinal fenêtré sur 16 points (`SincReader`). À vitesse d'origine et
  fréquence égale, les échantillons sortent intacts.
- **Prises** : elles sont recalées de la latence annoncée par le moteur et les effets, et le WAV reste
  lisible même après un arrêt brutal.
- **COUPER TOUT** (`ConsoleController::setPanic`) coupe les huit bus et retient leur état. La lecture
  et l'enregistrement continuent ; un second appui remet chaque sortie comme avant.

## Threads

| Thread | Rôle | Interdits |
|---|---|---|
| Messages (UI) | état, plugins, `pump()` | attendre l'audio |
| Audio (Voicemeeter, PipeWire ou JACK) | `ConsoleEngine`, `RouterMixEngine` | verrou, allocation, appel système (sauf la demande de priorité, au premier bloc) |
| Rack (un par rack qui contient un plugin) | les plugins, avec de l'avance sur l'audio | retenir le thread audio |
| Moteur de routage | connexion, reconnexion, `IsParametersDirty` | toucher à l'UI |
| Analyse | conduit le parcours du disque, lit les chaînes, lance un processus par plugin | charger un plugin lui-même, toucher à l'UI |
| Parcours du disque (4 à 16) | lisent les dossiers, à basse priorité | attendre l'UI |
| Lecteur de musique | interroge le système, lit les pochettes, envoie les commandes | toucher à l'UI |

Entre UI et audio, deux mécanismes sans verrou :

- `TripleBuffer<T>` pour les réglages : l'audio lit toujours la version la plus récente ;
- `RealtimeSwap<T>` pour la structure des racks : la nouvelle chaîne est construite et préparée à
  part, puis échangée. L'ancienne est détruite sur le thread de messages.

**Le son passe avant tout le reste** (`core/util/Priority`). Voicemeeter attend notre réponse à chaque bloc : un retard s'entend. Le
thread audio prend donc la priorité « Pro Audio » de Windows. Le programme refuse aussi d'être ralenti quand sa fenêtre est réduite ou
cachée : comme c'est Voicemeeter qui joue, Windows croit la console silencieuse
([documentation](https://learn.microsoft.com/windows/win32/procthread/quality-of-service)). Les processus d'analyse des plugins, eux,
cèdent la place. Sous Linux, PipeWire et JACK donnent eux-mêmes la priorité temps réel. Les threads des racks passent juste derrière celui de
l'audio.

Pour la même raison, pendant que le son joue :

- la liste des cartes n'est relue que si une carte change ou si on la regarde, car elle interroge tous les pilotes ;
- la sauvegarde de chaque minute ne demande leur état qu'aux plugins qui ont changé (`IRackEffect::stateMayHaveChanged`). Enregistrer une
  scène ou fermer la console relit tout.

Quand la fréquence ou la taille de bloc change, l'audio passe sans effet jusqu'à ce que
`ConsoleEngine::service()` ait tout préparé sur le thread de messages.

## `IAudioRouterBackend`

| | `VoicemeeterBackend` | `PipeWireJackBackend` |
|---|---|---|
| Qui mixe | Voicemeeter Banana ou Potato | `RouterMixEngine`, dans notre nœud |
| Interface | API Remote officielle (`VoicemeeterRemote64.dll`) | libpipewire, sinon libjack |
| Périphériques virtuels | ceux de Voicemeeter | 3 sorties et 3 micros créés à la volée |
| Fait foi à la connexion | Voicemeeter (la console s'aligne) | la console |
| Délais et tampons (`EngineTiming`) | lus et réglés par l'API | aucun délai ; tampon fixé par le serveur |
| Reconnexion | automatique, `Login` unique par processus | automatique, graphe entièrement recréé |

La correspondance est la même partout :

| Console | Strip | Sous Potato | Sous Banana | Sous PipeWire |
|---|---|---|---|---|
| Voies 1 à 3 | 1 à 3 | Hardware Input 1-3 | idem | entrées choisies dans Réglages |
| Voies 4 et 5 | 4 et 5 | Hardware Input 4-5 | **interne** | idem |
| Voie 6 | aucun | à affecter (clic sur le nom de la voie) | idem | idem |
| Voie 7/8 | 6 | Voicemeeter Input (VAIO) | idem | « REKA Advanced - Entrée virtuelle (VAIO) » |
| Voie 9/10 | 7 | Voicemeeter AUX Input | idem | « REKA Advanced - Entrée AUX » |
| Retour USB / 2-TRACK | 8 | VAIO3 | **interne** | « REKA Advanced - Entrée VAIO3 / USB » |
| Bus | 1 à 8 | A1–A5, B1–B3 | A1–A3, B1, B2 | A1–A5, B1–B3 |

**Interne** : Banana n'a pas cette entrée. La colonne est cachée (`ShownColumns`), mais les platines et le studio peuvent y jouer (voir plus bas),
et elle revient tant que l'un d'eux le fait.

L MIX R = A1, PHONES/CTRL ROOM = A2, AUX SEND = A3, USB OUT = B1. Ces rôles se changent dans le
mixeur, en cliquant sur le nom d'un bus.

### Voicemeeter Banana et Potato

- `Login` au démarrage, `Logout` à la fermeture, une fois chacun.
- `VBVMR_GetVoicemeeterType` donne l'édition : 2 (Banana) ou 3 (Potato). Standard est refusé, faute de
  voies. `VoicemeeterLayout` dit où tombent, dans chacune, les voies, les bus et les canaux audio.
- **Ce que Banana n'a pas** : la console garde ses huit voies et ses huit bus. Les voies internes sont
  mélangées ici (`StripFader`), dans l'insert de sortie, avec leur fader, leur mute, leur solo et leurs
  routes. Ces réglages appartiennent à la console et ne sont jamais envoyés à Voicemeeter. Les bus absents
  sont grisés et ne mènent nulle part. `RouterStatus::layout` l'annonce au reste de l'application.
- **Délais** : `Option.delay` (délai de chaque sortie A), délai caché dans l'égaliseur des bus,
  `Option.buffer.*`, `Option.mode.exclusif` et `Option.mode.swift`, relus deux fois par seconde. Un tampon
  changé est suivi d'un seul `Command.Restart` ; un délai se change sans couper le son.
- **Cartes et pilotes** (`EngineDevices`) : l'API donne le nom de la carte de chaque entrée et sortie, pas son
  pilote. Il est déduit de la liste des périphériques (les noms MME sont coupés à 31 caractères), de ce que la
  console a choisi elle-même et, pour A1, de la taille des blocs. Dans le doute, il reste inconnu.
- **Retour de la voix** (`ConsoleController::voiceDelay`) : délai de la sortie, tampon du micro le plus lent,
  tampon de la sortie et latence des effets.
- Les réglages sont lus et écrits par l'API. Une valeur que l'utilisateur vient de changer n'est pas
  écrasée par une lecture en retard : le fader ne « rebondit » pas.
- L'audio passe par les inserts officiels (`VBVMR_AudioCallbackRegister`, entrées et sorties). Une
  seule application peut les tenir : si elle est déjà là, l'assistant la nomme.
- L'API ne dit pas si Voicemeeter est enregistré. L'application l'indique et ne cherche pas à le
  deviner. **Aucun code ne touche à la licence, au délai d'activation ou au donationware.**

### PipeWire et JACK

- Un seul nœud (`pw_filter`) porte les 16 entrées et 16 sorties : un seul cycle de traitement.
- Les entrées et micros virtuels n'existent que pendant l'exécution : rien n'est écrit dans la
  configuration du système.
- Les liaisons sont recréées quand un périphérique apparaît ou disparaît. Un appareil choisi puis
  débranché est repris à son retour.
- Au démarrage sans serveur, l'application demande à systemd de lancer `pipewire`, `pipewire-pulse`
  et `wireplumber`.
- JACK seul fonctionne, mais sans entrées virtuelles visibles par les applications de bureau.

## Correction du casque

`HeadphoneLibrary` garde la liste d'AutoEq (8 800 mesures) une semaine sur le disque, et s'en sert plus
longtemps sans réseau. Elle travaille sur son propre thread ; `WebFetcher` télécharge, avec WinINet sous
Windows et libcurl sous Linux. `parseEqText` lit un profil, au plus 32 filtres, et refuse ce qu'il ne saurait pas
rendre fidèlement. `ParametricEq` l'applique en double précision, sans latence, avec un fondu de 20 ms à chaque
changement.

Le profil dépend du casque branché : il est dans les réglages de la machine (`AppSettings`), pas dans la scène.

## Racks et latence

Un rack est une suite d'étages en série. Un étage peut contenir plusieurs slots en parallèle, dont
la moyenne est prise. Chaque slot a son bypass, son dry/wet, sa mesure de CPU et sa protection :

- sortie non finie (NaN, infini) → slot isolé, signal d'origine conservé ;
- dépassement de CPU pendant une seconde → slot coupé.

Il y a un rack partout où passe du son (`RackId`) : avant et après le fader des huit voies, sur le
retour USB, sur les quatre bus d'effets et sur le master. Chaque bus d'effets a ses propres sorties
A1–B3. `ConsoleController::transferSlot` déplace un effet d'un rack à l'autre sans le recharger : le
plugin garde ses réglages, sa fenêtre et sa mémoire.

La compensation de latence (PDC) aligne, dans cet ordre : dry et wet d'un slot, branches parallèles
d'un étage, voies et retour USB entre eux, puis signal direct et retours d'effets. Elle se désactive dans Réglages.

**Aucun geste ne claque.** Une chaîne modifiée prend la place de l'ancienne au creux d'un fondu de 5 ms de chaque côté. Quand un effet
change le retard à compenser, les autres voies glissent vers leur nouveau retard en 11 ms (`DelayLine`). Pendant le fondu, l'alignement
suit la chaîne qui joue vraiment (`Rack::liveLatency`), pas celle qui arrive.

**Un plugin en retard ne retient pas le son** (`RackWorker`), sauf avec le cœur de REKA. Un plugin peut s'arrêter quelques millisecondes à tout moment : calcul lourd,
disque, verrou tenu par sa fenêtre. Il ne tourne donc pas dans le moteur audio.

- Le moteur dépose un bloc et reprend celui que le rack a rendu pour `Rack::marginSamples()` plus tôt : au départ 21 ms, et 10,7 ms de plus que le bloc au
  moins.
- Cette avance est la même pour tous les racks (`EffectLead`), et **elle ne bouge pas pendant que le son joue** : l'allonger déplace toutes les voies
  dans le temps, et cela s'entend. Elle ne s'allonge que pendant les deux premières secondes, après une seconde de silence, ou d'un seul coup au
  troisième retard en dix secondes.
- Certaines cartes livrent plusieurs blocs d'un coup, puis plus rien. Le plugin n'a alors pas le temps de calculer entre deux, même s'il est léger : le
  moteur attend un résultat presque prêt, un quart du bloc au plus et une fois par retard (`Rack::awaitResult`). `PaceWatch::burst` mesure ces paquets,
  pour l'avance à demander.
- S'il n'est pas prêt, `GapFiller` prolonge ce que le rack jouait, en le répétant sur la même phase de l'onde. Le signal d'origine n'a ni le timbre ni
  le niveau de l'effet : y passer un instant s'entendrait comme un clic. Il ne prend la place, en fondu, qu'après 45 ms.
  Sur un bus d'effets, le retour se tait.
- Un second retard dans les dix minutes fait demander plus d'avance : ce qui a manqué et 10 ms, jusqu'à 4 096 échantillons. Ce qui est demandé, 2 048
  échantillons au plus, est retenu dans `settings.json` (`effectMargin`) et sert dès le départ de la session suivante. Après dix minutes sans
  retard, ce qui n'a jamais servi en est retiré. Si les retards continuent malgré la plus longue marge, l'effet le plus lourd est coupé.
- Un plugin qui se reconfigure est attendu ; s'il ne rend rien, le signal d'origine, aligné, prend sa place sans claquer.
- Si les effets d'un rack prennent ensemble plus que la durée du bloc pendant une seconde, le plus lourd est coupé.
- Autre gain : les racks se partagent les cœurs du processeur au lieu de se suivre sur un seul.

**La sauvegarde automatique ne dérange pas les plugins.** Certains cessent de calculer pendant qu'on lit leur état. Elle ne le demande donc qu'à ceux
dont on vient de fermer la fenêtre.

**Le journal du son** (`SoundLog`) date chaque accident : plugin en retard et lequel, décrochage, avance ou blocs qui changent, effet coupé, état d'un
plugin long à lire. `ClickWatch` y ajoute les craquements nés dans un effet : une cassure de l'onde à sa sortie, absente de son entrée au même instant.
**COPIER LE RAPPORT** le met dans le presse-papiers ; rien n'est envoyé.

**Les tampons s'allongent tout seuls** (`ConsoleController::watchSound`). Quand le son décroche plusieurs fois, la console fait ce que fait **LE SON
CRAQUE ?** : 512 échantillons, puis 1 024. Un réglage que Voicemeeter refuse n'est pas redemandé, car chaque essai coupe le son. Un pilote ASIO qui ne rend plus de son dix secondes après retrouve son réglage. Avec le cœur de REKA,
elle le propose seulement.

## Hébergement VST

1. **Analyse** : l'application se relance avec `--scan-plugin` pour chaque fichier nouveau ou modifié, un à quatre à la fois.
   Un plugin qui plante ou ne répond pas en 30 s est mis en liste noire, avec sa raison. Le [parcours du disque](#analyse-du-disque) dit quels fichiers ouvrir.
2. **Cache** : `plugins.xml` garde les métadonnées ; un fichier inchangé n'est jamais rouvert. Une scène
   ouverte avant la fin de l'analyse reçoit ensuite les plugins qui lui manquaient, et eux seuls
   (`ConsoleController::loadMissingPlugins`).
3. **Chargement** : un témoin est écrit sur disque avant, effacé après. S'il est encore là au
   démarrage suivant, le plugin est bloqué.
4. **Reprise** : après un arrêt brutal, la session revient sans ses plugins et propose de les recharger.

Un plugin chargé partage la mémoire de l'application : s'il plante en cours de traitement, il
l'emporte. L'isoler demanderait un processus par plugin, avec au moins un bloc de latence en plus.

## Analyse du disque

```
ScanPanel ─ scan (dossiers, tout le PC) ─► PluginScanner (son thread)
                                             │ 1. DiskWalker : 4 à 16 threads, trouve .vst3, .dll/.so, .reka, .rekafx, .rpp
                                             │ 2. ChainCatalog::read : ouvre les chaînes nouvelles ou modifiées
                                             │ 3. --scan-plugin : un processus par plugin nouveau ou modifié
   Progress (copie, ~15 fois par seconde) ◄──┤
   PluginCatalog, ChainCatalog ◄─────────────┘ par paquets, sur le thread de messages
        └─► LibraryIndex ─► LibraryPanel
```

- **`ScanFilter`** : ce que l'on cherche et les dossiers écartés, d'après le nom ou la place, sans rien ouvrir.
- **`DiskWalker`** : chaque thread a sa pile de dossiers et n'en cède que si un autre n'a plus rien. Un dossier interdit, un lien
  brisé, une boucle de liens ou un nom illisible est compté et passé. Un `.dll` n'est un VST2 que si son en-tête le
  dit (`PluginBinary`, quelques lectures, sans le charger) ; les autres sont retenus dans `analyse.cache` pour ne plus être rouverts.
- **`Shortcut`** : suit les raccourcis Windows (`.lnk`) vers un plugin ou un dossier.
- **Incrémental** : chemin et date inchangés, le fichier n'est pas rouvert. Un plugin effacé, ou dont le
  disque est débranché, quitte le catalogue et y revient à l'analyse qui le retrouve.
- **Annuler** : un `std::stop_token`, consulté entre deux dossiers et au milieu des plus gros. Ce qui est trouvé est gardé.
- **`LibraryIndex`** : la recherche porte sur un texte déjà replié (minuscules, sans accents), donc instantanée sur des milliers d'éléments.

## Chaînes d'effets de REKA

Un `.reka` et un `.rekafx` sont des archives zip. `RekaArchive` les ouvre, `reka::read` (`RekaFile`) lit leur contenu sans JUCE, avec les
mêmes limites de taille que REKA : rien n'est cru sur parole. `ReaperProject` lit les chaînes enregistrées dans un projet REAPER.

Un `.rpp` ouvert directement suit le même chemin : `reka::readProject` en fait un document d'une chaîne par piste, avec les seuls VST, et `ChainPanel`
les répartit. Un effet envoyé sur une autre voie devient une chaîne à lui seul.

`ChainImporter` retrouve chaque plugin sur cet ordinateur (identifiant, puis nom de fichier, puis nom et éditeur) et convertit ses réglages au
format de JUCE. `loadChains` remplit les racks et rend leur contenu d'avant, dont se sert le bouton Annuler.

**Une scène** est la même archive, avec `manifest.json` (`"app": "REKA Advanced"`, `"type": "scene"`) et `scene.json`. `loadSceneFile` lit aussi les
anciennes scènes `.json`. Le fichier est écrit à côté, puis mis en place d'un coup : un disque plein ne détruit pas la scène d'avant.

## Lecteur de musique

`NowPlaying` a son propre thread : il interroge le système chaque seconde, et 250 ms après une commande. L'UI ne lit que le dernier état, sans jamais
attendre une application. Il dort quand le mixeur n'est pas affiché ou que le lecteur est caché.

| Système | Source |
|---|---|
| Windows | contrôles média du système (`GlobalSystemMediaTransportControlsSessionManager`) |
| Linux | lecteurs [MPRIS](https://specifications.freedesktop.org/mpris-spec/latest/) par D-Bus. `libdbus-1` est chargée à l'exécution : sans elle, le lecteur reste vide |

Une pochette ne dépasse pas 4 Mo. `DemoPlayer` fournit trois morceaux inventés à `--demo`.

## Thèmes

`ThemeCatalog` associe à chaque `ThemeRole` une couleur par thème. L'UI n'emploie que des `colour::Role`, qui donnent la couleur du thème en
cours au moment de dessiner : changer de thème, c'est changer de palette et tout redessiner. Les composants de JUCE, qui gardent leurs
couleurs, les reçoivent par `setThemeColour` et sont mis à jour par `Theme::apply`, fenêtres cachées comprises. Le choix est dans `settings.json`.

**Couleurs choisies.** `ColourChoices` note une teinte et des couleurs par élément, partout (`mute`) ou dans une colonne (`mute@voie1`).
`resolvePalette` en tire une palette entière pour toute l'application et une par colonne, textes lisibles compris. Une colonne se déclare par
`colour::setPlace` et dessine tout son contenu avec sa palette, entre `enterPlace` et `leavePlace` : aucune commande n'a à le savoir.

**Image de fond.** `Wallpaper` réduit, floute et teinte l'image, sans rien savoir de l'écran ; `Backdrop` le fait sur un thread de basse priorité,
une seule fois par réglage ou par taille de fenêtre, puis n'a plus qu'à recopier le résultat. Le moteur audio n'attend jamais ce thread. Les panneaux
se peignent par `fillBack` et `colour::panel`, qui les rendent un peu transparents quand une image est là.

Ajouter un thème : une valeur dans l'énumération et une colonne dans `ThemeCatalog.cpp`. Ajouter un élément à la page Couleurs : une ligne dans
`ThemeColours.cpp`.

## Fichiers

| Fichier | Contenu | Portable |
|---|---|---|
| scène `*.reka` | tous les réglages, racks et états de plugins ; `*.json` jusqu'à la version 0.0.2, toujours lu | oui |
| `session.json` | dernière scène, enregistrée chaque minute et à la fermeture | oui |
| `settings.json` | périphériques, dossiers à analyser, thème, couleurs choisies, image de fond, avance apprise des plugins, vue affichée, projet ouvert | non |
| projet `*.c1202studio` | pistes, clips, automation. Les sons du même dossier y sont notés en relatif | oui, avec ses sons |
| `studio.json` | projet en cours, enregistré dans les secondes qui suivent une modification | non |
| `platines.json` | réglages des platines ; tempo, repères et CUE de chaque morceau connu | non |
| `plugins.xml` | catalogue et liste noire | non |
| `chaines.xml` | fichiers `.reka`, `.rekafx` et `.rpp` trouvés, avec leurs effets, sans les réglages | non |
| `analyse.cache` | empreintes des bibliothèques qui ne sont pas des plugins | non |
| `.reka`, `.rekafx` de REKA, `.rpp` de REAPER | chaînes d'effets, en lecture seule | oui |

Effacer `plugins.xml`, `chaines.xml` ou `analyse.cache` ne perd rien : ils sont refaits à l'analyse suivante.

Sauf les scènes et les projets, tout est dans `%APPDATA%\RekaAdvanced` ou `~/.config/RekaAdvanced`. Les
prises et les sets enregistrés vont dans `Musique/REKA Advanced`.

L'application s'est appelée « Console 1202 », puis « Mixeur 2027 ». Au premier lancement, elle copie les réglages de
l'ancien dossier, `Mixeur2027` ou `Console1202`, et `Musique/Mixeur 2027` ou `Musique/Console 1202` sert toujours s'il existe déjà. Les formats gardent
leurs identifiants (`console1202.scene`, `console1202.studio`, `.c1202studio`) et le code son espace de noms
`c1202` : les scènes et les projets déjà enregistrés s'ouvrent toujours.

### Portabilité des scènes

Une scène ne contient ni nom de carte son ni chemin obligatoire. Un plugin est retrouvé par son
identifiant VST3, commun aux deux systèmes, puis par son nom et son fabricant. S'il manque, son slot
reste en place avec son état : la scène peut être réenregistrée sans rien perdre.

```json
{
  "format": "console1202.scene",
  "version": 1,
  "name": "Concert",
  "channels": [
    { "name": "Chant", "strip": 1, "gainDb": 6.0, "eq": { "highDb": 2.0, "midDb": 0.0, "lowDb": -3.0 },
      "fxDb": [-12.0, -80.0, -80.0, -80.0], "faderDb": -4.5, "routes": ["A1", "B1"],
      "insertPre": { "bypass": false, "slots": [
        { "type": "plugin", "wet": 1.0, "bypass": false, "parallel": false, "state": "VkMy...",
          "plugin": { "format": "VST3", "uid": "c5d0998b", "name": "...", "manufacturer": "..." } } ] } }
  ]
}
```

La lecture tolère les champs inconnus, absents ou hors plage ; une version plus récente est refusée
avec une explication.

## Ouverture et mises à jour

**La vidéo** (`IntroView`) occupe la fenêtre pendant que la console tourne déjà derrière. `assets/intro.mpg` est en MPEG-1, 1600 × 900,
et son décodeur (`MpegClip`, PL_MPEG) est compilé avec l'application : ni codec à installer, ni différence entre les deux systèmes. Son
horloge est celle de l'ordinateur : en cas de retard, des images sautent, le son ne se décale pas. Le son sort par
`SystemSound`, comme celui de n'importe quel programme, sans passer par la console. Pour changer de vidéo :

```bash
options='-vf scale=1600:900:flags=lanczos+accurate_rnd+full_chroma_int:in_color_matrix=bt709:out_color_matrix=bt601
  -c:v mpeg1video -b:v 5M -maxrate 30M -bufsize 8M -bf 2 -g 48 -mbd rd -trellis 2 -cmp 2 -subcmp 2 -qmin 1'
ffmpeg -i video.mp4 $options -an -pass 1 -f null -
ffmpeg -i video.mp4 $options -pass 2 -c:a mp2 -ar 48000 -b:a 224k -f mpeg assets/intro.mpg
```

**Les mises à jour** (`Updater`) suivent le principe de REKA. La CI donne son numéro à chaque compilation et publie, dans la release
`build-latest`, les programmes et leur description : `version.json` pour Windows, `version-linux.json` pour Linux.

1. Un numéro de compilation en ligne plus grand que le nôtre est une mise à jour. Compilé à la main, le programme a le numéro 0 et ne cherche rien.
   Le numéro de version, celui que l'on voit, augmente aussi à chaque publication : voir [BUILD.md](BUILD.md#numéro-de-version).
2. Le fichier est téléchargé depuis cette même release, puis comparé à la taille et à l'empreinte SHA-256 annoncées.
3. Le programme en cours est renommé `RekaAdvanced.old.exe` (Windows le permet, mais pas de l'écraser), et le nouveau prend sa place. En
   cas d'échec, l'ancien retrouve son nom.
4. La console se ferme normalement, donc en enregistrant tout, et lance le nouveau programme. Celui-ci attend qu'elle ait fini, puis efface l'ancien.

## Arborescence

```
├── CMakeLists.txt            options et bibliothèque du cœur
├── cmake/                    dépendances (JUCE, PipeWire, JSON, doctest), avertissements
├── src/
│   ├── core/
│   │   ├── model/            ConsoleSpec (console réelle), ConsoleState, SceneSerializer, fichiers .reka
│   │   ├── scan/             parcours du disque, dossiers écartés, en-têtes des plugins, raccourcis
│   │   ├── dsp/              ConsoleEngine et ses invités, MultiFx (16 programmes), filtres, correction du casque
│   │   ├── media/            sons en mémoire, analyse du tempo, écriture des WAV, vidéo d'ouverture
│   │   ├── studio/           projet, moteur et export du studio
│   │   ├── dj/               moteur des platines
│   │   ├── rack/             IRackEffect, RackSlot, Rack, RackWorker, GapFiller
│   │   └── util/             loi de fader, échanges sans verrou
│   ├── routing/              IAudioRouterBackend, RouterMixEngine, StripFader, moteur simulé
│   │   ├── voicemeeter/      backend Windows, plan des éditions Banana et Potato
│   │   └── linux/            backend PipeWire / JACK
│   ├── nowplaying/           morceau en cours : Windows, MPRIS sous Linux
│   ├── control/              ConsoleController, StudioController, DjController, réglages, bibliothèque, thèmes, chargement des chaînes, profils de casque, description des mises à jour
│   ├── host/                 catalogues, analyse et chargement VST, import des chaînes, hôte de plugins de REKA (`reka/`), description du VST2, fenêtres, fichiers audio, téléchargement, mises à jour
│   ├── ui/                   composants
│   └── app/                  point d'entrée
├── third_party/              PL_MPEG, le décodeur vidéo
├── packaging/                menu Linux, description des mises à jour
├── LICENSE                   licence, sur le modèle de REKA
├── LICENCES-TIERCES.md       licences des composants utilisés
├── tests/
│   ├── data/                 fichiers .reka, .rekafx et .rpp d'essai
│   ├── unit/                 cœur, contrôleur, faux Voicemeeter
│   ├── integration/          vrais PipeWire et JACK, vrais plugins VST3 et VST2
│   └── plugins/              plugins de test (bon, planteur, figé)
└── docs/
```
