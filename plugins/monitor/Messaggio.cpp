#include "Messaggio.h"

using namespace essenza;

namespace monitor
{
    Tipo tipoDi (const Evento& e)
    {
        if (e.lunghezza <= 0)
            return Tipo::sistema;

        auto stato = e.dati[0];

        if (stato < 0xf0)
        {
            switch (stato & 0xf0)
            {
                case 0x80: return Tipo::notaOff;
                case 0x90: return (e.lunghezza > 2 && e.dati[2] == 0) ? Tipo::notaOff : Tipo::notaOn;
                case 0xa0: return Tipo::pressionePoli;
                case 0xb0: return Tipo::cc;
                case 0xc0: return Tipo::programma;
                case 0xd0: return Tipo::aftertouch;
                case 0xe0: return Tipo::pitchBend;
                default:   return Tipo::sistema;
            }
        }

        switch (stato)
        {
            case 0xf0: return Tipo::sysex;
            case 0xf8: return Tipo::clock;
            case 0xfa: return Tipo::start;
            case 0xfb: return Tipo::continua;
            case 0xfc: return Tipo::stop;
            case 0xfe: return Tipo::sensing;
            default:   return Tipo::sistema;
        }
    }

    int canaleDi (const Evento& e)
    {
        return (e.lunghezza > 0 && e.dati[0] < 0xf0) ? (e.dati[0] & 0x0f) + 1 : 0;
    }

    const char* chiave (Tipo t)
    {
        switch (t)
        {
            case Tipo::notaOn:        return "nota_on";
            case Tipo::notaOff:       return "nota_off";
            case Tipo::cc:            return "cc";
            case Tipo::pitchBend:     return "pitch_bend";
            case Tipo::aftertouch:    return "aftertouch";
            case Tipo::pressionePoli: return "aftertouch_poli";
            case Tipo::programma:     return "program_change";
            case Tipo::sysex:         return "sysex";
            case Tipo::clock:         return "clock";
            case Tipo::start:         return "start";
            case Tipo::stop:          return "stop";
            case Tipo::continua:      return "continue";
            case Tipo::sensing:       return "active_sensing";
            case Tipo::sistema:
            case Tipo::numero:        break;
        }
        return "sistema";
    }

    juce::String sigla (Tipo t)
    {
        switch (t)
        {
            case Tipo::notaOn:        return "NOTE ON";
            case Tipo::notaOff:       return "NOTE OFF";
            case Tipo::cc:            return "CC";
            case Tipo::pitchBend:     return "PITCH";
            case Tipo::aftertouch:    return "AFTERT";
            case Tipo::pressionePoli: return "POLY AT";
            case Tipo::programma:     return "PROGRAM";
            case Tipo::sysex:         return "SYSEX";
            case Tipo::clock:         return "CLOCK";
            case Tipo::start:         return "START";
            case Tipo::stop:          return "STOP";
            case Tipo::continua:      return "CONTINUE";
            case Tipo::sensing:       return "SENSING";
            case Tipo::sistema:
            case Tipo::numero:        break;
        }
        return "SISTEMA";
    }

    juce::String nomeNota (int nota)
    {
        return juce::MidiMessage::getMidiNoteName (nota, true, true, 4);
    }

    juce::String nomeCc (int n)
    {
        switch (n)
        {
            case 0:   return "Banco MSB";
            case 1:   return "Modulazione";
            case 2:   return "Fiato";
            case 4:   return "Pedale";
            case 5:   return "Tempo portamento";
            case 6:   return "Data entry";
            case 7:   return "Volume";
            case 8:   return "Bilanciamento";
            case 10:  return "Pan";
            case 11:  return "Espressione";
            case 32:  return "Banco LSB";
            case 64:  return "Sustain";
            case 65:  return "Portamento";
            case 66:  return "Sostenuto";
            case 67:  return "Pedale piano";
            case 68:  return "Legato";
            case 71:  return "Risonanza";
            case 72:  return "Rilascio";
            case 73:  return "Attacco";
            case 74:  return "Taglio";
            case 84:  return "Controllo portamento";
            case 91:  return "Riverbero";
            case 93:  return "Chorus";
            case 98:  return "NRPN LSB";
            case 99:  return "NRPN MSB";
            case 100: return "RPN LSB";
            case 101: return "RPN MSB";
            case 120: return "Tutto il suono spento";
            case 121: return "Reset controlli";
            case 122: return "Controllo locale";
            case 123: return "Tutte le note spente";
            default:  return {};
        }
    }

