juce_add_gui_app(RekaAdvanced
    PRODUCT_NAME "REKA Advanced"
    ICON_BIG   "${PROJECT_SOURCE_DIR}/assets/logo-512.png"
    ICON_SMALL "${PROJECT_SOURCE_DIR}/assets/logo-32.png" # dessin simplifié pour 16 et 32 pixels
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Regrettable et Zerka"
    COMPANY_COPYRIGHT "Regrettable et Zerka"
    DESCRIPTION "REKA Advanced, console de mixage"
    BUNDLE_ID fr.reka.advanced)
set_target_properties(RekaAdvanced PROPERTIES OUTPUT_NAME RekaAdvanced) # nom du fichier sans espace

juce_add_binary_data(reka_advanced_assets NAMESPACE assets HEADER_NAME Assets.h
    SOURCES "${PROJECT_SOURCE_DIR}/assets/reka-mark.png" "${PROJECT_SOURCE_DIR}/assets/logo-512.png" "${PROJECT_SOURCE_DIR}/assets/intro.mpg"
            "${PROJECT_SOURCE_DIR}/LICENSE" "${PROJECT_SOURCE_DIR}/LICENCES-TIERCES.md") # montrés dans À propos

target_sources(RekaAdvanced PRIVATE
    Main.cpp
    ../ui/AboutPanel.cpp
    ../ui/AppearancePanel.cpp
    ../ui/Backdrop.cpp
    ../ui/ChainPanel.cpp
    ../ui/ChannelStrip.cpp
    ../ui/ColoursPanel.cpp
    ../ui/Controls.cpp
    ../ui/DiagnosticPanel.cpp
    ../ui/DjView.cpp
    ../ui/EffectList.cpp
    ../ui/EffectPicker.cpp
    ../ui/EqPanel.cpp
    ../ui/IntroView.cpp
    ../ui/LatencyPanel.cpp
    ../ui/LibraryPanel.cpp
    ../ui/MainView.cpp
    ../ui/MasterSection.cpp
    ../ui/MediaUi.cpp
    ../ui/MixerColumn.cpp
    ../ui/MixerView.cpp
    ../ui/MusicPlayer.cpp
    ../ui/RackView.cpp
    ../ui/ScanPanel.cpp
    ../ui/SettingsPanel.cpp
    ../ui/SideMixer.cpp
    ../ui/StudioTimeline.cpp
    ../ui/StudioTracks.cpp
    ../ui/StudioView.cpp
    ../ui/Theme.cpp
    ../ui/Toasts.cpp
    ../ui/TrackBrowser.cpp
    ../ui/UpdatePanel.cpp)
target_link_libraries(RekaAdvanced PRIVATE reka_advanced_host reka_advanced_assets)
target_compile_definitions(RekaAdvanced PRIVATE REKA_ADVANCED_VERSION="${PROJECT_VERSION}")
set_property(SOURCE Main.cpp APPEND PROPERTY COMPILE_DEFINITIONS REKA_ADVANCED_BUILD=${REKA_ADVANCED_BUILD} REKA_ADVANCED_FEED="${REKA_ADVANCED_FEED}")
reka_advanced_enable_warnings(RekaAdvanced)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(GNUInstallDirs)
    install(TARGETS RekaAdvanced RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT reka-advanced)
    install(FILES ../../packaging/linux/reka-advanced.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT reka-advanced)
    install(FILES ../../assets/logo-512.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
            RENAME reka-advanced.png COMPONENT reka-advanced)
    install(FILES ../../LICENSE ../../LICENCES-TIERCES.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/reka-advanced COMPONENT reka-advanced)
endif()
