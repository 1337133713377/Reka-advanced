add_executable(reka_advanced_unit_tests
    unit/main.cpp
    unit/ConsoleControllerTests.cpp
    unit/ConsoleEngineTests.cpp
    unit/DjTests.cpp
    unit/DspTests.cpp
    unit/EqTests.cpp
    unit/FakeVoicemeeter.cpp
    unit/LibraryTests.cpp
    unit/MediaTests.cpp
    unit/NowPlayingTests.cpp
    unit/RackTests.cpp
    unit/RekaFileTests.cpp
    unit/RouterMixEngineTests.cpp
    unit/ScanTests.cpp
    unit/SceneTests.cpp
    unit/StudioTests.cpp
    unit/UpdateTests.cpp
    unit/VoicemeeterBackendTests.cpp
    unit/WallpaperTests.cpp)
target_link_libraries(reka_advanced_unit_tests PRIVATE reka_advanced_core doctest::doctest nlohmann_json::nlohmann_json)
target_include_directories(reka_advanced_unit_tests PRIVATE unit)
target_compile_definitions(reka_advanced_unit_tests PRIVATE "C1202_INTRO=\"${PROJECT_SOURCE_DIR}/assets/intro.mpg\"")
reka_advanced_enable_warnings(reka_advanced_unit_tests)

# Une entrée CTest par suite : elles s'exécutent en parallèle et un échec se localise d'un coup d'œil.
foreach(suite IN ITEMS scene reka scan library dsp eq rack mix engine voicemeeter controller media nowplaying dj studio update wallpaper)
    add_test(NAME unit.${suite} COMMAND reka_advanced_unit_tests --test-suite=${suite} --no-skipped-summary)
    set_tests_properties(unit.${suite} PROPERTIES TIMEOUT 60)
endforeach()

# Musique en cours, lue à travers le vrai système : bus de session sous Linux, contrôles média sous Windows.
if(WIN32)
    add_executable(reka_advanced_nowplaying_tests integration/WindowsMediaTests.cpp)
    target_link_libraries(reka_advanced_nowplaying_tests PRIVATE ole32 oleaut32 runtimeobject user32)
    target_compile_definitions(reka_advanced_nowplaying_tests PRIVATE REKA_ADVANCED_TEST_COVER="${PROJECT_SOURCE_DIR}/assets/logo-512.png")
    add_test(NAME integration.NowPlaying COMMAND reka_advanced_nowplaying_tests)
else()
    add_executable(reka_advanced_nowplaying_tests integration/MprisTests.cpp)
    find_program(DBUS_RUN_SESSION dbus-run-session)
    if(DBUS_RUN_SESSION)
        add_test(NAME integration.NowPlaying COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:reka_advanced_nowplaying_tests>)
    endif()
endif()
target_link_libraries(reka_advanced_nowplaying_tests PRIVATE reka_advanced_core doctest::doctest)
target_include_directories(reka_advanced_nowplaying_tests PRIVATE unit)
reka_advanced_enable_warnings(reka_advanced_nowplaying_tests)
if(TEST integration.NowPlaying)
    set_tests_properties(integration.NowPlaying PROPERTIES TIMEOUT 60)
endif()

# Numérotation des versions publiées.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME packaging.version COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/packaging/version_tests.py")
endif()

# Tests sur de vrais serveurs audio. Chaque test démarre les siens, isolés de la session courante.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND PipeWire_FOUND)
    add_executable(reka_advanced_linux_audio_tests integration/LinuxAudioTests.cpp)
    target_link_libraries(reka_advanced_linux_audio_tests PRIVATE reka_advanced_core doctest::doctest)
    target_include_directories(reka_advanced_linux_audio_tests PRIVATE unit)
    reka_advanced_enable_warnings(reka_advanced_linux_audio_tests)

    find_program(DBUS_RUN_SESSION dbus-run-session)
    if(DBUS_RUN_SESSION)
        foreach(server IN ITEMS PipeWire JACK)
            add_test(NAME integration.${server} COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:reka_advanced_linux_audio_tests> "--test-case=${server}*")
            set_tests_properties(integration.${server} PROPERTIES TIMEOUT 90)
        endforeach()
    endif()
endif()

