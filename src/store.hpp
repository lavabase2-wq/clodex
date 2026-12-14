// Conversations et réglages, persistés en JSON dans %APPDATA%\Clodex.
#pragma once
#include <functional>
#include <map>
#include <mutex>
#include <string>

#include "json.hpp"

class Store {
public:
    void load();

    json::Value list();                       // [{id,title,updated}] du plus récent au plus ancien
    json::Value get(const std::string& id);   // copie (Null si absente)
    std::string create(const json::Value& settings);
    void remove(const std::string& id);
    void rename(const std::string& id, const std::string& title);
    void setSettings(const std::string& id, const json::Value& settings);

    // Modifie une conversation sous verrou. Renvoie false si elle n'existe pas.
    bool mutate(const std::string& id, const std::function<void(json::Value&)>& fn);
    void save(const std::string& id);

    json::Value defaults();  // réglages par défaut pour une nouvelle conversation
    void setDefaults(const json::Value& settings);

    static json::Value sanitizeSettings(const json::Value& in);

private:
    std::wstring pathFor(const std::string& id) const;
    void saveLocked(const std::string& id);

    std::mutex m_;
    std::map<std::string, json::Value> convs_;
    json::Value defaults_;
    std::wstring dir_;
};
