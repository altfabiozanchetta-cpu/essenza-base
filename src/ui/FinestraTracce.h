#pragma once

#include "VistaTracce.h"

// La finestra Tracce, a parte dalla timeline: ordine, nome, colore e quanto suona ogni traccia, con l'eliminazione di quelle
// quasi vuote. Legge l'Edit in aggiorna() e cambia il progetto solo con i comandi, come il resto dell'interfaccia.
class FinestraTracce : public juce::DocumentWindow
{
public:
    // 'chiudi' viene chiamata quando Fabio chiude la finestra: chi la possiede la distrugge.
    FinestraTracce (ContestoUi&, std::function<void()> chiudi);

    void aggiorna();

private:
    class Pannello;

    void closeButtonPressed() override;

    Pannello* pannello = nullptr;   // contenuto della finestra, che lo possiede
    std::function<void()> chiudi;
};
