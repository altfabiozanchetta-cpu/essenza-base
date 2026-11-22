#include "FinestraTracce.h"
#include "../Finestra.h"
#include "../comandi/Aiuti.h"
#include "../comandi/ComandiTracce.h"

static juce::String operator""_u (const char* s, size_t n)    { return juce::String::fromUTF8 (s, (int) n); }

namespace
{
    constexpr int altezzaRiga = 30;

    juce::String percento (double p)
    {
        return p < 0.0 ? juce::String ("-") : juce::String (p, 1).replaceCharacter ('.', ',') + " %";
    }

    juce::String nomeTipo (const std::string& tipo)
    {
        if (tipo == "audio") return "audio";
        if (tipo == "midi")  return "MIDI";
        if (tipo == "bus")   return "bus";
        return "vuota";
    }

    // Le colonne di una riga, da sinistra.
    struct Colonne
    {
        juce::Rectangle<int> spunta, numero, colore, nome, tipo, barra, valore;

        explicit Colonne (juce::Rectangle<int> r)
        {
            spunta = r.removeFromLeft (30);
            numero = r.removeFromLeft (30);
            colore = r.removeFromLeft (26);
            valore = r.removeFromRight (58);
            barra = r.removeFromRight (110);
            tipo = r.removeFromRight (60);
            nome = r.reduced (6, 0);
        }
    };
}

//==============================================================================
class FinestraTracce::Pannello : public juce::Component
{
public:
    explicit Pannello (ContestoUi& c) : contesto (c), elenco (*this)
    {
        vista.setViewedComponent (&elenco, false);
        vista.setScrollBarsShown (true, false);
        vista.setScrollBarThickness (8);
        addAndMakeVisible (vista);

        for (auto* b : { &su, &giu, &elimina })
        {
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }

        su.setTooltip ("Sposta in alto la traccia selezionata");
        giu.setTooltip ("Sposta in basso la traccia selezionata"_u);
        su.onClick = [this] { spostaSelezionata (-1); };
        giu.onClick = [this] { spostaSelezionata (+1); };
        elimina.onClick = [this] { eliminaSpuntate(); };

        sotto.setTextWhenNothingSelected ("Spunta sotto...");
        for (int p : { 1, 2, 3, 5, 10, 20 })
            sotto.addItem ("Spunta sotto il " + juce::String (p) + " %", p);
        sotto.onChange = [this]
        {
            if (auto soglia = sotto.getSelectedId(); soglia > 0)
                spuntaSotto (soglia);
        };
        addAndMakeVisible (sotto);

        setSize (640, 540);
        aggiorna();
    }

    void aggiorna()
    {
        info = infoTracce (contesto.sessione);

        // Via le spunte delle tracce che non ci sono più.
        std::set<juce::uint64> presenti;
        for (auto& i : info)
            presenti.insert (i.id.getRawID());
        for (auto s = spuntate.begin(); s != spuntate.end();)
            s = presenti.count (*s) == 0 ? spuntate.erase (s) : std::next (s);

        durata = contesto.sessione.edit().getLength().inSeconds();
        elimina.setButtonText ("Elimina spuntate (" + juce::String ((int) spuntate.size()) + ")");
        elimina.setEnabled (! spuntate.empty());

        elenco.setSize (juce::jmax (1, vista.getMaximumVisibleWidth()), juce::jmax (1, (int) info.size() * altezzaRiga));
        elenco.repaint();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (colori::fondo);

        // Intestazione: il brano, poi i nomi delle colonne.
        auto testa = getLocalBounds().removeFromTop (54).reduced (12, 0);
        auto riga1 = testa.removeFromTop (30);
        g.setColour (colori::chiaro);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText ("Tracce", riga1, juce::Justification::centredLeft);

        auto minuti = (int) durata / 60, secondi = (int) durata % 60;
        g.setColour (colori::secondario);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (juce::String ((int) info.size()) + " tracce  ·  brano "_u + juce::String (minuti) + ":" + juce::String (secondi).paddedLeft ('0', 2)
                        + "  ·  suona = sopra -50 dBFS, o note MIDI",
                    riga1, juce::Justification::centredRight);

        Colonne c (testa.withTrimmedRight (vista.getScrollBarThickness()));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("Nome", c.nome, juce::Justification::centredLeft);
        g.drawText ("Tipo", c.tipo, juce::Justification::centredLeft);
        g.drawText ("Suona", c.barra, juce::Justification::centredLeft);

        g.setColour (colori::linea);
        g.fillRect (12, 53, getWidth() - 24, 1);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        r.removeFromTop (54);

        auto fondo = r.removeFromBottom (48).reduced (12, 10);
        su.setBounds (fondo.removeFromLeft (44));
        fondo.removeFromLeft (4);
        giu.setBounds (fondo.removeFromLeft (44));
        elimina.setBounds (fondo.removeFromRight (170));
        fondo.removeFromRight (8);
        sotto.setBounds (fondo.removeFromRight (180));

        vista.setBounds (r.reduced (12, 0));
        elenco.setSize (juce::jmax (1, vista.getMaximumVisibleWidth()), juce::jmax (1, (int) info.size() * altezzaRiga));
    }

private:
    //==========================================================================
    // L'elenco delle tracce, una riga ciascuna. Trascinando una riga la si sposta.
    class Elenco : public juce::Component
    {
    public:
        explicit Elenco (Pannello& p) : pannello (p) {}

