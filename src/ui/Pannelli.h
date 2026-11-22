#pragma once

#include "VistaTracce.h"

// Le schede del pannello in basso. Ognuna rilegge l'Edit in aggiorna() e cambia il progetto solo con i comandi.

class PannelloMixer : public juce::Component
{
public:
    explicit PannelloMixer (ContestoUi&);
    ~PannelloMixer() override;

    void aggiorna();
    void aggiornaLivelli();
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    class Striscia;

    static constexpr int larghezzaStriscia = 118, margine = 10;

    // Porta in vista la striscia della traccia selezionata: se si vede già non si muove, altrimenti la centra.
    void mostraSelezionata();

    ContestoUi& contesto;
    juce::OwnedArray<Striscia> strisce;
    std::unique_ptr<Striscia> master;

    // Le tracce scorrono in orizzontale dentro la vista; il master resta fuori, fisso a destra.
    juce::Component fascia;   // prima della vista: la vista lo tiene per puntatore e va distrutta per prima
    juce::Viewport vista;
    te::EditItemID ultimaSelezionata;
};

class PannelloNote : public juce::Component
{
public:
    explicit PannelloNote (ContestoUi&);

    void aggiorna();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    struct Nota
    {
        int numero = 60;
        double inizio = 0.0, durata = 1.0;
        int velocita = 100;
    };

    static constexpr int larghezzaTasti = 48, altezzaNota = 12, altezzaBarra = 40;
    static constexpr double griglia = 0.25;

    te::MidiClip* clipCorrente() const;
    json argomenti() const;
    void scriviNote();

    juce::Rectangle<int> areaNote() const;
    int xDaBattito (double b) const;
    double battitoDaX (int x) const;
    int yDaNumero (int n) const;
    int numeroDaY (int y) const;
    int notaInPunto (juce::Point<int>) const;

    ContestoUi& contesto;
    std::vector<Nota> note;
    double battitiClip = 4.0;
    int notaInAlto = 84;

    enum class Gesto { niente, sposta, durata } gesto = Gesto::niente;
    int notaAttiva = -1;
    double presa = 0.0;
    bool modificato = false;

    juce::TextButton quantizza { "Quantizza 1/16" };
    juce::Label titolo;
};

// Una tastiera da suonare col mouse o coi tasti del computer, per chi non ha niente collegato.
// Le note entrano nell'ingresso virtuale «Tastiera a schermo» e da lì vanno alla traccia selezionata come quelle di una tastiera vera.
class PannelloTastiera : public juce::Component,
                         private juce::MidiKeyboardState::Listener
{
public:
    explicit PannelloTastiera (ContestoUi&);
    ~PannelloTastiera() override;

    void aggiorna();
    void resized() override;
    void paint (juce::Graphics&) override;
    void visibilityChanged() override;

private:
    void handleNoteOn (juce::MidiKeyboardState*, int canale, int nota, float velocita) override;
    void handleNoteOff (juce::MidiKeyboardState*, int canale, int nota, float velocita) override;
    void manda (const juce::MidiMessage&);
    void cambiaOttava (int passo);

    ContestoUi& contesto;
    juce::MidiKeyboardState stato;
    juce::MidiKeyboardComponent tastiera { stato, juce::MidiKeyboardComponent::horizontalKeyboard };
    juce::Label titolo;
    juce::TextButton giu { "Ottava -" }, su { "Ottava +" };
    int ottava = 4;   // quella dei tasti del computer: A = Do4
    te::EditItemID ultimaTraccia;
};

class PannelloPlugin : public juce::Component,
                       private juce::ListBoxModel
{
public:
    explicit PannelloPlugin (ContestoUi&);

    void aggiorna();
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    int getNumRows() override;
    void paintListBoxItem (int riga, juce::Graphics&, int larghezza, int altezza, bool selezionata) override;
    void listBoxItemClicked (int riga, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int riga, const juce::MouseEvent&) override;

    class Riga;

    // Si sceglie senza ricordare i nomi: una scheda (preferiti, strumenti, effetti, tutti), poi categoria e produttore.
    enum Scheda { preferiti, strumenti, effetti, tutti };

    void caricaElenco();
    void scegliScheda (int);
    void riempiFiltri();
    void filtra();
    void inserisci (int riga);

    ContestoUi& contesto;
    juce::OwnedArray<Riga> righe;

    juce::Label titolo;
    juce::TextButton sceltaTraccia { "Traccia" }, sceltaMaster { "Master" };

    juce::TextButton schede[4] { juce::TextButton ("Preferiti"), juce::TextButton ("Strumenti"),
                                 juce::TextButton ("Effetti"), juce::TextButton ("Tutti") };
    int scheda = effetti;
    juce::TextEditor ricerca;
    juce::ComboBox categoria, produttore;
    juce::ListBox risultati;
    juce::Label suggerimento;
    json elenco = json::array();    // tutti i plugin noti
    json trovati = json::array();   // quelli che passano i filtri
    juce::TextButton inserisciPulsante { "Inserisci" }, cercaPulsante { "Cerca plugin" };
    te::EditItemID ultimaTraccia, ultimaTracciaScheda;
    bool ultimoMaster = false;
};
