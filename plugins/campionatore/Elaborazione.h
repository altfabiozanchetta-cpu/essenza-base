#pragma once

#include "Campione.h"
#include "../comune/Preset.h"
#include "../comune/Storia.h"   // alza e leggi

namespace campionatore
{
    // ADSR come quello di Essenza Synth (attacco verso 1,3, decadimento e rilascio esponenziali; ripartendo non torna a zero).
    struct Inviluppo
    {
        enum Fase { ferma, attacco, decadimento, rilascio };
        Fase fase = ferma;
        float livello = 0.0f;

        struct Coefficienti { float attacco = 0, decadimento = 0, sostegno = 1, rilascio = 0; };

        static float coefficiente (float secondi, float costanti, double fc)
        {
            return 1.0f - (float) std::exp (-costanti / (juce::jmax (0.0005, (double) secondi) * fc));
        }

        static Coefficienti calcola (float a, float d, float s, float r, double fc)
        {
            return { coefficiente (a, 1.466f, fc), coefficiente (d, 4.6f, fc), s, coefficiente (r, 4.6f, fc) };
        }

        void parti()          { fase = attacco; }
        void lascia()         { if (fase != ferma) fase = rilascio; }
        bool attivo() const   { return fase != ferma; }

        float avanza (const Coefficienti& c)
        {
            switch (fase)
            {
                case attacco:
                    livello += (1.3f - livello) * c.attacco;
                    if (livello >= 1.0f) { livello = 1.0f; fase = decadimento; }
                    break;
                case decadimento:
                    livello += (c.sostegno - livello) * c.decadimento;
                    break;
                case rilascio:
                    livello -= livello * c.rilascio;
                    if (livello < 1.0e-4f) { livello = 0.0f; fase = ferma; }
                    break;
                case ferma:
                    break;
            }
            return livello;
        }
    };

    // Ciò che le voci leggono, calcolato una volta per blocco.
    struct Impostazioni
    {
        int nota = 60;
        float accordatura = 0.0f, bend = 0.0f;       // semitoni
        double inizio = 0.0, fine = 1.0;             // in campioni del file
        bool loop = false, intero = false;
        float sensibilita = 0.7f;
        double rapporto = 1.0;                       // frequenza del file / frequenza dell'host
        double sfumatura = 144.0;                    // campioni d'uscita: 3 ms di dissolvenza prima della fine
        Inviluppo::Coefficienti inviluppo;
    };

    class Voce
    {
    public:
        void parti (int n, float velocita, const Impostazioni&, juce::uint32 ordine);
        void lascia()                     { if (! intero) inv.lascia(); }
        void ferma()                      { inv.fase = Inviluppo::ferma; inv.livello = 0.0f; }
        void sfuma()                      { inv.lascia(); intero = false; }   // tutte le note spente: anche quelle intere

        bool attiva() const               { return inv.attivo(); }
        bool rilasciata() const           { return inv.fase == Inviluppo::rilascio; }
        float livello() const             { return inv.livello; }
        double posizione() const          { return pos; }

        void elabora (const Campione&, const Impostazioni&, float* l, float* r, int n);

        int nota = -1;
        bool tenuta = false;                          // lasciata col pedale giù: si lascia quando il pedale si alza
        juce::uint32 ordine = 0;

    private:
        Inviluppo inv;
        double pos = 0.0;
        float guadagno = 1.0f;
        bool intero = false;
    };
}

// Essenza Campionatore: un file audio suonato dal MIDI. Sulla nota di riferimento esce com'è, le altre lo alzano o lo
// abbassano come un nastro (più acuto vuol dire anche più corto). Inizio e fine, loop, ADSR, velocità.
//
// Essenza (un'altra DLL) gli manda un file scrivendo Documenti\Essenza\Campionatore\richiesta-<casella>.json, dove la
// casella è il parametro «Casella», scelto dal plugin come il «Log» del Monitor MIDI. Un timer sul message thread
// la legge e la cancella. Il parametro «Campione» mostra come testo il nome di ciò che è caricato; quando l'host lo
// cambia, la richiesta si legge subito (sul message thread, nella stessa chiamata): così Essenza sa com'è andata.
class Elaborazione : public juce::AudioProcessor,
                     private juce::AudioProcessorValueTreeState::Listener,
                     private juce::Timer
{
public:
    Elaborazione();
    ~Elaborazione() override;

    void prepareToPlay (double frequenza, int blocco) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return "Essenza Campionatore"; }
    bool acceptsMidi() const override                   { return true; }
    bool producesMidi() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override                    { return programma; }
    void setCurrentProgram (int indice) override;
    const juce::String getProgramName (int indice) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::StringArray presetFabbrica();
    void applicaFabbrica (int indice);

    float valore (const juce::String& id) const         { return parametri.getRawParameterValue (id)->load(); }

    // Sul message thread: carica (tutto il file se durata è 0). Se non riesce, il campione di prima resta.
    bool carica (const juce::File&, double inizio, double durata);
    void togli();

    // Per l'interfaccia (message thread).
    std::shared_ptr<const campionatore::Campione> campione() const   { return attuale; }
    juce::String descrizione() const;   // il nome, o perché non c'è
    juce::String errore;                // l'ultimo caricamento non riuscito

    juce::String nomeCampione;          // il testo del parametro «Campione» (lo legge anche l'host)

    juce::AudioProcessorValueTreeState parametri;
    essenza::Preset preset { parametri, "Essenza Campionatore" };

    // Dall'interfaccia: un clic sulla forma d'onda suona la nota di riferimento finché il mouse è giù.
    std::atomic<int> provaGiu { 0 }, provaSu { 0 };
    // Per l'interfaccia: dove suona la voce più recente (da 0 a 1 nella parte caricata, -1 nessuna) e il picco in uscita.
    std::atomic<float> testina { -1.0f };
    std::atomic<float> piccoUscita { 0.0f };

private:
    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override;
    void leggiRichiesta();
    void casellaLibera();
    void annota();                      // scrive file e parte nello stato e aggiorna «Campione»

    void notaOn (int nota, float velocita);
    void notaOff (int nota);
    void tutteSpente();

    std::shared_ptr<const campionatore::Campione> attuale;   // lo cambia il message thread, sotto blocco
    juce::SpinLock blocco;
    const campionatore::Campione* suonato = nullptr;          // quello che le voci stavano suonando

    static constexpr int numeroVoci = 24;
    campionatore::Voce voci[numeroVoci];
    campionatore::Impostazioni im;
    juce::uint32 contatore = 0;
    bool pedale = false;
    float bend = 0.0f;
    juce::AudioBuffer<float> miscela;
    juce::SmoothedValue<float> guadagno;
    double fc = 48000.0;
    int programma = 0;
    int caricamenti = 0;
    bool annotando = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
