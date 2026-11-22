#include "Aiuti.h"

juce::File percorso (const json& args, const char* chiave)
{
    auto p = daUtf8 (args.at (chiave).get<std::string>()).trim().unquoted();
    if (! juce::File::isAbsolutePath (p))
        throw ErroreComando (std::string ("il percorso deve essere assoluto: ") + utf8 (p));
    return juce::File (p);
}

te::AudioTrack& trovaTraccia (Sessione& s, const json& rif)
{
    auto tracce = te::getAudioTracks (s.edit());

    if (rif.is_number_integer())
    {
        auto n = rif.get<int>();
        if (n < 1 || n > tracce.size())
            throw ErroreComando ("non esiste la traccia " + std::to_string (n) + " (ce ne sono "
                                 + std::to_string (tracce.size()) + ")");
        return *tracce[n - 1];
    }

    if (rif.is_string())
    {
        auto nome = daUtf8 (rif.get<std::string>());

        if (nome == "selezionata")
        {
            if (auto* t = s.selezionata())
                return *t;

            throw ErroreComando ("il progetto non ha tracce");
        }

        te::AudioTrack* trovata = nullptr;
        int quante = 0;

        for (auto* t : tracce)
        {
            if (t->getName() == nome)
            {
                if (trovata == nullptr)
                    trovata = t;
                ++quante;
            }
        }

        if (quante > 1)
            throw ErroreComando ("ci sono " + std::to_string (quante) + " tracce chiamate '"
                                 + rif.get<std::string>() + "': indica il numero");

        if (trovata == nullptr)
            throw ErroreComando ("nessuna traccia si chiama '" + rif.get<std::string>() + "'");

        return *trovata;
    }

    throw ErroreComando ("'traccia' deve essere un numero (da 1) o un nome");
}

te::Clip& trovaClip (te::AudioTrack& t, const json& rif)
{
    auto clip = t.getClips();

    if (rif.is_number_integer())
    {
        auto n = rif.get<int>();
        if (n < 1 || n > clip.size())
            throw ErroreComando ("la traccia '" + utf8 (t.getName()) + "' non ha la clip " + std::to_string (n)
                                 + " (ne ha " + std::to_string (clip.size()) + ")");
        return *clip[n - 1];
    }

    auto nome = daUtf8 (rif.get<std::string>());
    for (auto* c : clip)
        if (c->getName() == nome)
            return *c;

    throw ErroreComando ("sulla traccia '" + utf8 (t.getName()) + "' non c'è la clip '" + utf8 (nome) + "'");
}

bool eMaster (const json& rif)
{
    return rif.is_string() && rif.get<std::string>() == "master";
}

json statoVolume (te::VolumeAndPanPlugin& v)
{
    return { { "volume", std::round ((double) v.getSliderPos() * 1000.0) / 1000.0 },
             { "volume_db", std::round ((double) v.getVolumeDb() * 10.0) / 10.0 },
             { "pan", std::round ((double) v.getPan() * 100.0) / 100.0 } };
}

bool nuovoStato (const json& valore, bool attuale, const char* nome)
{
    if (valore.is_boolean())
        return valore.get<bool>();

    if (valore.is_string() && valore.get<std::string>() == "alterna")
        return ! attuale;

    throw ErroreComando (std::string ("'") + nome + "' deve essere true, false oppure \"alterna\"");
}

te::InputDeviceInstance* ingressoArmato (te::AudioTrack& t)
{
    for (auto* i : t.edit.getAllInputDevices())
        if (i->isRecordingEnabled (t.itemID))
            return i;

    return nullptr;
}

juce::String ingressoDellaTraccia (te::AudioTrack& t)
{
    auto scelto = t.state.getProperty (idIngresso).toString();

    if (scelto.isNotEmpty())
        return scelto;

    if (tipoTraccia (t) == "midi")
        return nomeTastiere;

    for (auto* i : t.edit.getAllInputDevices())
        if (i->getInputDevice().getDeviceType() == te::InputDevice::waveDevice && i->getInputDevice().isEnabled())
            return i->getInputDevice().getName();

    return {};
}

namespace
{
    const juce::Identifier idBaseSuona ("essenzaBaseSuona");
}

bool baseSuona (te::Edit& edit)
{
    return edit.state.getProperty (idBaseSuona, true);
}

void impostaBaseSuona (te::Edit& edit, bool suona)
{
    edit.state.setProperty (idBaseSuona, suona, nullptr);
}

std::string nomePreroll (te::Edit& edit)
{
    switch (edit.getCountInMode())
    {
        case te::Edit::CountIn::oneBeat:    return "1 battito";
        case te::Edit::CountIn::twoBeat:    return "2 battiti";
        case te::Edit::CountIn::oneBar:     return "1 misura";
        case te::Edit::CountIn::twoBar:     return "2 misure";
        default:                            return "nessuno";
    }
}

json statoMetronomo (te::Edit& edit)
{
    return { { "attivo", edit.clickTrackEnabled.get() },
             { "solo_in_registrazione", edit.clickTrackRecordingOnly.get() },
             { "volume", std::round ((double) edit.getClickTrackVolume() * 100.0) / 100.0 },
             { "preroll", nomePreroll (edit) },
             { "preroll_attivo", edit.getCountInMode() != te::Edit::CountIn::none } };
}

std::string tipoClip (te::Clip& c)
{
    return dynamic_cast<te::MidiClip*> (&c) != nullptr ? "midi" : "audio";
}

int numeroBus (te::AudioTrack& t)
{
    for (auto* p : t.pluginList)
        if (auto* ritorno = dynamic_cast<te::AuxReturnPlugin*> (p))
            return ritorno->busNumber;

    return -1;
}

json statoInvii (te::AudioTrack& t)
{
    json invii = json::array();

    for (auto* p : t.pluginList)
        if (auto* invio = dynamic_cast<te::AuxSendPlugin*> (p))
        {
            juce::String nome;

            for (auto* altra : te::getAudioTracks (t.edit))
                if (numeroBus (*altra) == invio->getBusNumber())
                    nome = altra->getName();

            invii.push_back ({ { "bus", utf8 (nome) }, { "volume_db", std::round ((double) invio->getGainDb() * 10.0) / 10.0 }, { "muto", invio->isMute() } });
        }

    return invii;
}

std::string tipoTraccia (te::AudioTrack& t)
{
    if (numeroBus (t) >= 0)
        return "bus";

    for (auto* c : t.getClips())
        if (tipoClip (*c) == "midi")
            return "midi";

    for (auto* p : t.pluginList.getPlugins())
        if (p->isSynth())
            return "midi";

    return t.getClips().isEmpty() ? "libera" : "audio";
}

bool tracciaAccetta (te::AudioTrack& t, const std::string& tipoDellaClip)
{
    auto tipo = tipoTraccia (t);
    return tipo == "libera" || tipo == tipoDellaClip;
}

void richiediTipo (te::AudioTrack& t, const std::string& tipoDellaClip)
{
    if (numeroBus (t) >= 0)
        throw ErroreComando ("'" + utf8 (t.getName()) + "' è un bus: riceve gli invii, non clip né registrazioni");

    if (! tracciaAccetta (t, tipoDellaClip))
        throw ErroreComando ("la traccia '" + utf8 (t.getName()) + "' è " + (tipoDellaClip == "midi" ? "audio" : "MIDI")
                             + ": una clip " + (tipoDellaClip == "midi" ? "MIDI" : "audio") + " va su una traccia "
                             + (tipoDellaClip == "midi" ? "MIDI" : "audio") + " o vuota");
}
