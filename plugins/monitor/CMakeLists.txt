# Essenza Monitor MIDI: mostra e registra il MIDI che passa sulla traccia, senza toccarlo, come VST3.
# build.ps1 lo copia in Documenti\Essenza\VST3, dove Essenza lo trova senza diritti di amministratore.

juce_add_plugin(EssenzaMonitor
    PRODUCT_NAME "Essenza Monitor MIDI"
    COMPANY_NAME "Fabio"
    BUNDLE_ID "it.fabio.essenza.monitor"
    PLUGIN_MANUFACTURER_CODE Fabi
    PLUGIN_CODE EsMo
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Analyzer
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(MonitorRisorse
    NAMESPACE RisorseMonitor
    SOURCES ${CMAKE_SOURCE_DIR}/risorse/gufo.png)

target_compile_features(EssenzaMonitor PRIVATE cxx_std_20)
target_compile_options(EssenzaMonitor PRIVATE /utf-8)

target_sources(EssenzaMonitor PRIVATE
    Elaborazione.cpp
    Messaggio.cpp
    Vista.cpp
    ../comune/Stile.cpp)

target_compile_definitions(EssenzaMonitor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EssenzaMonitor
    PRIVATE
        MonitorRisorse
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
