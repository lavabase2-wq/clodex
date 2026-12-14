// Fait collaborer les deux agents : l'architecte planifie et relit,
// le développeur implémente ; boucle revue → corrections jusqu'à approbation.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "agents.hpp"
#include "json.hpp"
#include "store.hpp"

class Orchestrator {
public:
    using Emit = std::function<void(const json::Value&)>;

    Orchestrator(Store& store, Emit emit) : store_(store), emit_(std::move(emit)) {}
    ~Orchestrator() { stopAll(); }

    // Lance le traitement d'un message utilisateur. false si déjà en cours.
    bool start(const std::string& convId, const std::string& text);
    void stop(const std::string& convId);
    bool running(const std::string& convId);
    json::Value runningList();
    void stopAll();

private:
    struct Run {
        std::shared_ptr<CancelToken> cancel;
        std::thread thread;
        bool done = false;
    };

    void run(const std::string& convId, const std::string& text, std::shared_ptr<CancelToken> cancel);

    // Un tour d'agent : crée le message, diffuse le flux, sauvegarde.
    AgentResult turn(const std::string& convId, const json::Value& settings, AgentKind kind, const std::string& role,
                     const std::string& phase, int round, const std::string& prompt, CancelToken& cancel);

    // kind : nature du message (approved, limit, stopped, noWorkspace, compact) pour que l'interface
    // propose les bonnes actions dans sa langue, sans relire le texte.
    std::string addSystemMessage(const std::string& convId, const std::string& text, const std::string& tone,
                                 const std::string& kind = "");
    void setPhase(const std::string& convId, const std::string& phase, const std::string& label, int round = 0,
                  const std::string& agent = "");

    Store& store_;
    Emit emit_;
    std::mutex m_;
    std::map<std::string, std::unique_ptr<Run>> runs_;
};