        void paint (juce::Graphics& g) override
        {
            auto& righe = pannello.info;
            auto* selezionata = pannello.contesto.sessione.selezionata();

            for (int k = 0; k < (int) righe.size(); ++k)
            {
                auto& i = righe[(size_t) k];
                auto r = juce::Rectangle<int> (0, k * altezzaRiga, getWidth(), altezzaRiga);
                auto eSelezionata = selezionata != nullptr && selezionata->itemID == i.id;
                auto colorata = i.colore.getAlpha() > 0;
                Colonne c (r);

                if (eSelezionata)
                {
                    g.setColour (colori::superficie.brighter (0.05f));
                    g.fillRect (r);
                }

                g.setColour (colori::linea);
                g.fillRect (r.removeFromBottom (1));

                // La spunta
                auto casella = c.spunta.withSizeKeepingCentre (14, 14).toFloat();
                g.setColour (colori::secondario);
                g.drawRoundedRectangle (casella, 2.0f, 1.0f);
                if (pannello.spuntate.count (i.id.getRawID()) > 0)
                {
                    g.setColour (colori::accento);
                    g.fillRoundedRectangle (casella.reduced (3.0f), 1.0f);
                }

                g.setFont (juce::FontOptions (12.0f));
                g.setColour (colori::secondario);
                g.drawText (juce::String (k + 1), c.numero, juce::Justification::centredRight);

                // Il colore: un quadratino pieno, o vuoto se la traccia non ne ha.
                auto quadrato = c.colore.withSizeKeepingCentre (14, 14).toFloat();
                if (colorata)
                {
                    g.setColour (i.colore);
                    g.fillRoundedRectangle (quadrato, 3.0f);
                }
                else
                {
                    g.setColour (colori::linea.brighter (0.4f));
                    g.drawRoundedRectangle (quadrato, 3.0f, 1.0f);
                }

                g.setFont (juce::FontOptions (13.0f));
                g.setColour (colorata ? i.colore : eSelezionata ? colori::chiaro : colori::testo);
                g.drawText (i.nome, c.nome, juce::Justification::centredLeft, true);

                g.setFont (juce::FontOptions (11.0f));
                g.setColour (colori::secondario);
                g.drawText (nomeTipo (i.tipo), c.tipo, juce::Justification::centredLeft);

                auto barra = c.barra.withSizeKeepingCentre (c.barra.getWidth() - 8, 6);
                g.setColour (colori::fondo.brighter (0.08f));
                g.fillRect (barra);
                if (i.riempimento > 0.0)
                {
                    g.setColour (colori::accento.withAlpha (0.8f));
                    g.fillRect (barra.withWidth (juce::jmax (1, juce::roundToInt (barra.getWidth() * i.riempimento / 100.0))));
                }

                g.setColour (colori::testo);
                g.drawText (percento (i.riempimento), c.valore, juce::Justification::centredRight);
            }

            // Dove andrà la riga trascinata
            if (trascinata >= 0 && mosso)
            {
                g.setColour (colori::accento);
                g.fillRect (0, juce::jlimit (0, getHeight() - 2, destinazione * altezzaRiga - 1), getWidth(), 2);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            trascinata = -1;
            mosso = false;

            auto riga = e.y / altezzaRiga;
            if (riga < 0 || riga >= (int) pannello.info.size())
                return;

            auto& i = pannello.info[(size_t) riga];
            Colonne c (juce::Rectangle<int> (0, riga * altezzaRiga, getWidth(), altezzaRiga));

            if (c.spunta.contains (e.getPosition()))
            {
                pannello.alternaSpunta (i.id.getRawID());
                return;
            }

            pannello.contesto.esegui ("traccia_seleziona", { { "traccia", riga + 1 } });

            if (c.colore.contains (e.getPosition()) || e.mods.isPopupMenu())
            {
                pannello.menuColore (riga);
                return;
            }

            trascinata = riga;
            destinazione = riga;
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (trascinata < 0)
                return;

            mosso = mosso || e.getDistanceFromDragStart() > 4;
            destinazione = juce::jlimit (0, (int) pannello.info.size(), juce::roundToInt ((float) e.y / (float) altezzaRiga));
            setMouseCursor (mosso ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            auto da = trascinata;
            auto era = mosso;
            trascinata = -1;
            mosso = false;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            repaint();

            if (da < 0 || ! era)
                return;

            // 'destinazione' è lo spazio tra due righe; tolta la riga trascinata, quelle sotto risalgono di uno.
            auto posizione = destinazione > da ? destinazione : destinazione + 1;
            if (posizione != da + 1)
                pannello.contesto.esegui ("traccia_sposta", { { "traccia", da + 1 }, { "posizione", posizione } });
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            auto riga = e.y / altezzaRiga;
            if (riga >= 0 && riga < (int) pannello.info.size()
                 && Colonne (juce::Rectangle<int> (0, riga * altezzaRiga, getWidth(), altezzaRiga)).nome.contains (e.getPosition()))
                pannello.chiediNome (riga);
        }

    private:
        Pannello& pannello;
        int trascinata = -1, destinazione = 0;
        bool mosso = false;
    };

    //==========================================================================
    void alternaSpunta (juce::uint64 id)
    {
        if (spuntate.count (id) > 0)
            spuntate.erase (id);
        else
            spuntate.insert (id);

        aggiorna();
    }

    void spuntaSotto (int soglia)
    {
        spuntate.clear();
        for (auto& i : info)
            if (i.riempimento >= 0.0 && i.riempimento < soglia)
                spuntate.insert (i.id.getRawID());

        aggiorna();
    }

    void spostaSelezionata (int verso)
    {
        auto* t = contesto.sessione.selezionata();
        auto numero = t != nullptr ? te::getAudioTracks (contesto.sessione.edit()).indexOf (t) + 1 : 0;
        auto posizione = numero + verso;

        if (numero > 0 && posizione >= 1 && posizione <= (int) info.size())
            contesto.esegui ("traccia_sposta", { { "traccia", numero }, { "posizione", posizione } });
    }

    void menuColore (int riga)
    {
        juce::PopupMenu m;
        m.addSectionHeader ("Colore del nome");

        auto& voci = tavolozza();
        for (int k = 0; k < (int) voci.size(); ++k)
        {
            juce::PopupMenu::Item voce (voci[(size_t) k].nome);
            voce.itemID = k + 1;
            voce.colour = juce::Colour (voci[(size_t) k].argb);
            m.addItem (voce);
        }

        m.addSeparator();
        m.addItem (100, "Nessuno");

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (elenco).withMousePosition(), [this, riga] (int scelta)
        {
            if (scelta <= 0)
                return;

            auto nome = scelta == 100 ? std::string ("nessuno") : std::string (tavolozza()[(size_t) scelta - 1].nome);
            contesto.esegui ("traccia_colore", { { "traccia", riga + 1 }, { "colore", nome } });
        });
    }

