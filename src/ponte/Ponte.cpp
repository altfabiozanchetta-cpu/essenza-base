// essenza-mcp.exe: il ponte tra un client MCP che lancia un programma (Claude Desktop) e il server di Essenza,
// che è un indirizzo (Streamable HTTP su 127.0.0.1:7777). Legge una richiesta JSON-RPC per riga da stdin,
// la manda a Essenza e scrive la risposta su stdout, una per riga. Se Essenza è chiusa la apre.
// Niente JUCE: un programma da console piccolo, con le stesse librerie di intestazioni del server.

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <windows.h>
#include <fcntl.h>
#include <io.h>

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

using json = nlohmann::json;

namespace
{
    constexpr const char* host = "127.0.0.1";
    constexpr int porta = 7777;

    void log (const std::string& testo)
    {
        std::cerr << "[essenza-mcp] " << testo << std::endl;
    }

    std::wstring cartellaDelPonte()
    {
        wchar_t percorso[MAX_PATH] {};
        GetModuleFileNameW (nullptr, percorso, MAX_PATH);
        std::wstring p (percorso);
        return p.substr (0, p.find_last_of (L"\\/"));
    }

    bool esiste (const std::wstring& file)
    {
        auto a = GetFileAttributesW (file.c_str());
        return a != INVALID_FILE_ATTRIBUTES && ! (a & FILE_ATTRIBUTE_DIRECTORY);
    }

    // Dove sta Essenza.exe: accanto al ponte, oppure dove l'ha scritto l'installer (il ponte può stare
    // dentro un'estensione di Claude Desktop, in un'altra cartella).
    std::wstring trovaEssenza()
    {
        auto accanto = cartellaDelPonte() + L"\\Essenza.exe";
        if (esiste (accanto))
            return accanto;

        wchar_t valore[MAX_PATH] {};
        DWORD dimensione = sizeof (valore);
        if (RegGetValueW (HKEY_CURRENT_USER, L"Software\\Essenza Base", L"Cartella", RRF_RT_REG_SZ, nullptr, valore, &dimensione) == ERROR_SUCCESS
             || RegGetValueW (HKEY_LOCAL_MACHINE, L"Software\\Essenza Base", L"Cartella", RRF_RT_REG_SZ, nullptr, valore, &dimensione) == ERROR_SUCCESS)
        {
            auto registrata = std::wstring (valore) + L"\\Essenza.exe";
            if (esiste (registrata))
                return registrata;
        }

        return {};
    }

    // Si avvia da explorer.exe, come un doppio clic: Essenza non resta legata al processo di Claude Desktop
    // (che chiudendosi chiuderebbe anche lei) e vede le cartelle vere dell'utente.
    bool avviaEssenza()
    {
        auto exe = trovaEssenza();
        if (exe.empty())
        {
            log ("Essenza.exe non trovata accanto al ponte né nel registro");
            return false;
        }

        std::wstring riga = L"explorer.exe \"" + exe + L"\"";
        STARTUPINFOW si { sizeof (si) };
        PROCESS_INFORMATION pi {};

        if (! CreateProcessW (nullptr, riga.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
            return false;

        CloseHandle (pi.hThread);
        CloseHandle (pi.hProcess);
        return true;
    }

    bool essenzaRisponde()
    {
        httplib::Client c (host, porta);
        c.set_connection_timeout (1, 0);
        auto r = c.Get ("/mcp");
        return r != nullptr;   // risponde 405 al GET: basta che risponda
    }

    bool aspettaEssenza (int secondi)
    {
        for (int i = 0; i < secondi * 2; ++i)
        {
            if (essenzaRisponde())
                return true;
            std::this_thread::sleep_for (std::chrono::milliseconds (500));
        }
        return false;
    }

    httplib::Result manda (const std::string& corpo)
    {
        httplib::Client c (host, porta);
        c.set_connection_timeout (2, 0);
        c.set_read_timeout (150, 0);   // il server aspetta un comando fino a 2 minuti
        httplib::Headers intestazioni { { "Accept", "application/json, text/event-stream" } };
        return c.Post ("/mcp", intestazioni, corpo, "application/json");
    }

    void scrivi (const std::string& riga)
    {
        std::cout << riga << '\n';
        std::cout.flush();
    }
}

int main()
{
    // Righe con \n e basta: in modo testo Windows aggiungerebbe \r.
    _setmode (_fileno (stdout), _O_BINARY);
    _setmode (_fileno (stdin), _O_BINARY);

    std::string riga;
    while (std::getline (std::cin, riga))
    {
        if (! riga.empty() && riga.back() == '\r')
            riga.pop_back();
        if (riga.find_first_not_of (" \t") == std::string::npos)
            continue;

        auto risposta = manda (riga);

        if (! risposta)
        {
            log ("Essenza non risponde: provo ad aprirla");
            if (essenzaRisponde() || (avviaEssenza() && aspettaEssenza (90)))
                risposta = manda (riga);
        }

        if (! risposta)
        {
            // Solo le richieste (con un id) vogliono una risposta; le notifiche si perdono e basta.
            auto msg = json::parse (riga, nullptr, false);
            if (msg.is_object() && msg.contains ("id"))
                scrivi (json { { "jsonrpc", "2.0" }, { "id", msg["id"] },
                               { "error", { { "code", -32000 },
                                            { "message", "Essenza Base non è aperta e non sono riuscito ad aprirla: aprila a mano e riprova." } } } }.dump());
            continue;
        }

        if (risposta->status >= 400)
            log ("risposta HTTP " + std::to_string (risposta->status));

        if (! risposta->body.empty())
            scrivi (risposta->body);
    }

    return 0;
}