    juce::String esadecimale (const Evento& e)
    {
        juce::String s;
        auto n = juce::jmin (e.lunghezza, Evento::maxByte);

        for (int i = 0; i < n; ++i)
            s << (i > 0 ? " " : "") << juce::String::toHexString (e.dati[i]).paddedLeft ('0', 2).toUpperCase();

        if (e.lunghezza > Evento::maxByte)
            s << " ..";
        return s;
    }

    namespace
    {
        int d1 (const Evento& e)    { return e.lunghezza > 1 ? e.dati[1] & 0x7f : 0; }
        int d2 (const Evento& e)    { return e.lunghezza > 2 ? e.dati[2] & 0x7f : 0; }
        int bend (const Evento& e)  { return (d1 (e) | (d2 (e) << 7)) - 8192; }
    }

    juce::String valore (const Evento& e)
    {
        switch (tipoDi (e))
        {
            case Tipo::notaOn:
            case Tipo::notaOff:       return nomeNota (d1 (e)).paddedRight (' ', 5) + "vel " + juce::String (d2 (e));
            case Tipo::pressionePoli: return nomeNota (d1 (e)).paddedRight (' ', 5) + "pressione " + juce::String (d2 (e));
            case Tipo::cc:
            {
                auto nome = nomeCc (d1 (e));
                return (nome.isEmpty() ? "CC " + juce::String (d1 (e)) : nome + " (" + juce::String (d1 (e)) + ")")
                       + " = " + juce::String (d2 (e));
            }
            case Tipo::pitchBend:
            {
                auto b = bend (e);
                return (b > 0 ? "+" : "") + juce::String (b) + "  (" + numero (b / 81.92, 1) + " %)";
            }
            case Tipo::aftertouch:    return "pressione " + juce::String (d1 (e));
            case Tipo::programma:     return "programma " + juce::String (d1 (e));
            case Tipo::sysex:         return juce::String (e.lunghezza) + " byte";
            case Tipo::sistema:
                if (e.dati[0] == 0xf2)
                    return "posizione " + juce::String (d1 (e) | (d2 (e) << 7)) + " sedicesimi";
                if (e.dati[0] == 0xf3)
                    return "brano " + juce::String (d1 (e));
                if (e.dati[0] == 0xf1)
                    return "MTC " + juce::String (d1 (e));
                return {};
            case Tipo::clock:
            case Tipo::start:
            case Tipo::stop:
            case Tipo::continua:
            case Tipo::sensing:
            case Tipo::numero:        break;
        }
        return {};
    }

    juce::String battutaBattito (const Evento& e)
    {
        if (! e.haPpq || ! e.haMisura || e.numeratore <= 0 || e.denominatore <= 0)
            return {};

        auto battitiPerQuarto = e.denominatore / 4.0;
        auto battuta = juce::roundToInt (e.ppqBattuta * battitiPerQuarto / e.numeratore);
        auto battiti = (e.ppq - e.ppqBattuta) * battitiPerQuarto;

        if (battiti < 0.0)
            battiti = 0.0;

        battuta += (int) (battiti / e.numeratore);
        battiti = std::fmod (battiti, (double) e.numeratore);

        return juce::String (battuta + 1) + ":" + numero (battiti + 1.0, 2);
    }

    juce::String ora (const Evento& e)
    {
        auto ms = (juce::int64) e.ora;
        return juce::Time (ms).formatted ("%H:%M:%S") + "." + juce::String (ms % 1000).paddedLeft ('0', 3);
    }

    namespace
    {
        juce::String testoJson (const juce::String& s)
        {
            return "\"" + s.replace ("\\", "\\\\").replace ("\"", "\\\"") + "\"";
        }

        juce::String decimali (double v, int n)
        {
            return juce::String (v, n);
        }
    }

