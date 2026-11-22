# Essenza Synth: sintetizzatore sottrattivo a otto voci, lo strumento MIDI del kit, come VST3.
# build.ps1 lo copia in Documenti\Essenza\VST3, dove Essenza lo trova senza diritti di amministratore.

juce_add_plugin(EssenzaSynth
    PRODUCT_NAME "Essenza Synth"
    COMPANY_NAME "Fabio"
    BUNDLE_ID "it.fabio.essenza.synth"
    PLUGIN_MANUFACTURER_CODE Fabi
    PLUGIN_CODE EsSy
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(SynthRisorse
    NAMESPACE RisorseSynth
    SOURCES ${CMAKE_SOURCE_DIR}/risorse/gufo.png)

target_compile_features(EssenzaSynth PRIVATE cxx_std_20)
target_compile_options(EssenzaSynth PRIVATE /utf-8)

target_sources(EssenzaSynth PRIVATE
    Elaborazione.cpp
    Vista.cpp
    ../comune/Stile.cpp
    ../comune/Preset.cpp)

target_compile_definitions(EssenzaSynth PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EssenzaSynth
    PRIVATE
        SynthRisorse
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
