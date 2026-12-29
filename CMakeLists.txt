cmake_minimum_required(VERSION 3.24)

# Numéro de départ : à chaque publication, la CI l'augmente toute seule (packaging/version.py).
project(RekaAdvanced VERSION 0.0.2 LANGUAGES C CXX)

if(NOT (WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    message(FATAL_ERROR "REKA Advanced ne prend en charge que Windows et Linux.")
endif()

option(REKA_ADVANCED_BUILD_APP       "Compiler l'application (télécharge JUCE)" ON)
option(REKA_ADVANCED_BUILD_TESTS     "Compiler les tests" ON)
option(REKA_ADVANCED_WARNINGS_AS_ERRORS "Traiter les avertissements de notre code comme des erreurs" OFF)

# Posés par la CI. Un programme compilé à la main garde 0 : il ne se compare pas aux versions en ligne.
set(REKA_ADVANCED_VERSION "" CACHE STRING "Numéro de version donné au programme ; vide : celui de project()")
if(REKA_ADVANCED_VERSION)
    if(NOT REKA_ADVANCED_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
        message(FATAL_ERROR "REKA_ADVANCED_VERSION doit ressembler à 0.0.2, et non à « ${REKA_ADVANCED_VERSION} ».")
    endif()
    set(PROJECT_VERSION ${REKA_ADVANCED_VERSION})
endif()
set(REKA_ADVANCED_BUILD 0 CACHE STRING "Numéro de compilation, pour les mises à jour automatiques")
set(REKA_ADVANCED_FEED "https://github.com/1337133713377/Reka-advanced/releases/download/build-latest/"
    CACHE STRING "Release où chercher les mises à jour, terminée par /")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Windows : le programme s'ouvre sans installer les composants Visual C++.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(cmake/Dependencies.cmake)
include(cmake/Warnings.cmake)

# Décodeur vidéo de l'introduction, en C et sans dépendance.
add_library(pl_mpeg STATIC third_party/pl_mpeg/pl_mpeg.c)
target_include_directories(pl_mpeg SYSTEM PUBLIC third_party/pl_mpeg)
set_target_properties(pl_mpeg PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- Cœur : modèle, DSP, racks, routage. Aucune dépendance à JUCE. ------------------------------
add_library(reka_advanced_core STATIC
    src/core/model/ConsoleState.cpp
    src/core/model/ReaperProject.cpp
    src/core/model/RekaFile.cpp
    src/core/model/SceneSerializer.cpp
    src/core/dsp/ConsoleEngine.cpp
    src/core/dsp/MultiFx.cpp
    src/core/dsp/ParametricEq.cpp
    src/core/dj/DjEngine.cpp
    src/core/media/AudioAnalysis.cpp
    src/core/media/DiskRecorder.cpp
    src/core/media/MpegClip.cpp
    src/core/media/WavWriter.cpp
    src/core/rack/Rack.cpp
    src/core/rack/RackSlot.cpp
    src/core/rack/RackWorker.cpp
    src/core/scan/DiskWalker.cpp
    src/core/scan/PluginBinary.cpp
    src/core/scan/ScanFilter.cpp
    src/core/scan/Shortcut.cpp
    src/core/studio/StudioEngine.cpp
    src/core/studio/StudioExport.cpp
    src/core/studio/StudioProject.cpp
    src/core/util/Priority.cpp
    src/control/AppSettings.cpp
    src/control/ChainLoad.cpp
    src/control/ConsoleController.cpp
    src/control/DjController.cpp
    src/control/HeadphoneLibrary.cpp
    src/control/LibraryIndex.cpp
    src/control/MediaPool.cpp
    src/control/ShownColumns.cpp
    src/control/SoundLog.cpp
    src/control/StudioController.cpp
    src/control/ThemeCatalog.cpp
    src/control/ThemeColours.cpp
    src/control/UpdateInfo.cpp
    src/control/Wallpaper.cpp
    src/nowplaying/NowPlaying.cpp
    src/routing/BackendFactory.cpp
    src/routing/RouterMixEngine.cpp
    src/routing/SimulatedBackend.cpp
    src/routing/SystemSound.cpp
    # Compilé partout : sa logique est testée sous Linux avec un faux Voicemeeter.
    src/routing/voicemeeter/VmrLibraryWindows.cpp
    src/routing/voicemeeter/VoicemeeterBackend.cpp)
target_include_directories(reka_advanced_core PUBLIC src)
target_link_libraries(reka_advanced_core PUBLIC Threads::Threads PRIVATE nlohmann_json::nlohmann_json pl_mpeg)
set_target_properties(reka_advanced_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
reka_advanced_enable_warnings(reka_advanced_core)

if(WIN32)
    target_sources(reka_advanced_core PRIVATE src/nowplaying/WindowsMediaSession.cpp)
    target_link_libraries(reka_advanced_core PRIVATE advapi32 avrt ole32 oleaut32 runtimeobject winmm)
else()
    target_sources(reka_advanced_core PRIVATE
        src/nowplaying/MprisPlayers.cpp
        src/routing/linux/JackGraph.cpp
        src/routing/linux/PipeWireGraph.cpp
        src/routing/linux/PipeWireJackBackend.cpp
        src/routing/linux/PipeWireSound.cpp)
    target_link_libraries(reka_advanced_core PRIVATE ${CMAKE_DL_LIBS})
    if(PipeWire_FOUND)
        target_link_libraries(reka_advanced_core PRIVATE PkgConfig::PipeWire)
        target_compile_definitions(reka_advanced_core PRIVATE C1202_HAVE_PIPEWIRE=1)
    else()
        target_compile_definitions(reka_advanced_core PRIVATE C1202_HAVE_PIPEWIRE=0)
    endif()
endif()

if(REKA_ADVANCED_BUILD_APP)
    add_subdirectory(src/host)
    add_subdirectory(src/app)
endif()

if(REKA_ADVANCED_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
