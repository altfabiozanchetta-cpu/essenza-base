# Essenza Batteria: otto pezzi sintetizzati sulle note General MIDI, come VST3.
# build.ps1 lo copia in Documenti\Essenza\VST3, dove Essenza lo trova senza diritti di amministratore.

juce_add_plugin(EssenzaBatteria
    PRODUCT_NAME "Essenza Batteria"
    COMPANY_NAME "Fabio"
    BUNDLE_ID "it.fabio.essenza.batteria"
    PLUGIN_MANUFACTURER_CODE Fabi
    PLUGIN_CODE EsBa
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Drum
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(BatteriaRisorse
    NAMESPACE RisorseBatteria
    SOURCES ${CMAKE_SOURCE_DIR}/risorse/gufo.png)

target_compile_features(EssenzaBatteria PRIVATE cxx_std_20)
target_compile_options(EssenzaBatteria PRIVATE /utf-8)

target_sources(EssenzaBatteria PRIVATE
    Elaborazione.cpp
    Vista.cpp
    ../comune/Stile.cpp
    ../comune/Preset.cpp)

target_compile_definitions(EssenzaBatteria PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EssenzaBatteria
    PRIVATE
        BatteriaRisorse
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
