#pragma once

#include "Registro.h"
#include "../Sessione.h"

// Piccoli aiuti condivisi dai moduli di comandi.

inline juce::String daUtf8 (const std::string& s)    { return juce::String::fromUTF8 (s.c_str()); }
inline std::string utf8 (const juce::String& s)      { return s.toStdString(); }

// Arrotonda i tempi a 3 decimali: a Claude bastano i millisecondi.
inline double sec (double s)                         { return std::round (s * 1000.0) / 1000.0; }

// Legge un percorso assoluto dagli argomenti, altrimenti ErroreComando.
juce::File percorso (const json& args, const char* chiave);

// Una traccia si indica col numero (da 1), col nome esatto o con "selezionata".
te::AudioTrack& trovaTraccia (Sessione&, const json& rif);

// Una clip si indica col numero sulla traccia (da 1, come in 'stato') o col nome esatto.
te::Clip& trovaClip (te::AudioTrack&, const json& rif);

// Il master non è una traccia: i comandi di mix e plugin lo accettano col nome "master".
bool eMaster (const json& rif);

// Fader, decibel e pan, per le tracce e per il master.
json statoVolume (te::VolumeAndPanPlugin&);

// Un interruttore nei parametri: true, false oppure "alterna".
bool nuovoStato (const json& valore, bool attuale, const char* nome);

// L'ingresso armato su una traccia, o nullptr.
te::InputDeviceInstance* ingressoArmato (te::AudioTrack&);

// Da dove registra una traccia: la scelta salvata, altrimenti le tastiere su una traccia MIDI e il primo canale sulle altre.
inline const juce::Identifier idIngresso ("essenzaIngresso"), idMonitor ("essenzaMonitor");
inline const juce::String nomeTastiere ("Tastiere");

// La tastiera della scheda Tastiera: un ingresso MIDI virtuale del motore, trattato come una tastiera vera.
inline const juce::String nomeTastieraSchermo ("Tastiera a schermo");
juce::String ingressoDellaTraccia (te::AudioTrack&);

// Se le tracce non armate suonano durante la registrazione. Si salva col progetto.
bool baseSuona (te::Edit&);
void impostaBaseSuona (te::Edit&, bool);

// Quanto dura il pre-roll, a parole. Il motore lo chiama count-in e lo tiene nelle impostazioni, non nel progetto.
std::string nomePreroll (te::Edit&);

// Metronomo e pre-roll, come li riporta 'stato'.
json statoMetronomo (te::Edit&);

// Un bus è una traccia con il ritorno di un invio: ne dà il numero per il motore, -1 se non è un bus.
int numeroBus (te::AudioTrack&);

// Gli invii di una traccia verso i bus, come li riporta 'stato'.
json statoInvii (te::AudioTrack&);

// Il motore mette qualsiasi clip su qualsiasi traccia: il tipo lo decide quello che la traccia contiene.
// "midi" se ha clip MIDI o uno strumento, "audio" se ha clip audio, "libera" se è vuota (accetta tutto), "bus" se riceve gli invii (niente clip).
std::string tipoTraccia (te::AudioTrack&);
std::string tipoClip (te::Clip&);
bool tracciaAccetta (te::AudioTrack&, const std::string& tipoDellaClip);
void richiediTipo (te::AudioTrack&, const std::string& tipoDellaClip);   // ErroreComando se non la accetta
