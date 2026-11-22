#include <JuceHeader.h>
#include "Finestra.h"
#include "Sessione.h"
#include "comandi/ComandiBase.h"
#include "comandi/ComandiClip.h"
#include "comandi/ComandiLogMidi.h"
#include "comandi/ComandiMidi.h"
#include "comandi/ComandiMix.h"
#include "comandi/ComandiPlugin.h"
#include "comandi/ComandiRegistrazione.h"
#include "comandi/ComandiTracce.h"
#include "midi/MappeMidi.h"
#include "mcp/ServerMcp.h"
#include "plugin/FinestraPlugin.h"
#include "plugin/ScansionePlugin.h"

namespace
{
    class Impostazioni : public te::PropertyStorage
    {
    public:
        using te::PropertyStorage::PropertyStorage;

        juce::File getAppPrefsFolder() override
        {
            auto cartella = Sessione::cartellaImpostazioni();
            cartella.createDirectory();
            return cartella;
        }
    };

    // Una volta sola: i file che stavano in AppData si copiano, gli originali restano dove sono.
    void portaImpostazioniDaAppData()
    {
        auto vecchia = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Essenza");
        auto nuova = Sessione::cartellaImpostazioni();
        nuova.createDirectory();

        for (auto* nome : { "Settings.xml", "preferiti.json" })
            if (! nuova.getChildFile (nome).exists())
                vecchia.getChildFile (nome).copyFileTo (nuova.getChildFile (nome));
    }
}

class Applicazione : public juce::JUCEApplication
{
public:
    static constexpr int portaMcp = 7777;

    const juce::String getApplicationName() override    { return ProjectInfo::projectName; }
    const juce::String getApplicationVersion() override { return ProjectInfo::versionString; }

    // La scansione dei plugin rilancia Essenza come processo figlio: quello deve poter partire.
    bool moreThanOneInstanceAllowed() override          { return getCommandLineParameters().contains ("PluginScan"); }

    void initialise (const juce::String& parametri) override
    {
        if (te::PluginManager::startChildProcessPluginScan (parametri))
            return;

        juce::LookAndFeel::setDefaultLookAndFeel (&stile);

        portaImpostazioniDaAppData();

        engine = std::make_unique<te::Engine> (std::make_unique<Impostazioni> (getApplicationName()), creaInterfacciaMotore(), creaComportamentoMotore());
        sessione = std::make_unique<Sessione> (*engine);
        scansione = std::make_unique<ScansionePlugin> (*engine);

        registraComandiBase (registro, *sessione);
        registraComandiPlugin (registro, *sessione, *scansione);
        registraComandiClip (registro, *sessione);
        registraComandiTracce (registro, *sessione);

        misuratori = std::make_unique<Misuratori> (*sessione);
        registraComandiMix (registro, *sessione, *misuratori);

        mappe = std::make_unique<MappeMidi> (registro, *sessione, Sessione::cartellaDati ("Mappe", juce::File (ESSENZA_CARTELLA_MAPPE)));
        registraComandiMidi (registro, *sessione, *mappe);
        registraComandiLogMidi (registro, *sessione);
        baseInRegistrazione = std::make_unique<BaseInRegistrazione> (*sessione);
        registraComandiRegistrazione (registro, *sessione, *mappe, *baseInRegistrazione);
        mappe->carica();
        registro.primaEsecuzione = [this] { sessione->edit().getUndoManager().beginNewTransaction(); };
        registro.dopoEsecuzione = [this] (const std::string&) { sessione->sendChangeMessage(); };

        mcp = std::make_unique<ServerMcp> (registro, portaMcp);
        mcp->avvia();

        finestra = std::make_unique<FinestraPrincipale> (*engine, *sessione, *mcp, *scansione, registro, *this);

        // Al primo avvio non si conosce nessun plugin: la ricerca parte da sola, in sottofondo.
        if (engine->getPluginManager().knownPluginList.getNumTypes() == 0)
        {
            try                             { registro.esegui ("plugin_scansiona", json::object()); }
            catch (const std::exception&)   {}
        }
    }

    void shutdown() override
    {
        mcp = nullptr;
        finestra = nullptr;
        mappe = nullptr;
        baseInRegistrazione = nullptr;
        misuratori = nullptr;
        scansione = nullptr;
        sessione = nullptr;
        engine = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

private:
    class FinestraPrincipale : public juce::DocumentWindow
    {
    public:
        FinestraPrincipale (te::Engine& e, Sessione& s, ServerMcp& m, ScansionePlugin& p, Registro& r, juce::JUCEApplication& a)
            : DocumentWindow ("Essenza Base", colori::fondo, DocumentWindow::allButtons), contenuto (new Finestra (e, s, m, p, r)), app (a)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (contenuto, true);
            setResizable (true, false);
            setResizeLimits (900, 560, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override
        {
            if (contenuto->confermaUscitaDalProgetto())
                app.systemRequestedQuit();
        }

    private:
        Finestra* contenuto;    // di proprietà della finestra (setContentOwned)
        juce::JUCEApplication& app;
    };

    StileZen stile;
    std::unique_ptr<te::Engine> engine;
    std::unique_ptr<Sessione> sessione;
    std::unique_ptr<ScansionePlugin> scansione;
    std::unique_ptr<Misuratori> misuratori;
    std::unique_ptr<MappeMidi> mappe;
    std::unique_ptr<BaseInRegistrazione> baseInRegistrazione;
    Registro registro;
    std::unique_ptr<ServerMcp> mcp;
    std::unique_ptr<FinestraPrincipale> finestra;
};

START_JUCE_APPLICATION (Applicazione)
