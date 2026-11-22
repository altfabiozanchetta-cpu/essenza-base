#pragma once

#include "Registro.h"
#include "../Sessione.h"

class MappeMidi;

// Se la base non deve suonare, le tracce non armate restano mute per la durata della registrazione.
// Il motore si può fermare da più strade (registra, trasporto, superfici): per questo il ripristino controlla da solo.
class BaseInRegistrazione : private juce::Timer
{
public:
    explicit BaseInRegistrazione (Sessione& s) : sessione (s)    { startTimerHz (5); }
    ~BaseInRegistrazione() override                              { stopTimer(); }

    void taci();
    void ripristina();

private:
    void timerCallback() override;

    Sessione& sessione;
    te::Edit* editDelleMute = nullptr;
    std::vector<te::EditItemID> mute;
};

// Ingressi, arm, registrazione ed esportazione del mix.
void registraComandiRegistrazione (Registro&, Sessione&, MappeMidi&, BaseInRegistrazione&);
