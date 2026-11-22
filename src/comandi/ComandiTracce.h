#pragma once

#include "Registro.h"
#include "../Sessione.h"

// Gestione delle tracce: ordine, colore, quanto suonano. La finestra Tracce legge da qui e cambia il progetto solo con i comandi.

void registraComandiTracce (Registro&, Sessione&);

// I colori che una traccia può avere: pochi, scelti per stare bene sul fondo scuro.
struct VoceTavolozza
{
    const char* nome;
    juce::uint32 argb;
};

const std::vector<VoceTavolozza>& tavolozza();
std::string nomeColore (juce::Colour);   // "" se la traccia non ha colore

// Quanto suona ogni traccia, in % del brano (da 0 alla fine dell'ultima clip). -1 se la traccia non ha clip.
struct InfoTraccia
{
    te::EditItemID id;
    juce::String nome;
    juce::Colour colore;
    std::string tipo;
    double riempimento = -1.0;
};

std::vector<InfoTraccia> infoTracce (Sessione&);
