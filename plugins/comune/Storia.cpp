#include "Storia.h"

namespace essenza
{
    Storia::Storia (juce::Image g, float riduzioneMassimaDb) : scalaRiduzione (riduzioneMassimaDb), gufo (std::move (g))
    {
        std::fill (std::begin (livelli), std::end (livelli), -100.0f);
    }

    void Storia::aggiungi (float livelloDb, float riduzioneDb)
    {
        livelli[testa] = livelloDb;
        riduzioni[testa] = riduzioneDb;
        testa = (testa + 1) % passi;
        repaint();
    }

    void Storia::paint (juce::Graphics& g)
    {
        auto tutto = getLocalBounds().toFloat();
        g.setColour (colori::superficie.darker (0.25f));
        g.fillRoundedRectangle (tutto, 4.0f);

        auto a = tutto.reduced (8.0f, 8.0f).withTrimmedLeft (22.0f);

        if (gufo.isValid())
        {
            auto lato = a.getHeight() * 0.95f;
            g.setOpacity (0.08f);
            g.drawImage (gufo, juce::Rectangle<float> (lato * gufo.getWidth() / gufo.getHeight(), lato).withCentre (a.getCentre()),
                         juce::RectanglePlacement::centred);
            g.setOpacity (1.0f);
        }

        // Griglia della riduzione, dall'alto.
        g.setFont (juce::FontOptions (10.0f));
        auto passoDb = scalaRiduzione > 12.0f ? 6.0f : 3.0f;
        for (auto db = 0.0f; db <= scalaRiduzione + 0.01f; db += passoDb)
        {
            auto y = a.getY() + a.getHeight() * db / scalaRiduzione;
            g.setColour (colori::linea);
            g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
            g.setColour (colori::secondario);
            g.drawText (db == 0.0f ? "0" : "-" + juce::String ((int) db), juce::Rectangle<float> (tutto.getX() + 2.0f, y - 7.0f, 24.0f, 14.0f),
                        juce::Justification::centredRight);
        }

        auto passoX = a.getWidth() / (float) (passi - 1);
        auto valore = [&] (const float* v, int i) { return v[(testa + i) % passi]; };

        // Il livello che entra: da -60 dBFS (fondo) a 0 (cima).
        juce::Path livello;
        livello.startNewSubPath (a.getX(), a.getBottom());
        for (int i = 0; i < passi; ++i)
        {
            auto p = juce::jlimit (0.0f, 1.0f, (valore (livelli, i) + 60.0f) / 60.0f);
            livello.lineTo (a.getX() + i * passoX, a.getBottom() - p * a.getHeight());
        }
        livello.lineTo (a.getRight(), a.getBottom());
        livello.closeSubPath();
        g.setColour (colori::secondario.withAlpha (0.09f));   // solo per contesto: la scala a sinistra è della riduzione
        g.fillPath (livello);

        // La riduzione, appesa in alto.
        juce::Path riduzione;
        riduzione.startNewSubPath (a.getX(), a.getY());
        for (int i = 0; i < passi; ++i)
        {
            auto p = juce::jlimit (0.0f, 1.0f, valore (riduzioni, i) / scalaRiduzione);
            riduzione.lineTo (a.getX() + i * passoX, a.getY() + p * a.getHeight());
        }
        riduzione.lineTo (a.getRight(), a.getY());
        riduzione.closeSubPath();
        g.setColour (colori::accento.withAlpha (0.35f));
        g.fillPath (riduzione);
        g.setColour (colori::accento);
        g.strokePath (riduzione, juce::PathStrokeType (1.5f));

        // Il valore di adesso.
        auto ultima = valore (riduzioni, passi - 1);
        g.setColour (colori::chiaro);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("-" + numero (ultima, 1) + " dB", a.reduced (6.0f, 4.0f), juce::Justification::bottomRight);
    }
}
