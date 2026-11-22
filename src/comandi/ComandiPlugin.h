#pragma once

#include "Registro.h"
#include "../Sessione.h"

class ScansionePlugin;

void registraComandiPlugin (Registro&, Sessione&, ScansionePlugin&);

// I plugin di una catena, come li vede 'stato' (senza volume e misuratore, che ci sono sempre).
json pluginDellaCatena (te::PluginList&);

// I parametri automatizzati di una catena, con quanti punti hanno.
json automazioneDellaCatena (te::PluginList&);
