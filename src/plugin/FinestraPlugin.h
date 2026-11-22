#pragma once

#include <JuceHeader.h>

namespace te = tracktion;

// Cosa Essenza dice al motore: come aprire la finestra di un plugin...
std::unique_ptr<te::UIBehaviour> creaInterfacciaMotore();

// ...e che i plugin si scansionano in un processo separato.
std::unique_ptr<te::EngineBehaviour> creaComportamentoMotore();
