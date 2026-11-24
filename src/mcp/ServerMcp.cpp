// httplib va incluso prima di JUCE: deve essere il primo a includere winsock2.h
#include <httplib.h>

#include "ServerMcp.h"
#include "../comandi/Registro.h"

#include <JuceHeader.h>

#include <chrono>
#include <future>
#include <regex>

namespace
{
    const char* versioniSupportate[] = { "2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05" };

    const char* istruzioni =
        "Essenza Base è una DAW (registrazione e mix) aperta sul PC dell'utente. Ogni strumento è un comando della DAW: lo stesso che usano "
        "l'interfaccia e le superfici MIDI. Rispondi in italiano, con frasi semplici. Le tracce si indicano col numero (da 1) o col nome; i tempi sono in "
        "secondi; i percorsi dei file devono essere assoluti. Usa 'stato' per sapere cosa c'è nel progetto prima "
        "di modificarlo. Le modifiche non vengono salvate finché non chiami 'progetto_salva'. Per i plugin: "
        "'plugin_elenca' (con 'tutti': true per l'elenco completo) per trovare il nome, 'plugin_inserisci' per caricarlo, 'plugin_parametri' e 'plugin_imposta' "
        "per leggere e cambiare i parametri (valori da 0 a 1, oppure un testo come \"-3 dB\" o \"250 Hz\"). I plugin Essenza (EQ, Compressore, "
        "Limiter, Riverbero, Spettro, Synth, Batteria, Campionatore, Monitor MIDI) sono sempre presenti e hanno preset ('plugin_preset'). "
        "Per suonare una clip audio dalla tastiera: 'campionatore_carica'. "
        "Per un brano fatto con Suno: 'progetto_da_cartella' con la cartella degli stem crea il progetto. Per controllare il volume: 'analizza'. "
        "Prima di cancellare tracce o clip, o di sovrascrivere un file, chiedi conferma all'utente.";

    json rispostaErrore (const json& id, int codice, const std::string& messaggio)
    {
        return { { "jsonrpc", "2.0" }, { "id", id }, { "error", { { "code", codice }, { "message", messaggio } } } };
    }

    json risultato (const json& id, json r)
    {
        return { { "jsonrpc", "2.0" }, { "id", id }, { "result", std::move (r) } };
    }

    // Un plugin pesante (Analog Lab, Kontakt) può metterci decine di secondi a caricarsi.
    constexpr int secondiMassimi = 120;

    // Esegue sul message thread e aspetta il risultato (i comandi toccano l'Edit, che non è thread-safe).
    json sulMessageThread (std::function<json()> f)
    {
        auto promessa = std::make_shared<std::promise<json>>();
        auto futuro = promessa->get_future();

        juce::MessageManager::callAsync ([promessa, f = std::move (f)]
        {
            try                 { promessa->set_value (f()); }
            catch (...)         { promessa->set_exception (std::current_exception()); }
        });

        if (futuro.wait_for (std::chrono::seconds (secondiMassimi)) != std::future_status::ready)
            throw ErroreComando ("il comando non ha risposto entro 2 minuti: può essere ancora in corso, controlla con 'stato' prima di ripeterlo");

        return futuro.get();
    }

    // Host esatto più porta facoltativa: un prefisso lascerebbe passare http://127.0.0.1.altrosito.it
    bool origineLocale (const std::string& origine)
    {
        static const std::regex locale (R"(^http://(127\.0\.0\.1|localhost)(:[0-9]{1,5})?$)");
        return origine.empty() || std::regex_match (origine, locale);
    }
}

ServerMcp::ServerMcp (Registro& r, int p) : registro (r), portaAscolto (p) {}

ServerMcp::~ServerMcp()
{
    ferma();
}

