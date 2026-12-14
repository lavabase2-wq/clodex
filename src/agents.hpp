// Adaptateurs pour les deux CLI : construisent la commande selon le rôle,
// lancent le processus et traduisent leur flux JSON en événements communs.
#pragma once
#include <functional>
#include <mutex>
#include <string>

#include "json.hpp"
#include "process.hpp"

enum class AgentKind { Claude, Codex };

const char* agentId(AgentKind k);    // "claude" / "codex"
const char* agentName(AgentKind k);  // "Claude" / "Codex"

struct AgentConfig {
    AgentKind kind = AgentKind::Claude;
    std::string model;   // "" = modèle par défaut
    std::string effort;  // "" = effort par défaut
    std::wstring workspace;
    bool canWrite = false;  // développeur : écriture + commandes ; architecte : lecture seule
};

struct AgentSink {
    std::function<void(const std::string& text)> onText;  // texte à ajouter (flux)
    std::function<void(const std::string& id, const std::string& name, const std::string& detail)> onToolStart;
    std::function<void(const std::string& id, bool ok, const std::string& output)> onToolEnd;
    std::function<void(const std::string& status)> onStatus;  // « réfléchit… », etc.
};

struct AgentResult {
    bool ok = false;
    bool cancelled = false;
    std::string finalText;  // dernière réponse de l'agent
    std::string error;
    std::string sessionId;  // à réutiliser pour reprendre la session
    json::Value usage;
    int64_t contextUsed = 0;    // jetons occupés dans la fenêtre de contexte
    int64_t contextWindow = 0;  // taille de la fenêtre
};

// Jeton d'annulation partagé : stop() tue le processus en cours.
class CancelToken {
public:
    void attach(ChildProcess* p) {
        std::lock_guard<std::mutex> g(m_);
        proc_ = p;
        if (cancelled_ && p) p->kill();
    }
    void detach() { std::lock_guard<std::mutex> g(m_); proc_ = nullptr; }
    void cancel() {
        std::lock_guard<std::mutex> g(m_);
        cancelled_ = true;
        if (proc_) proc_->kill();
    }
    bool cancelled() { std::lock_guard<std::mutex> g(m_); return cancelled_; }

private:
    std::mutex m_;
    ChildProcess* proc_ = nullptr;
    bool cancelled_ = false;
};

// Exécute un tour d'agent (bloquant). sessionId non vide = reprise de session.
AgentResult runAgent(const AgentConfig& cfg, const std::string& sessionId, const std::string& prompt, AgentSink& sink,
                     CancelToken& cancel);
