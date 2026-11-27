#pragma once

// Le parti comuni ai plugin di Essenza. Spettro, nato prima, ha ancora il suo stile ma usa i preset comuni.

#include <juce_audio_utils/juce_audio_utils.h>

// Letterali non ASCII (i sorgenti sono UTF-8, compilati con /utf-8).
inline juce::String operator""_u (const char* testo, size_t lunghezza)
{
    return juce::String::fromUTF8 (testo, (int) lunghezza);
}

namespace essenza
{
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

    // Numeri all'italiana: virgola decimale.
    inline juce::String numero (double v, int decimali)
    {
        return juce::String (v, decimali).replaceCharacter ('.', ',');
    }

    inline juce::String decibel (double db, int decimali = 1, bool segno = false)
    {
        return (segno && db > 0.0 ? "+" : "") + numero (db, decimali) + " dB";
    }

    inline juce::String hertz (double f)
    {
        if (f >= 1000.0)
            return numero (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz";
        return numero (f, f < 100.0 ? 1 : 0) + " Hz";
    }

    // Il contrario dei testi qui sopra, per chi scrive un valore (l'host, Claude con plugin_imposta): accetta la
    // virgola, "k" per mille, "ms" e "s". Un numero senza unità vale nell'unità mostrata.
    enum class Unita { nessuna, hertz, secondi, percento };

    inline float daTesto (const juce::String& testo, Unita unita)
    {
        auto t = testo.trim().toLowerCase().replaceCharacter (',', '.');
        auto cifre = t.initialSectionContainingOnly ("+-0123456789.");
        auto v = cifre.getFloatValue();
        auto resto = t.substring (cifre.length()).trim();

        switch (unita)
        {
            case Unita::hertz:    return resto.startsWith ("k") ? v * 1000.0f : v;
            case Unita::secondi:  return (resto.startsWith ("s") || resto.startsWith ("sec")) ? v : v / 1000.0f;   // di norma in ms
            case Unita::percento: return v / 100.0f;
            case Unita::nessuna:  break;
        }
        return v;
    }

    // Da dare a withValueFromStringFunction.
    inline std::function<float (const juce::String&)> leggiCome (Unita unita)
    {
        return [unita] (const juce::String& t) { return daTesto (t, unita); };
    }

    // Tempi: in ms sotto il secondo, poi in secondi.
    inline juce::String tempo (double secondi)
    {
        if (secondi < 1.0)
            return juce::String (juce::roundToInt (secondi * 1000.0)) + " ms";
        return numero (secondi, 2) + " s";
    }

    // Titolo in alto a sinistra: "ESSENZA" piccolo e il nome del plugin.
    inline void disegnaTitolo (juce::Graphics& g, const juce::String& nome)
    {
        g.setColour (colori::secondario);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("ESSENZA", 16, 8, 120, 12, juce::Justification::centredLeft);
        g.setColour (colori::chiaro);
        g.setFont (juce::FontOptions (21.0f).withStyle ("Light"));
        g.drawText (nome, 16, 18, 260, 24, juce::Justification::centredLeft);
    }
}
