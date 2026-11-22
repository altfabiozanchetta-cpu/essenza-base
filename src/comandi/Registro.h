#pragma once

#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

// Un comando è l'unica porta d'ingresso per cambiare Essenza: lo usano l'interfaccia,
// il server MCP e (dal passo 3) la mappa MIDI.
struct Comando
{
    std::string nome;
    std::string descrizione;
    json parametri;          // JSON Schema dell'oggetto argomenti
    bool midi = false;       // ha senso associarlo a un pedale o a un controllo MIDI
    std::function<json (const json&)> esegui;
};

// Errore "previsto" (parametro sbagliato, file mancante...): il messaggio arriva così com'è a chi ha chiamato.
struct ErroreComando : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

// Descrizione compatta di un parametro, per scrivere gli schemi senza rumore.
struct Param
{
    std::string nome, tipo, descrizione;
    bool obbligatorio = false;
    json extra = json::object();   // es. enum, minimum, items
};

json schema (std::initializer_list<Param>);

class Registro
{
public:
    void aggiungi (Comando);

    const Comando* trova (const std::string& nome) const;
    const std::vector<Comando>& tutti() const   { return comandi; }

    // Va chiamato sul message thread. Lancia ErroreComando per gli errori d'uso.
    json esegui (const std::string& nome, const json& argomenti) const;

    // Chiamato prima di ogni comando: ogni comando è un passo di annulla.
    std::function<void()> primaEsecuzione;

    // Chiamato dopo ogni comando eseguito con successo (l'interfaccia si aggiorna).
    std::function<void (const std::string& nome)> dopoEsecuzione;

private:
    std::vector<Comando> comandi;
};