# Hébergement VST2 et VST3, avec de vrais plugins et deux plugins défaillants compilés ici.
if(REKA_ADVANCED_BUILD_APP)
    juce_add_plugin(RekaAdvancedTestPlugin
        FORMATS VST3
        PRODUCT_NAME "Console Test"
        COMPANY_NAME "REKA Advanced"
        BUNDLE_ID fr.reka.advanced.testplugin
        PLUGIN_MANUFACTURER_CODE C120
        PLUGIN_CODE Tst1)
    target_sources(RekaAdvancedTestPlugin PRIVATE plugins/TestPlugin.cpp)
    target_compile_definitions(RekaAdvancedTestPlugin PUBLIC JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(RekaAdvancedTestPlugin PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)

    if(WIN32)
        set(vst3_arch x86_64-win)
        set(vst3_suffix .vst3)
    else()
        set(vst3_arch ${CMAKE_SYSTEM_PROCESSOR}-linux)
        set(vst3_suffix .so)
    endif()
    foreach(kind IN ITEMS Crashing Hanging)
        add_library(RekaAdvanced${kind}Plugin MODULE plugins/BrokenPlugin.cpp)
        target_compile_definitions(RekaAdvanced${kind}Plugin PRIVATE C1202_HANG=$<STREQUAL:${kind},Hanging>)
        set_target_properties(RekaAdvanced${kind}Plugin PROPERTIES
            PREFIX "" OUTPUT_NAME ${kind} SUFFIX ${vst3_suffix}
            LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}/broken/${kind}.vst3/Contents/${vst3_arch}>")
    endforeach()

    foreach(kind IN ITEMS Gain Bloc)
        add_library(RekaAdvancedTestVst2${kind} MODULE plugins/TestPluginVst2.cpp)
        target_include_directories(RekaAdvancedTestVst2${kind} PRIVATE "${PROJECT_SOURCE_DIR}/src/host/vst2")
        target_compile_definitions(RekaAdvancedTestVst2${kind} PRIVATE C1202_CHUNK=$<STREQUAL:${kind},Bloc>)
        set_target_properties(RekaAdvancedTestVst2${kind} PROPERTIES PREFIX "" OUTPUT_NAME "Ancien ${kind}"
            LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}/vst2>")
        reka_advanced_enable_warnings(RekaAdvancedTestVst2${kind})
    endforeach()

    add_executable(reka_advanced_host_tests
        integration/AudioFileTests.cpp
        integration/ChainTests.cpp
        integration/PluginHostTests.cpp
        integration/ScannerTests.cpp
        integration/UpdaterTests.cpp
        integration/WebFetcherTests.cpp)
    target_link_libraries(reka_advanced_host_tests PRIVATE reka_advanced_host doctest::doctest)
    target_compile_definitions(reka_advanced_host_tests PRIVATE "C1202_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/data\"")
    reka_advanced_enable_warnings(reka_advanced_host_tests)
    add_dependencies(reka_advanced_host_tests RekaAdvancedTestPlugin_VST3 RekaAdvancedCrashingPlugin RekaAdvancedHangingPlugin RekaAdvancedTestVst2Gain RekaAdvancedTestVst2Bloc)
    target_compile_definitions(reka_advanced_host_tests PRIVATE
        "C1202_TEST_PLUGIN=\"$<TARGET_FILE_DIR:RekaAdvancedTestPlugin_VST3>/../..\""
        "C1202_TEST_VST2_GAIN=\"$<TARGET_FILE:RekaAdvancedTestVst2Gain>\""
        "C1202_TEST_VST2_BLOC=\"$<TARGET_FILE:RekaAdvancedTestVst2Bloc>\""
        "C1202_CRASHING_PLUGIN=\"${CMAKE_CURRENT_BINARY_DIR}/broken/Crashing.vst3\""
        "C1202_HANGING_PLUGIN=\"${CMAKE_CURRENT_BINARY_DIR}/broken/Hanging.vst3\"")
    target_include_directories(reka_advanced_host_tests PRIVATE unit)
    add_test(NAME integration.PluginHost COMMAND reka_advanced_host_tests "--test-suite-exclude=scanner,chains")
    add_test(NAME integration.Scanner COMMAND reka_advanced_host_tests --test-suite=scanner)
    add_test(NAME integration.Chains COMMAND reka_advanced_host_tests --test-suite=chains)
    set_tests_properties(integration.PluginHost integration.Scanner integration.Chains PROPERTIES TIMEOUT 120)
endif()
