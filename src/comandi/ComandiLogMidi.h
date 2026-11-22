#pragma once

#include "Registro.h"

class Sessione;

// midi_log: legge il log scritto da Essenza Monitor MIDI (Documenti\Essenza\Log MIDI\corrente-<n>.jsonl).
void registraComandiLogMidi (Registro&, Sessione&);
