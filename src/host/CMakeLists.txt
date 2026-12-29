# Modules JUCE et hébergement VST, compilés une seule fois pour l'application et pour les tests.
# Le motif « bibliothèque statique + propriétés en INTERFACE » est celui de la documentation CMake de JUCE.
add_library(reka_advanced_host STATIC
    AudioFiles.cpp
    ChainCatalog.cpp
    ChainImport.cpp
    DemoPlayer.cpp
    HostedPlugin.cpp
    PluginCatalog.cpp
    PluginHost.cpp
    PluginScanner.cpp
    PluginState.cpp
    PluginWindows.cpp
    RekaArchive.cpp
    Updater.cpp
    WebFetcher.cpp)

# L'hôte de plugins de REKA. Les interfaces VST3 (licence MIT) et leurs identifiants viennent de JUCE, qui les compile déjà.
if(WIN32)
    target_sources(reka_advanced_host PRIVATE
        reka/NativeEffect.cpp
        reka/Plugin.cpp
        reka/Vst2Plugin.cpp
        reka/Vst3Plugin.cpp)
    set_source_files_properties(reka/NativeEffect.cpp reka/Plugin.cpp reka/Vst2Plugin.cpp reka/Vst3Plugin.cpp
        PROPERTIES COMPILE_DEFINITIONS "$<IF:$<CONFIG:Debug>,DEVELOPMENT=1,RELEASE=1>")
    target_include_directories(reka_advanced_host SYSTEM PRIVATE "${juce_SOURCE_DIR}/modules/juce_audio_processors_headless/format_types/VST3_SDK")
endif()

target_link_libraries(reka_advanced_host
    PUBLIC reka_advanced_core
    PRIVATE
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_cryptography
        juce::juce_gui_basics
        juce::juce_recommended_config_flags)

# Téléchargements : Windows a ce qu'il faut ; sous Linux, JUCE passe par libcurl, chargée à l'exécution.
set(use_curl 0)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_path(CURL_INCLUDE_DIR curl/curl.h)
    if(CURL_INCLUDE_DIR)
        set(use_curl 1)
        target_include_directories(reka_advanced_host SYSTEM PRIVATE "${CURL_INCLUDE_DIR}")
    else()
        message(WARNING "curl/curl.h introuvable : la recherche de casques sera indisponible. Installez libcurl4-openssl-dev (Debian/Ubuntu) ou libcurl-devel (Fedora).")
    endif()
endif()

# Ne sert qu'à compiler juce_core, ici : les programmes JUCE ont déjà leur propre valeur.
target_compile_definitions(reka_advanced_host PRIVATE JUCE_USE_CURL=${use_curl} JUCE_LOAD_CURL_SYMBOLS_LAZILY=1 VST_LOGGING=0)
target_compile_definitions(reka_advanced_host PUBLIC
    JUCE_PLUGINHOST_VST=1
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_MODAL_LOOPS_PERMITTED=1) # sert uniquement aux tests, pour faire tourner la boucle de messages

if(MSVC)
    target_compile_options(reka_advanced_host PRIVATE /utf-8) # les avertissements de JUCE ne sont pas les nôtres
endif()

# JUCE veut les en-têtes VST2 sous ce nom ; les nôtres tiennent lieu du SDK, qui n'est plus distribué (docs/COMPROMIS.md).
target_include_directories(reka_advanced_host SYSTEM PRIVATE vst2)

target_include_directories(reka_advanced_host INTERFACE $<TARGET_PROPERTY:reka_advanced_host,INCLUDE_DIRECTORIES>)
target_compile_definitions(reka_advanced_host INTERFACE $<FILTER:$<TARGET_PROPERTY:reka_advanced_host,COMPILE_DEFINITIONS>,EXCLUDE,JUCE_USE_CURL>)
