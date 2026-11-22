# Essenza Limiter: limitatore con anticipo, il picco non passa il tetto, come VST3.
# build.ps1 lo copia in Documenti\Essenza\VST3, dove Essenza lo trova senza diritti di amministratore.

juce_add_plugin(EssenzaLimiter
    PRODUCT_NAME "Essenza Limiter"
    COMPANY_NAME "Fabio"
    BUNDLE_ID "it.fabio.essenza.limiter"
    PLUGIN_MANUFACTURER_CODE Fabi
    PLUGIN_CODE EsLi
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Dynamics
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(LimiterRisorse
    NAMESPACE RisorseLimiter
    SOURCES ${CMAKE_SOURCE_DIR}/risorse/gufo.png)

target_compile_features(EssenzaLimiter PRIVATE cxx_std_20)
target_compile_options(EssenzaLimiter PRIVATE /utf-8)

target_sources(EssenzaLimiter PRIVATE
    Elaborazione.cpp
    Vista.cpp
    ../comune/Stile.cpp
    ../comune/Preset.cpp
    ../comune/Storia.cpp)

target_compile_definitions(EssenzaLimiter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EssenzaLimiter
    PRIVATE
        LimiterRisorse
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

