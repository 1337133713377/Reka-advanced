// Réglages propres à la machine : ils ne voyagent jamais dans une scène.
#pragma once

#include "ThemeColours.h"
#include "Wallpaper.h"
#include "core/dsp/ParametricEq.h"
#include "routing/RouterTypes.h"

#include <string>
#include <string_view>
#include <vector>

namespace c1202
{
// Ce que montre la fenêtre. Le studio et les platines gardent toujours le mélangeur à leur côté.
enum class MainMode { mixer, console, studio, dj };

struct AppSettings
{
    // Correction du casque branché sur chaque sortie. Nom : « Sennheiser HD 600 (oratory1990) ».
    struct OutputEq { std::string name; EqSettings eq; };

    DeviceAssignments devices;
    std::array<OutputEq, kNumHardwareBuses> outputEq;
    std::vector<std::string> pluginFolders; // en plus des dossiers standard de l'OS
    bool scanWholeComputer = false;         // l'analyse demandée parcourt tous les disques, même si des dossiers sont choisis
    std::string theme = "studio";           // voir ThemeCatalog.h
    ColourChoices colours;                  // par-dessus le thème
    Wallpaper wallpaper;                    // image de fond de la fenêtre
    MainMode mode = MainMode::mixer;
    std::string studioProject; // dernier projet ouvert ou enregistré ; vide : jamais enregistré
    bool rackShown = false;    // panneau « Rack détaillé »
    bool rackDetached = false;
    bool intro = true;         // vidéo d'ouverture
    bool musicPlayer = true;   // lecteur du mixeur, sous le logo
    bool rekaCore = true;      // les VST calculés comme dans REKA ; sinon, à part et avec de l'avance (voir ConsoleController::setSoundProtected)
    bool cleanOutputs = true;  // une sortie qui sature est baissée (voir ConsoleController::setKeepsOutputsClean)
    double effectMargin = 0.0;   // avance apprise pour les plugins, en secondes (voir ConsoleEngine::learnedMargin)
    int skippedBuild = 0;      // mise à jour ignorée : la suivante sera proposée

    std::string toJson() const;
    static AppSettings fromJson (std::string_view); // valeurs par défaut si illisible
};
} // namespace c1202
