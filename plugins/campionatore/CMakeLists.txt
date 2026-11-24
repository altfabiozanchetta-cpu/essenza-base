# Essenza Campionatore: un file audio (o una clip di Essenza) suonato dal MIDI, come VST3.
# build.ps1 lo copia in Documenti\Essenza\VST3, dove Essenza lo trova senza diritti di amministratore.

juce_add_plugin(EssenzaCampionatore
    PRODUCT_NAME "Essenza Campionatore"
    COMPANY_NAME "Fabio"
    BUNDLE_ID "it.fabio.essenza.campionatore"
    PLUGIN_MANUFACTURER_CODE Fabi
    PLUGIN_CODE EsCa
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Sampler
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(CampionatoreRisorse
    NAMESPACE RisorseCampionatore
    SOURCES ${CMAKE_SOURCE_DIR}/risorse/gufo.png)

target_compile_features(EssenzaCampionatore PRIVATE cxx_std_20)
target_compile_options(EssenzaCampionatore PRIVATE /utf-8)

target_sources(EssenzaCampionatore PRIVATE
    Campione.cpp
    Elaborazione.cpp
    Vista.cpp
    ../comune/Stile.cpp
    ../comune/Preset.cpp)

target_compile_definitions(EssenzaCampionatore PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EssenzaCampionatore
    PRIVATE
        CampionatoreRisorse
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