bool ServerMcp::avvia()
{
    http = std::make_unique<httplib::Server>();

    http->Post ("/mcp", [this] (const httplib::Request& req, httplib::Response& res)
    {
        // Protezione dal DNS rebinding: solo pagine locali (o client senza Origin, come Claude Code).
        if (! origineLocale (req.get_header_value ("Origin")))
        {
            res.status = 403;
            return;
        }

        int stato = 200;
        auto corpo = gestisci (req.body, stato);
        res.status = stato;

        if (! corpo.empty())
            res.set_content (corpo, "application/json; charset=utf-8");
    });

    // Niente flusso SSE dal server e niente sessioni da chiudere.
    http->Get ("/mcp",    [] (const httplib::Request&, httplib::Response& res) { res.status = 405; });
    http->Delete ("/mcp", [] (const httplib::Request&, httplib::Response& res) { res.status = 405; });

    if (! http->bind_to_port ("127.0.0.1", portaAscolto))
    {
        http.reset();
        return false;
    }

    attivo = true;
    filo = std::thread ([this] { http->listen_after_bind(); attivo = false; });
    return true;
}

void ServerMcp::ferma()
{
    if (http != nullptr)
        http->stop();

    if (filo.joinable())
        filo.join();

    http.reset();
    attivo = false;
}

std::string ServerMcp::gestisci (const std::string& corpo, int& statoHttp)
{
    json msg;
    try
    {
        msg = json::parse (corpo);
    }
    catch (const json::exception&)
    {
        statoHttp = 400;
        return rispostaErrore (nullptr, -32700, "JSON non valido").dump();
    }

    if (! msg.is_object() || msg.value ("jsonrpc", "") != "2.0" || ! msg.contains ("method"))
    {
        // Risposte o notifiche del client che non ci interessano: si accettano e basta.
        statoHttp = 202;
        return {};
    }

    // Notifica (nessun id): nessuna risposta.
    if (! msg.contains ("id"))
    {
        statoHttp = 202;
        return {};
    }

    ++contatore;
    auto id = msg["id"];
    auto metodo = msg["method"].get<std::string>();
    auto params = msg.value ("params", json::object());

    if (metodo == "initialize")
    {
        std::string versione = versioniSupportate[1];
        auto richiesta = params.value ("protocolVersion", std::string());
        for (auto* v : versioniSupportate)
            if (richiesta == v)
                versione = v;

        return risultato (id, {
            { "protocolVersion", versione },
            { "capabilities", { { "tools", { { "listChanged", false } } } } },
            { "serverInfo", { { "name", "essenza" }, { "title", "Essenza Base" },
                              { "version", juce::JUCEApplication::getInstance()->getApplicationVersion().toStdString() } } },
            { "instructions", istruzioni },
        }).dump();
    }

    if (metodo == "ping")
        return risultato (id, json::object()).dump();

    if (metodo == "tools/list")
    {
        json strumenti = json::array();
        for (auto& c : registro.tutti())
            strumenti.push_back ({ { "name", c.nome }, { "description", c.descrizione }, { "inputSchema", c.parametri } });

        return risultato (id, { { "tools", strumenti } }).dump();
    }

    if (metodo == "tools/call")
    {
        auto nome = params.value ("name", std::string());
        auto argomenti = params.value ("arguments", json::object());

        if (registro.trova (nome) == nullptr)
            return rispostaErrore (id, -32602, "strumento sconosciuto: " + nome).dump();

        json contenuto;
        bool errore = false;

        try
        {
            auto r = sulMessageThread ([this, nome, argomenti] { return registro.esegui (nome, argomenti); });
            contenuto = r.dump (-1, ' ', false, json::error_handler_t::replace);
        }
        catch (const ErroreComando& e)
        {
            contenuto = e.what();
            errore = true;
        }
        catch (const std::exception& e)
        {
            contenuto = std::string ("errore interno: ") + e.what();
            errore = true;
        }

        return risultato (id, {
            { "content", json::array ({ { { "type", "text" }, { "text", contenuto } } }) },
            { "isError", errore },
        }).dump (-1, ' ', false, json::error_handler_t::replace);
    }

    return rispostaErrore (id, -32601, "metodo non supportato: " + metodo).dump();
}
