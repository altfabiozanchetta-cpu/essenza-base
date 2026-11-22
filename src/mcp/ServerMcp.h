#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <thread>

class Registro;

namespace httplib { class Server; }

// Server MCP (trasporto Streamable HTTP, risposte JSON senza SSE) in ascolto solo su 127.0.0.1.
// Ogni strumento MCP è un comando del Registro, eseguito sul message thread.
class ServerMcp
{
public:
    ServerMcp (Registro&, int porta);
    ~ServerMcp();

    bool avvia();       // false se la porta è occupata
    void ferma();

    int porta() const                   { return portaAscolto; }
    bool inAscolto() const              { return attivo.load(); }
    int richiesteServite() const        { return contatore.load(); }
    std::string indirizzo() const       { return "http://127.0.0.1:" + std::to_string (portaAscolto) + "/mcp"; }

private:
    std::string gestisci (const std::string& corpo, int& statoHttp);

    Registro& registro;
    int portaAscolto;
    std::unique_ptr<httplib::Server> http;
    std::thread filo;
    std::atomic<bool> attivo { false };
    std::atomic<int> contatore { 0 };
};
