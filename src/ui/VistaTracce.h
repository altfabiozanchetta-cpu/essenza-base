#pragma once

#include "../comandi/Registro.h"
#include "../Sessione.h"

// Quello che i pezzi dell'interfaccia condividono. Ogni modifica passa da 'esegui': un pulsante chiama lo stesso
// comando di Claude e dei controlli MIDI.
struct ContestoUi
{
    Sessione& sessione;
    Registro& registro;

    te::EditItemID clipSelezionata;
    bool catenaMaster = false;                          // la scheda Plugin mostra il master, non la traccia selezionata

    std::function<void (const juce::String&)> avvisa;   // errori nella riga di stato
    std::function<void()> apriNote;                     // porta in primo piano la scheda Note
    std::function<void()> apriPlugin;                   // porta in primo piano la scheda Plugin
    std::function<void()> apriTracce;                   // apre la finestra Tracce

    json esegui (const std::string& comando, const json& argomenti = json::object());
};

// Tracce e timeline: si disegna tutto leggendo l'Edit, i gesti si traducono in comandi alla fine del trascinamento.
class VistaTracce : public juce::Component,
                    public juce::FileDragAndDropTarget,
                    private juce::ScrollBar::Listener
{
public:
    explicit VistaTracce (ContestoUi&);

    void aggiorna();
    void aggiornaCursore();
    void zoomTutto();   // tutto il brano nella larghezza della timeline

    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

    // La clip selezionata in forma di argomenti per i comandi; vuoto se non ce n'è una.
    json argomentiClipSelezionata() const;

private:
    enum class Gesto { niente, sposta, bordoSinistro, bordoDestro, posizione, loop, loopInizio, loopFine };

    struct Trascinamento
    {
        Gesto gesto = Gesto::niente;
        te::EditItemID clip;
        double inizio = 0.0, fine = 0.0;   // la clip come apparirà al rilascio
        int riga = -1;
        double presaInClip = 0.0;
        double puntoPremuto = 0.0;         // sul righello: dove è andato il clic, senza aggancio
        bool mosso = false;
        bool rifiutata = false;            // la traccia sotto il mouse non accetta questo tipo di clip
    };

    static constexpr int larghezzaTeste = 180, altezzaRighello = 24, altezzaRiga = 60, altezzaBarra = 18;

    void scrollBarMoved (juce::ScrollBar*, double inizio) override;
    void aggiornaBarra();
    double durataBrano() const;

    juce::Rectangle<int> areaTimeline() const;
    int xDaTempo (double secondi) const;
    double tempoDaX (int x) const;
    double agganciaAlBattito (double secondi, const juce::ModifierKeys&) const;
    double agganciaAllaBattuta (double secondi, const juce::ModifierKeys&) const;

    // La zona di loop da disegnare: quella che si sta trascinando, altrimenti quella del motore. Vuota se non c'è.
    juce::Range<double> zonaLoop() const;
    Gesto gestoSulRighello (int x) const;

    int rigaDaY (int y) const;
    juce::Rectangle<int> rettangoloRiga (int riga) const;
    juce::Rectangle<int> rettangoloClip (te::Clip&, int riga) const;
    te::Clip* clipInPunto (juce::Point<int>, int& riga) const;

    void disegnaRighello (juce::Graphics&);
    void disegnaTeste (juce::Graphics&);
    void disegnaClip (juce::Graphics&, te::Clip&, juce::Rectangle<int>, bool tracciaSelezionata);
    void disegnaNoteInMiniatura (juce::Graphics&, te::MidiClip&, juce::Rectangle<int>, juce::Colour);

    void menuTraccia (int riga);
    void menuClip (te::Clip&, int riga);
    void chiediNomeTraccia (int riga);
    void concludiTrascinamento();

    te::SmartThumbnail& miniatura (te::AudioClipBase&);

    ContestoUi& contesto;
    Trascinamento trascinamento;

    double secondiPerPixel = 1.0 / 40.0, inizioVista = 0.0;
    int scorrimentoRighe = 0;
    int xCursore = -1;

    // In fondo: lo scorrimento orizzontale sotto la timeline, "Tracce" e "Tutto" sotto le teste.
    juce::ScrollBar barra { false };
    juce::TextButton tutto { "Tutto" }, gestione { "Tracce" };

    std::map<juce::uint64, std::unique_ptr<te::SmartThumbnail>> miniature;

    // Il gufo in filigrana, già alla misura giusta: ridimensionarlo a ogni disegno costerebbe troppo.
    void disegnaFiligrana (juce::Graphics&, juce::Rectangle<int> timeline);
    juce::Image filigrana;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VistaTracce)
};
