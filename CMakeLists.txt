cmake_minimum_required(VERSION 3.22)

project(Essenza VERSION 1.1.0 LANGUAGES C CXX)

# Runtime statico: l'eseguibile non dipende dalle DLL di Visual C++
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_subdirectory(libs/tracktion_engine/modules/juce)
add_subdirectory(libs/tracktion_engine/modules)

# I nostri plugin, ognuno nella sua cartella.
add_subdirectory(plugins/spettro)
add_subdirectory(plugins/eq)
add_subdirectory(plugins/riverbero)
add_subdirectory(plugins/compressore)
add_subdirectory(plugins/limiter)
add_subdirectory(plugins/synth)
add_subdirectory(plugins/batteria)
add_subdirectory(plugins/monitor)
add_subdirectory(plugins/campionatore)

juce_add_gui_app(Essenza
    PRODUCT_NAME "Essenza"
    COMPANY_NAME "Fabio"
    BUNDLE_ID "it.fabio.essenza"
    ICON_BIG risorse/icona.png
    ICON_SMALL risorse/icona.png)

juce_generate_juce_header(Essenza)

# Il gufo della filigrana, dentro l'eseguibile: niente file da cercare accanto.
juce_add_binary_data(EssenzaRisorse
    NAMESPACE Risorse
    SOURCES risorse/gufo.png)

target_compile_features(Essenza PRIVATE cxx_std_20)

# Sorgenti in UTF-8 (accenti e simboli nell'interfaccia e nelle descrizioni dei comandi)
target_compile_options(Essenza PRIVATE /utf-8)

target_sources(Essenza PRIVATE
    src/Main.cpp
    src/Finestra.cpp
    src/Sessione.cpp
    src/comandi/Registro.cpp
    src/comandi/Aiuti.cpp
    src/comandi/ComandiBase.cpp
    src/comandi/ComandiClip.cpp
    src/comandi/ComandiMidi.cpp
    src/comandi/ComandiLogMidi.cpp
    src/comandi/ComandiMix.cpp
    src/comandi/ComandiPlugin.cpp
    src/comandi/ComandiRegistrazione.cpp
    src/comandi/ComandiTracce.cpp
    src/comandi/Loudness.cpp
    src/midi/MappeMidi.cpp
    src/plugin/FinestraPlugin.cpp
    src/plugin/ScansionePlugin.cpp
    src/ui/Pannelli.cpp
    src/ui/VistaTracce.cpp
    src/ui/FinestraTracce.cpp
    src/mcp/ServerMcp.cpp)

target_include_directories(Essenza PRIVATE src)

# Librerie di terzi: incluse come "di sistema", così i loro avvisi non coprono i nostri
target_include_directories(Essenza SYSTEM PRIVATE
    libs/header
    libs/asiosdk/common)

target_compile_definitions(Essenza PRIVATE
    JUCE_ASIO=1
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    ESSENZA_CARTELLA_MAPPE="${CMAKE_SOURCE_DIR}/mappe"
    ESSENZA_CARTELLA_MODELLI="${CMAKE_SOURCE_DIR}/modelli"
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Essenza,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Essenza,JUCE_VERSION>")

# Il ponte per i client MCP che lanciano un programma (Claude Desktop): da console, senza JUCE, accanto a Essenza.exe.
add_executable(EssenzaMcp src/ponte/Ponte.cpp)
set_target_properties(EssenzaMcp PROPERTIES
    OUTPUT_NAME essenza-mcp
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Essenza_artefacts/$<CONFIG>")
target_compile_features(EssenzaMcp PRIVATE cxx_std_20)
target_compile_options(EssenzaMcp PRIVATE /utf-8)
target_compile_definitions(EssenzaMcp PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(EssenzaMcp SYSTEM PRIVATE libs/header)
target_link_libraries(EssenzaMcp PRIVATE ws2_32 advapi32)

target_link_libraries(Essenza PRIVATE
    EssenzaRisorse
    tracktion::tracktion_core
    tracktion::tracktion_engine
    tracktion::tracktion_graph
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
