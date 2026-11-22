#pragma once

#include "Registro.h"
#include "../Sessione.h"

// Tiene un misuratore su ogni traccia: i picchi si accumulano finché qualcuno non li legge.
class Misuratori : private juce::Timer
{
public:
    explicit Misuratori (Sessione&);
    ~Misuratori() override;

    // Picco in dB di ogni traccia e del master dall'ultima lettura.
    json leggi();

private:
    void timerCallback() override;
    void agganciaMaster();

    struct Voce
    {
        juce::WeakReference<te::LevelMeasurer> misuratore;
        std::unique_ptr<te::LevelMeasurer::Client> cliente;
    };

    Sessione& sessione;
    std::map<juce::uint64, Voce> voci;

    juce::WeakReference<te::LevelMeasurer> misuratoreMaster;
    te::LevelMeasurer::Client clienteMaster;
};

// Volume, pan, mute, solo e lettura dei livelli.
void registraComandiMix (Registro&, Sessione&, Misuratori&);