    juce::String rigaJson (const Evento& e, juce::int64 n)
    {
        auto t = tipoDi (e);
        auto ms = (juce::int64) e.ora;
        juce::String s;

        s << "{\"n\":" << n
          << ",\"ora\":" << testoJson (juce::Time (ms).toISO8601 (true))
          << ",\"ms\":" << ms
          << ",\"t\":" << (e.haTempo ? decimali (e.secondi, 4) : "null");

        auto bb = battutaBattito (e);
        if (bb.isNotEmpty())
            s << ",\"bb\":" << testoJson (bb.replaceCharacter (',', '.'));

        s << ",\"moto\":" << (e.inMoto ? "true" : "false")
          << ",\"tipo\":\"" << chiave (t) << "\"";

        if (auto c = canaleDi (e); c > 0)
            s << ",\"ch\":" << c;

        switch (t)
        {
            case Tipo::notaOn:
            case Tipo::notaOff:       s << ",\"nota\":" << d1 (e) << ",\"nome\":" << testoJson (nomeNota (d1 (e))) << ",\"vel\":" << d2 (e); break;
            case Tipo::pressionePoli: s << ",\"nota\":" << d1 (e) << ",\"nome\":" << testoJson (nomeNota (d1 (e))) << ",\"val\":" << d2 (e); break;
            case Tipo::cc:            s << ",\"cc\":" << d1 (e) << ",\"val\":" << d2 (e);
                                      if (nomeCc (d1 (e)).isNotEmpty()) s << ",\"nome\":" << testoJson (nomeCc (d1 (e)));
                                      break;
            case Tipo::pitchBend:     s << ",\"val\":" << bend (e); break;
            case Tipo::aftertouch:
            case Tipo::programma:     s << ",\"val\":" << d1 (e); break;
            case Tipo::sysex:         s << ",\"lunghezza\":" << e.lunghezza; break;
            case Tipo::clock:
            case Tipo::start:
            case Tipo::stop:
            case Tipo::continua:
            case Tipo::sensing:
            case Tipo::sistema:
            case Tipo::numero:        break;
        }

        s << ",\"dati\":" << testoJson (esadecimale (e))
          << ",\"testo\":" << testoJson (valore (e).trim()) << "}";
        return s;
    }

    juce::String intestazioneCsv()
    {
        return "n;ora;tempo_s;battuta;canale;tipo;dati;valore";
    }

    juce::String rigaCsv (const Evento& e, juce::int64 n)
    {
        auto c = canaleDi (e);
        return juce::String (n) + ";" + ora (e) + ";" + (e.haTempo ? numero (e.secondi, 4) : juce::String()) + ";"
               + battutaBattito (e) + ";" + (c > 0 ? juce::String (c) : juce::String()) + ";" + chiave (tipoDi (e)) + ";"
               + esadecimale (e) + ";" + valore (e).trim().replace (";", ",");
    }

    juce::String rigaTesto (const Evento& e)
    {
        auto c = canaleDi (e);
        return ora (e) + "  " + (e.haTempo ? numero (e.secondi, 3) : juce::String ("-")).paddedLeft (' ', 9) + "  "
               + battutaBattito (e).paddedRight (' ', 9) + "  " + (c > 0 ? juce::String (c) : juce::String ("-")).paddedLeft (' ', 2) + "  "
               + sigla (tipoDi (e)).paddedRight (' ', 9) + "  " + esadecimale (e).paddedRight (' ', 10) + "  " + valore (e);
    }

    juce::Colour colore (Tipo t)
    {
        switch (t)
        {
            case Tipo::notaOn:        return colori::accento;
            case Tipo::notaOff:       return colori::accento.withMultipliedBrightness (0.62f);
            case Tipo::pressionePoli: return juce::Colour (0xffd4b06a);
            case Tipo::cc:            return juce::Colour (0xff86d19a);   // verde fosforo
            case Tipo::pitchBend:
            case Tipo::aftertouch:    return juce::Colour (0xff6fc6cc);   // ciano
            case Tipo::programma:     return colori::chiaro;
            case Tipo::sysex:         return juce::Colour (0xffc08fb0);
            case Tipo::start:
            case Tipo::stop:
            case Tipo::continua:      return juce::Colour (0xffb9c98a);
            case Tipo::clock:
            case Tipo::sensing:
            case Tipo::sistema:
            case Tipo::numero:        break;
        }
        return colori::secondario;
    }
}
