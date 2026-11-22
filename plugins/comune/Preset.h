#pragma once

#include "Essenza.h"

namespace essenza
{
    // I preset di un plugin: quelli di fabbrica li applica il plugin, quelli tuoi sono file XML in
    // Documenti\Essenza\Preset\<nome del plugin>. Il nome del preset in uso sta nello stato ("preset").
    class Preset
    {
    public:
        Preset (juce::AudioProcessorValueTreeState&, juce::String nomePlugin);

        juce::File cartella() const;
        juce::StringArray utente() const;
        bool carica (const juce::String& nome);
        bool salva (const juce::String& nome);
        bool elimina (const juce::String& nome);

        juce::String nome() const;
        void impostaNome (const juce::String& nome);

        // Un parametro nel suo valore reale, avvisando l'host.
        void imposta (const juce::String& id, float valoreReale);

    private:
        juce::AudioProcessorValueTreeState& parametri;
        juce::String plugin;
    };

    // In alto a destra: menu dei preset (di fabbrica e tuoi), Salva con il nome scritto lì, Elimina con conferma.
    class BarraPreset : public juce::Component,
                        private juce::Timer
    {
    public:
        BarraPreset (Preset&, juce::StringArray fabbrica, std::function<void (int)> applicaFabbrica);

        void resized() override;

    private:
        void timerCallback() override;
        void riempi();
        void scelto();
        void apriSalvataggio();
        void chiudiSalvataggio (bool conferma);
        void eliminaScelto();

        Preset& preset;
        juce::StringArray fabbrica;
        std::function<void (int)> applicaFabbrica;

        juce::ComboBox menu;
        juce::TextEditor nomeNuovo;
        juce::TextButton salva { "Salva" }, elimina { "Elimina" };
        juce::String mostrato;
        int confermaElimina = 0;   // passi del timer rimasti per confermare

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarraPreset)
    };
}
