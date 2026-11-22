#include "Registro.h"

namespace
{
    bool tipoCorrisponde (const json& valore, const std::string& tipo)
    {
        if (tipo == "string")   return valore.is_string();
        if (tipo == "number")   return valore.is_number();
        if (tipo == "integer")  return valore.is_number_integer();
        if (tipo == "boolean")  return valore.is_boolean();
        if (tipo == "object")   return valore.is_object();
        if (tipo == "array")    return valore.is_array();
        return true;
    }

    std::string nomeTipo (const std::string& tipo)
    {
        if (tipo == "string")   return "un testo";
        if (tipo == "number")   return "un numero";
        if (tipo == "integer")  return "un numero intero";
        if (tipo == "boolean")  return "vero o falso";
        if (tipo == "object")   return "un oggetto";
        if (tipo == "array")    return "un elenco";
        return tipo;
    }

    // Controlla ogni argomento contro il tipo dichiarato nello schema (una stringa o un elenco di alternative).
    void controllaTipi (const json& parametri, const json& args)
    {
        auto proprieta = parametri.value ("properties", json::object());

        for (auto& [nome, valore] : args.items())
        {
            auto p = proprieta.find (nome);
            if (p == proprieta.end() || ! p->contains ("type"))
                continue;

            auto& tipo = (*p)["type"];
            auto tipi = tipo.is_array() ? tipo : json::array ({ tipo });
            std::string attesi;
            bool valido = false;

            for (auto& t : tipi)
            {
                valido = valido || tipoCorrisponde (valore, t.get<std::string>());
                attesi += (attesi.empty() ? "" : " o ") + nomeTipo (t.get<std::string>());
            }

            if (! valido)
                throw ErroreComando ("il parametro '" + nome + "' deve essere " + attesi);
        }
    }
}

json schema (std::initializer_list<Param> params)
{
    json proprieta = json::object();
    json obbligatori = json::array();

    for (auto& p : params)
    {
        json s = p.extra;
        if (! p.tipo.empty())
            s["type"] = p.tipo;
        s["description"] = p.descrizione;
        proprieta[p.nome] = s;

        if (p.obbligatorio)
            obbligatori.push_back (p.nome);
    }

    json r = { { "type", "object" }, { "properties", proprieta }, { "additionalProperties", false } };
    if (! obbligatori.empty())
        r["required"] = obbligatori;
    return r;
}

void Registro::aggiungi (Comando c)
{
    if (trova (c.nome) != nullptr)
        throw std::logic_error ("comando duplicato: " + c.nome);

    comandi.push_back (std::move (c));
}

const Comando* Registro::trova (const std::string& nome) const
{
    for (auto& c : comandi)
        if (c.nome == nome)
            return &c;

    return nullptr;
}

json Registro::esegui (const std::string& nome, const json& argomenti) const
{
    auto* c = trova (nome);
    if (c == nullptr)
        throw ErroreComando ("comando sconosciuto: " + nome);

    auto args = argomenti.is_object() ? argomenti : json::object();

    for (auto& richiesto : c->parametri.value ("required", json::array()))
        if (! args.contains (richiesto.get<std::string>()))
            throw ErroreComando ("manca il parametro '" + richiesto.get<std::string>() + "'");

    controllaTipi (c->parametri, args);

    if (primaEsecuzione)
        primaEsecuzione();

    try
    {
        auto risultato = c->esegui (args);

        if (dopoEsecuzione)
            dopoEsecuzione (nome);

        return risultato;
    }
    catch (const json::exception&)
    {
        throw ErroreComando ("parametri non validi: controlla i tipi dei valori passati");
    }
}
