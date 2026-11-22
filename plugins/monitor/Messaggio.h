#pragma once

#include "../comune/Essenza.h"

namespace monitor
{
    // Un messaggio MIDI come lo copia il thread audio: dimensione fissa, niente allocazioni.
    struct Evento
    {
        static constexpr int maxByte = 24;   // del SysEx si tengono i primi byte e la lunghezza

        double ora = 0.0;            // millisecondi dal 1970, orologio del PC
        double secondi = 0.0;        // posizione del trasporto
        double ppq = 0.0, ppqBattuta = 0.0;
        int numeratore = 4, denominatore = 4;
        bool haTempo = false, haPpq = false, haMisura = false, inMoto = false;
        int lunghezza = 0;
        juce::uint8 dati[maxByte] {};
    };

    enum class Tipo
    {
        notaOn, notaOff, cc, pitchBend, aftertouch, pressionePoli, programma,
        sysex, clock, start, stop, continua, sensing, sistema,
        numero
    };

    inline constexpr int numeroTipi = (int) Tipo::numero;

    Tipo tipoDi (const Evento&);
    int canaleDi (const Evento&);                     // 1-16, 0 per i messaggi di sistema

    const char* chiave (Tipo);                        // "nota_on", "cc"... (nei file e per midi_log)
    juce::String sigla (Tipo);                        // "NOTE ON", "CC"... (sullo schermo)

    juce::String nomeNota (int nota);                 // C4 = 60, come in midi_note_leggi
    juce::String nomeCc (int numero);                 // il nome dei controlli più comuni, vuoto per gli altri
    juce::String esadecimale (const Evento&);         // "90 3C 64"
    juce::String valore (const Evento&);              // leggibile: "C4  vel 100", "Volume = 100"
    juce::String battutaBattito (const Evento&);      // "5:3.25" o vuoto se l'host non dà il tempo
    juce::String ora (const Evento&);                 // "10:22:01.123"

    // Una riga del log corrente (JSON su una riga) e del CSV.
    juce::String rigaJson (const Evento&, juce::int64 numero);
    juce::String intestazioneCsv();
    juce::String rigaCsv (const Evento&, juce::int64 numero);
    juce::String rigaTesto (const Evento&);

    // Colore della riga per tipo, sobrio: ambra per le note, fosforo per i controlli, ciano per le curve.
    juce::Colour colore (Tipo);
}