    void chiediNome (int riga)
    {
        auto* finestra = new juce::AlertWindow ("Nome della traccia", {}, juce::MessageBoxIconType::NoIcon, this);
        finestra->addTextEditor ("nome", info[(size_t) riga].nome);
        finestra->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        finestra->addButton ("Annulla", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        finestra->enterModalState (true, juce::ModalCallbackFunction::create ([this, finestra, riga] (int scelta)
        {
            if (scelta == 1)
                contesto.esegui ("traccia_rinomina", { { "traccia", riga + 1 }, { "nome", utf8 (finestra->getTextEditorContents ("nome")) } });
        }), true);
    }

    void eliminaSpuntate()
    {
        json numeri = json::array();
        juce::StringArray nomi;

        for (int k = 0; k < (int) info.size(); ++k)
            if (spuntate.count (info[(size_t) k].id.getRawID()) > 0)
            {
                numeri.push_back (k + 1);
                nomi.add (info[(size_t) k].nome + "  (" + percento (info[(size_t) k].riempimento) + ")");
            }

        if (numeri.empty())
            return;

        auto domanda = "Eliminare " + juce::String ((int) numeri.size()) + (numeri.size() == 1 ? " traccia?" : " tracce?")
                       + "\n\n" + nomi.joinIntoString ("\n") + "\n\nSi annulla con Ctrl+Z; i file restano su disco.";

        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::NoIcon, "Elimina tracce", domanda, "Elimina", "Annulla", this,
                                            juce::ModalCallbackFunction::create ([this, numeri] (int scelta)
        {
            if (scelta == 1)
            {
                spuntate.clear();
                contesto.esegui ("traccia_rimuovi", { { "traccia", numeri } });
            }
        }));
    }

    ContestoUi& contesto;
    std::vector<InfoTraccia> info;
    std::set<juce::uint64> spuntate;
    double durata = 0.0;

    Elenco elenco;
    juce::Viewport vista;
    juce::TextButton su { "Su" }, giu { "Giù"_u }, elimina { "Elimina spuntate" };
    juce::ComboBox sotto;
};

//==============================================================================
FinestraTracce::FinestraTracce (ContestoUi& c, std::function<void()> f)
    : DocumentWindow ("Tracce", colori::fondo, DocumentWindow::closeButton), chiudi (std::move (f))
{
    setUsingNativeTitleBar (true);
    pannello = new Pannello (c);
    setContentOwned (pannello, true);
    setResizable (true, false);
    setResizeLimits (480, 300, 1400, 1600);
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
}

void FinestraTracce::aggiorna()
{
    pannello->aggiorna();
}

void FinestraTracce::closeButtonPressed()
{
    // La finestra non si distrugge da sé dentro il proprio gestore: lo fa chi la possiede, subito dopo.
    juce::MessageManager::callAsync ([f = chiudi] { if (f) f(); });
}
