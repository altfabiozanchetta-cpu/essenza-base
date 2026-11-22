#pragma once

#include "Registro.h"
#include "../Sessione.h"

class MappeMidi;

// Clip e note MIDI, traccia selezionata, dispositivi e mappe MIDI -> comandi.
void registraComandiMidi (Registro&, Sessione&, MappeMidi&);
