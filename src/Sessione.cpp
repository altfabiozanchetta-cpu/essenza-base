#include "Sessione.h"
#include "comandi/Registro.h"

Sessione::Sessione (te::Engine& e) : engine (e)
{
    nuovo (prossimoNomeLibero());
}

Sessione::~Sessione()
{
    if (editCorrente != nullptr)
    {
        editCorrente->getTransport().stop (false, true);
        editCorrente->getTransport().removeListener (this);
    }
}

juce::File Sessione::cartellaProgetti()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Essenza").getChildFile ("Progetti");
}

juce::File Sessione::cartellaImpostazioni()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Essenza").getChildFile ("Impostazioni");
}

juce::File Sessione::cartellaDati (const juce::String& nome, const juce::File& delSorgente)
{
    auto cartella = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Essenza").getChildFile (nome);

    if (cartella.isDirectory())
        return cartella;

    cartella.createDirectory();

    auto accanto = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getChildFile (nome.toLowerCase());
    auto esempi = accanto.isDirectory() ? accanto : delSorgente;

    for (auto& f : esempi.findChildFiles (juce::File::findFiles, false, "*.json"))
        f.copyFileTo (cartella.getChildFile (f.getFileName()));

    return cartella;
}

juce::File Sessione::prossimoNomeLibero() const
{
    auto cartella = cartellaProgetti();
    for (int n = 1;; ++n)
    {
        auto f = cartella.getChildFile ("Senza titolo " + juce::String (n) + estensione);
        if (! f.exists())
            return f;
    }
}

juce::File Sessione::file() const
{
    return te::EditFileOperations (*editCorrente).getEditFile();
}

te::AudioTrack* Sessione::selezionata() const
{
    auto tracce = te::getAudioTracks (*editCorrente);

    for (auto* t : tracce)
        if (t->itemID == idSelezionata)
            return t;

    return tracce.getFirst();
}

void Sessione::seleziona (te::AudioTrack& t)
{
    idSelezionata = t.itemID;
    sendChangeMessage();
}

void Sessione::nuovo (const juce::File& f)
{
    imposta (te::createEmptyEdit (engine, f.withFileExtension (estensione)));

    // Il motore crea una traccia "Track 1": la teniamo, ma con un nome nostro.
    for (auto* t : te::getAudioTracks (*editCorrente))
        t->setName ("Traccia " + juce::String (te::getAudioTracks (*editCorrente).indexOf (t) + 1));

    // Il motore parte a -3 dB: a 0 quello che si vede sulle tracce è quello che esce.
    editCorrente->getMasterVolumePlugin()->setVolumeDb (0.0f);

    editCorrente->resetChangedStatus();
}

void Sessione::apri (const juce::File& f)
{
    if (! f.existsAsFile())
        throw ErroreComando ("il file non esiste: " + f.getFullPathName().toStdString());

    imposta (te::loadEditFromFile (engine, f));
}

void Sessione::salva (const juce::File& comeNuovo)
{
    // Durante una registrazione le tracce di base possono essere mute solo per il momento: non vanno scritte così.
    if (editCorrente->getTransport().isRecording())
        throw ErroreComando ("ferma prima la registrazione");

    te::EditFileOperations op (*editCorrente);
    auto destinazione = comeNuovo == juce::File() ? op.getEditFile() : comeNuovo.withFileExtension (estensione);

    if (! destinazione.getParentDirectory().createDirectory())
        throw ErroreComando ("impossibile creare la cartella " + destinazione.getParentDirectory().getFullPathName().toStdString());

    bool ok = destinazione == op.getEditFile() ? op.save (false, true, false)
                                               : op.saveAs (destinazione, true);
    if (! ok)
        throw ErroreComando ("salvataggio non riuscito: " + destinazione.getFullPathName().toStdString());

    // saveAs scrive il file ma non cambia il file di lavoro dell'Edit: da qui in poi si salva sul nuovo.
    editCorrente->editFileRetriever = [destinazione] { return destinazione; };
    sendChangeMessage();
}

void Sessione::imposta (std::unique_ptr<te::Edit> nuovoEdit)
{
    if (nuovoEdit == nullptr)
        throw ErroreComando ("impossibile creare o leggere il progetto");

    if (editCorrente != nullptr)
    {
        editCorrente->getTransport().stop (false, true);
        editCorrente->getTransport().removeListener (this);
    }

    editCorrente = std::move (nuovoEdit);
    idSelezionata = {};
    editCorrente->getTransport().addListener (this);
    editCorrente->getTransport().ensureContextAllocated();
    sendChangeMessage();
}

void Sessione::recordingFinished (te::InputDeviceInstance&, te::EditItemID, const juce::ReferenceCountedArray<te::Clip>& clip)
{
    auto giro = editCorrente->getTransport().getLoopRange().getLength().inSeconds();

    for (int n = 0; n < clip.size(); ++n)
    {
        auto* w = dynamic_cast<te::WaveAudioClip*> (clip.getObjectPointer (n));
        if (w == nullptr || ! w->hasAnyTakes())
            continue;

        // Le prese in ordine, senza doppioni: il motore aggiunge in fondo di nuovo il primo giro.
        juce::Array<juce::File> prese;
        auto albero = w->state.getChildWithName (te::IDs::TAKES);
        for (int i = 0; i < albero.getNumChildren(); ++i)
            prese.addIfNotAlreadyThere (te::SourceFileReference::findFileFromString (*editCorrente,
                                                                                    albero.getChild (i).getProperty (te::IDs::source).toString()));

        auto scelta = prese.isEmpty() ? juce::File() : prese.getFirst();
        for (int i = prese.size(); --i >= 1;)
            if (te::AudioFile (engine, prese[i]).getLength() >= giro - 0.1)
            {
                scelta = prese[i];
                break;
            }

        // Le prese restano sul disco; la clip ne ha una sola, perché altro non si saprebbe scegliere.
        w->clearTakes();
        if (scelta.existsAsFile() && scelta != w->getSourceFileReference().getFile())
            w->getSourceFileReference().setToDirectFileReference (scelta, true);
    }
}
