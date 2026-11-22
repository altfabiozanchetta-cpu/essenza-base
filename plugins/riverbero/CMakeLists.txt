# Essenza Riverbero: pre-ritardo, Freeverb di JUCE e due filtri sul riverbero, come VST3.
# build.ps1 lo copia in Documenti\Essenza\VST3, dove Essenza lo trova senza diritti di amministratore.

juce_add_plugin(EssenzaRiverbero
    PRODUCT_NAME "Essenza Riverbero"
    COMPANY_NAME "Fabio"
    BUNDLE_ID "it.fabio.essenza.riverbero"
    PLUGIN_MANUFACTURER_CODE Fabi
    PLUGIN_CODE EsRv
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Reverb
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(RiverberoRisorse
    NAMESPACE RisorseRiverbero
    SOURCES ${CMAKE_SOURCE_DIR}/risorse/gufo.png)

target_compile_features(EssenzaRiverbero PRIVATE cxx_std_20)
target_compile_options(EssenzaRiverbero PRIVATE /utf-8)

target_sources(EssenzaRiverbero PRIVATE
    Elaborazione.cpp
    Vista.cpp
    ../comune/Stile.cpp
    ../comune/Preset.cpp)

target_compile_definitions(EssenzaRiverbero PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EssenzaRiverbero
    PRIVATE
        RiverberoRisorse
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

