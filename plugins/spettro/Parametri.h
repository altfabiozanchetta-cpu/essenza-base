#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

// Letterali non ASCII (i sorgenti sono UTF-8, compilati con /utf-8).
inline juce::String operator""_u (const char* testo, size_t lunghezza)
{
    return juce::String::fromUTF8 (testo, (int) lunghezza);
}

namespace spettro
{
    // 16 bande a 2/3 di ottava, serie ISO.
    constexpr int numeroBande = 16;
    constexpr float frequenze[numeroBande] = { 20.0f, 31.5f, 50.0f, 80.0f, 125.0f, 200.0f, 315.0f, 500.0f,
                                               800.0f, 1250.0f, 2000.0f, 3150.0f, 5000.0f, 8000.0f, 12500.0f, 20000.0f };
    inline const char* etichette[numeroBande] = { "20", "31", "50", "80", "125", "200", "315", "500",
                                                  "800", "1.2k", "2k", "3.1k", "5k", "8k", "12k", "20k" };

    namespace id
    {
        inline constexpr const char* sensibilita = "sensibilita";
        inline constexpr const char* dinamica    = "dinamica";
        inline constexpr const char* decadimento = "decadimento";
        inline constexpr const char* picco       = "picco";
        inline constexpr const char* canali      = "canali";
        inline constexpr const char* modo        = "modo";
        inline constexpr const char* colori      = "colori";
        inline constexpr const char* riferimento = "riferimento";
        inline constexpr const char* gufo        = "gufo";
    }

    // Le scelte, nello stesso ordine dei parametri.
    inline juce::StringArray sceltaDinamica()    { return { "36 dB", "48 dB", "60 dB", "72 dB", "90 dB" }; }
    inline const float valoriDinamica[] = { 36.0f, 48.0f, 60.0f, 72.0f, 90.0f };
    inline juce::StringArray sceltaPicco()       { return { "Spento", "0,5 s", "1 s", "2 s", "4 s", "Fisso" }; }
    inline const float valoriPicco[] = { 0.0f, 0.5f, 1.0f, 2.0f, 4.0f, -1.0f };   // -1: resta finché non si clicca
    inline juce::StringArray sceltaCanali()      { return { "Mono", "Stereo" }; }
    inline juce::StringArray sceltaModo()        { return { "Barre", "LED", "Curva", "Specchio" }; }
    inline juce::StringArray sceltaColori()      { return { "Oro", "Brace", "Ghiaccio", "Classico", "Avorio" }; }

    // I colori di Essenza.
    namespace colori
    {
        const juce::Colour fondo     { 0xff111214 };
        const juce::Colour superficie{ 0xff1a1b1e };
        const juce::Colour linea     { 0xff26272b };
        const juce::Colour testo     { 0xffc9c3b8 };
        const juce::Colour chiaro    { 0xfff0ebe0 };
        const juce::Colour secondario{ 0xff9a948a };
        const juce::Colour accento   { 0xffe0a83a };
        const juce::Colour rosso     { 0xffc8553d };
    }

    // Uno schema colori: dal livello basso all'alto, più il segno del picco.
    struct Schema
    {
        juce::Colour basso, medio, alto, picco;
        float puntoMedio;   // dove sta il colore medio, da 0 (fondo) a 1 (cima)
    };

    inline Schema schema (int indice)
    {
        switch (indice)
        {
            case 1:  return { juce::Colour (0xff5a1a10), juce::Colour (0xffd2512a), juce::Colour (0xffffc85a), juce::Colour (0xffffe6a0), 0.6f };
            case 2:  return { juce::Colour (0xff16324a), juce::Colour (0xff3a9ad9), juce::Colour (0xffd8f2ff), juce::Colours::white,     0.6f };
            case 3:  return { juce::Colour (0xff2f8f3a), juce::Colour (0xffd9c23a), juce::Colour (0xffd8432f), juce::Colours::white,     0.75f };
            case 4:  return { juce::Colour (0xff3a3833), juce::Colour (0xff9a948a), colori::chiaro,             colori::accento,         0.6f };
            default: return { juce::Colour (0xff6b4a17), colori::accento,           colori::chiaro,             colori::chiaro,          0.65f };
        }
    }

    inline juce::String decibel (float db, int decimali = 1)
    {
        return juce::String (db, decimali).replaceCharacter ('.', ',') + " dB";
    }
}
