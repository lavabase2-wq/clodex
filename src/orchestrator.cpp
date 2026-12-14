#include "orchestrator.hpp"

#include "usage.hpp"

#include <vector>

#include "i18n.hpp"
#include "util.hpp"

namespace {

std::string upper(std::string s) {
    for (auto& c : s) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
    return s;
}

// Cherche la dernière ligne « CLE: VALEUR » (STATUT / VERDICT) dans un texte.
std::string marker(const std::string& text, const std::string& key) {
    std::string u = upper(text);
    size_t pos = u.rfind(key + ":");
    if (pos == std::string::npos) pos = u.rfind(key + " :");
    if (pos == std::string::npos) return {};
    size_t start = u.find(':', pos) + 1;
    size_t end = u.find('\n', start);
    return util::trim(u.substr(start, end == std::string::npos ? std::string::npos : end - start));
}

std::string block(const std::string& text) {
    std::string t = util::trim(text);
    return t.empty() ? "(vide)" : t;
}

std::string intro(AgentKind self, AgentKind other, bool architect, const std::string& workspace) {
    std::string s;
    s += "[Clodex] Tu fais partie d'un binôme de deux agents de code qui collaborent sur le même projet.\n";
    if (architect) {
        s += "- Toi (" + std::string(agentName(self)) +
             ") : l'ARCHITECTE. Tu analyses la demande, conçois le plan, puis relis et vérifies le travail "
             "(bugs, cas limites, qualité). Tu ne modifies jamais les fichiers toi-même.\n";
        s += "- " + std::string(agentName(other)) +
             " : le DÉVELOPPEUR. Il écrit le code et exécute les commandes à partir de ton plan.\n";
    } else {
        s += "- Toi (" + std::string(agentName(self)) +
             ") : le DÉVELOPPEUR. Tu écris le code, exécutes builds et tests, et corriges selon les revues.\n";
        s += "- " + std::string(agentName(other)) +
             " : l'ARCHITECTE. Il a conçu le plan et relira ton travail de près.\n";
    }
    s += "Dossier du projet : " + workspace + "\n";
    s += "Réponds dans la langue de l'utilisateur. Sois concret et concis.\n\n";
    return s;
}

std::string planPrompt(AgentKind arch, AgentKind dev, const std::string& ws, const std::string& request) {
    return intro(arch, dev, true, ws) + "Demande de l'utilisateur :\n\"\"\"\n" + block(request) +
           "\n\"\"\"\n\n"
           "Étape : PLAN.\n"
           "Explore le projet autant que nécessaire, puis rédige pour le développeur un plan d'implémentation "
           "précis et actionnable :\n"
           "1. Objectif et contraintes.\n"
           "2. Fichiers à créer ou modifier (avec chemins).\n"
           "3. Étapes numérotées, dans l'ordre.\n"
           "4. Pièges, cas limites et bugs probables à éviter.\n"
           "5. Comment vérifier (commandes de build, tests, vérifications manuelles).\n\n"
           "Si la demande est une simple question qui ne nécessite aucune modification du code, réponds-y "
           "directement et termine par la ligne exacte :\nSTATUT: REPONDU\n"
           "Sinon, termine ton message par la ligne exacte :\nSTATUT: PLAN_PRET\n";
}

std::string codePrompt(AgentKind dev, AgentKind arch, const std::string& ws, const std::string& request,
                       const std::string& plan) {
    return intro(dev, arch, false, ws) + "Demande d'origine de l'utilisateur :\n\"\"\"\n" + block(request) +
           "\n\"\"\"\n\nPlan de l'architecte :\n\"\"\"\n" + block(plan) +
           "\n\"\"\"\n\n"
           "Étape : IMPLÉMENTATION.\n"
           "Implémente le plan entièrement dans le dossier du projet. Lance les builds et tests pertinents et "
           "corrige ce qui échoue. Si un point du plan te paraît faux, adapte-toi et explique pourquoi.\n"
           "Termine par un compte rendu court pour l'architecte : fichiers modifiés, commandes lancées et leurs "
           "résultats, points restants ou incertains.\n";
}

std::string reviewPrompt(AgentKind arch, AgentKind dev, const std::string& ws, const std::string& report, int round) {
    return intro(arch, dev, true, ws) + "Étape : REVUE n°" + std::to_string(round) + ".\n" + agentName(dev) +
           " (développeur) a terminé. Son compte rendu :\n\"\"\"\n" + block(report) +
           "\n\"\"\"\n\n"
           "Vérifie le travail réel dans le dossier : lis les fichiers modifiés (et `git status` / `git diff` si "
           "c'est un dépôt git). Ne te fie pas uniquement au compte rendu. Cherche les écarts avec la demande et "
           "ton plan, les bugs, cas limites, erreurs de build, failles de sécurité et code inutile.\n"
           "Ne modifie aucun fichier toi-même.\n\n"
           "Si le travail est correct et complet : écris un bref résumé final destiné à l'utilisateur (ce qui a été "
           "fait, comment l'utiliser ou le tester), puis termine par la ligne exacte :\nVERDICT: APPROUVE\n"
           "Sinon : liste précisément les corrections à faire (fichier, problème, correction attendue), puis "
           "termine par la ligne exacte :\nVERDICT: CORRECTIONS\n";
}

std::string fixPrompt(AgentKind dev, AgentKind arch, const std::string& ws, const std::string& review, int round) {
    return intro(dev, arch, false, ws) + "Étape : CORRECTIONS (suite à la revue n°" + std::to_string(round) +
           ").\nL'architecte demande les corrections suivantes :\n\"\"\"\n" + block(review) +
           "\n\"\"\"\n\n"
           "Applique-les toutes, revérifie (build/tests), puis termine par un compte rendu court : ce que tu as "
           "corrigé et comment tu l'as vérifié. Si tu es en désaccord avec un point, explique pourquoi.\n";
}

std::string directPrompt(AgentKind self, AgentKind other, bool architect, const std::string& ws,
                         const std::string& msg) {
    return intro(self, other, architect, ws) + "L'utilisateur s'adresse directement à toi :\n\"\"\"\n" + block(msg) +
           "\n\"\"\"\n" +
           (architect ? "Réponds-lui (sans modifier de fichiers).\n" : "Réponds-lui ou effectue ce qu'il demande.\n");
}

}  // namespace

// ---------------------------------------------------------------- gestion ---

bool Orchestrator::start(const std::string& convId, const std::string& text) {
    std::lock_guard<std::mutex> g(m_);
    auto it = runs_.find(convId);
    if (it != runs_.end()) {
        if (!it->second->done) return false;
        if (it->second->thread.joinable()) it->second->thread.join();
        runs_.erase(it);
    }
    auto r = std::make_unique<Run>();
    r->cancel = std::make_shared<CancelToken>();
    auto cancel = r->cancel;
    Run* raw = r.get();
    runs_[convId] = std::move(r);
    raw->thread = std::thread([this, convId, text, cancel, raw] {
        run(convId, text, cancel);
        {
            std::lock_guard<std::mutex> g2(m_);
            raw->done = true;
        }
        json::Value m = json::Value::object();
        m.set("type", "runState").set("convId", convId).set("running", false);
        emit_(m);
    });
    json::Value m = json::Value::object();
    m.set("type", "runState").set("convId", convId).set("running", true);
    emit_(m);
    return true;
}

void Orchestrator::stop(const std::string& convId) {
    std::lock_guard<std::mutex> g(m_);
    auto it = runs_.find(convId);
    if (it != runs_.end() && !it->second->done) it->second->cancel->cancel();
}

bool Orchestrator::running(const std::string& convId) {
    std::lock_guard<std::mutex> g(m_);
    auto it = runs_.find(convId);
    return it != runs_.end() && !it->second->done;
}

json::Value Orchestrator::runningList() {
    std::lock_guard<std::mutex> g(m_);
    json::Value out = json::Value::array();
    for (auto& kv : runs_)
        if (!kv.second->done) out.push(kv.first);
    return out;
}

void Orchestrator::stopAll() {
    std::vector<std::thread> threads;
    {
        std::lock_guard<std::mutex> g(m_);
        for (auto& kv : runs_) {
            kv.second->cancel->cancel();
            if (kv.second->thread.joinable()) threads.push_back(std::move(kv.second->thread));
        }
    }
    for (auto& t : threads) t.join();
    std::lock_guard<std::mutex> g(m_);
    runs_.clear();
}

std::string Orchestrator::addSystemMessage(const std::string& convId, const std::string& text,
                                           const std::string& tone, const std::string& kind) {
    json::Value msg = json::Value::object();
    std::string id = util::newId();
    json::Value parts = json::Value::array();
    json::Value p = json::Value::object();
    p.set("t", "text").set("text", text);
    parts.push(p);
    msg.set("id", id).set("from", "system").set("tone", tone).set("parts", parts).set("ts", util::nowMs());
    if (!kind.empty()) msg.set("kind", kind);
    store_.mutate(convId, [&](json::Value& c) { c.at("messages").push(msg); });
    store_.save(convId);
    json::Value ev = json::Value::object();
    ev.set("type", "msgAdd").set("convId", convId).set("msg", msg);
    emit_(ev);
    return id;
}

void Orchestrator::setPhase(const std::string& convId, const std::string& phase, const std::string& label, int round,
                            const std::string& agent) {
    json::Value ev = json::Value::object();
    ev.set("type", "phase").set("convId", convId).set("phase", phase).set("label", label);
    ev.set("round", round).set("agent", agent);
    emit_(ev);
}

// ------------------------------------------------------------- un tour ---

AgentResult Orchestrator::turn(const std::string& convId, const json::Value& settings, AgentKind kind,
                               const std::string& role, const std::string& phase, int round,
                               const std::string& prompt, CancelToken& cancel) {
    std::string agent = agentId(kind);
    std::string msgId = util::newId();
    bool developer = role == "developer";

    AgentConfig cfg;
    cfg.kind = kind;
    cfg.model = settings[agent + "Model"].asString();
    cfg.effort = settings[agent + "Effort"].asString();
    cfg.workspace = util::widen(settings["workspace"].asString());
    cfg.canWrite = developer;

    // Une session par agent et par rôle, pour garder le contexte d'un message à l'autre.
    std::string sessionKey = agent + ":" + role;
    std::string sessionId;
    {
        json::Value c = store_.get(convId);
        sessionId = c["sessions"][sessionKey].asString();
    }

    json::Value msg = json::Value::object();
    msg.set("id", msgId).set("from", agent).set("role", role).set("phase", phase).set("round", round);
    msg.set("model", cfg.model).set("parts", json::Value::array()).set("ts", util::nowMs()).set("streaming", true);
    store_.mutate(convId, [&](json::Value& c) { c.at("messages").push(msg); });
    {
        json::Value ev = json::Value::object();
        ev.set("type", "msgAdd").set("convId", convId).set("msg", msg);
        emit_(ev);
    }

    // Applique une modification au message stocké.
    auto edit = [&](const std::function<void(json::Value&)>& fn) {
        store_.mutate(convId, [&](json::Value& c) {
            json::Value& msgs = c.at("messages");
            for (size_t i = msgs.size(); i-- > 0;) {
                if (msgs[i]["id"].asString() == msgId) {
                    fn(msgs.at(i));
                    return;
                }
            }
        });
    };

    AgentSink sink;
    sink.onText = [&](const std::string& t) {
        edit([&](json::Value& m) {
            json::Value& parts = m.at("parts");
            size_t n = parts.size();
            if (n > 0 && parts[n - 1]["t"].asString() == "text") {
                json::Value& last = parts.at(n - 1);
                last.set("text", last["text"].asString() + t);
            } else {
                json::Value p = json::Value::object();
                p.set("t", "text").set("text", t);
                parts.push(p);
            }
        });
        json::Value ev = json::Value::object();
        ev.set("type", "msgText").set("convId", convId).set("msgId", msgId).set("text", t);
        emit_(ev);
    };
    sink.onToolStart = [&](const std::string& id, const std::string& name, const std::string& detail) {
        json::Value tool = json::Value::object();
        tool.set("t", "tool").set("id", id).set("name", name).set("detail", detail).set("status", "running");
        edit([&](json::Value& m) { m.at("parts").push(tool); });
        json::Value ev = json::Value::object();
        ev.set("type", "msgTool").set("convId", convId).set("msgId", msgId).set("tool", tool);
        emit_(ev);
    };
    sink.onToolEnd = [&](const std::string& id, bool ok, const std::string& output) {
        edit([&](json::Value& m) {
            json::Value& parts = m.at("parts");
            for (size_t i = parts.size(); i-- > 0;) {
                if (parts[i]["t"].asString() == "tool" && parts[i]["id"].asString() == id) {
                    parts.at(i).set("status", ok ? "ok" : "error").set("output", output);
                    break;
                }
            }
        });
        json::Value ev = json::Value::object();
        ev.set("type", "msgToolEnd").set("convId", convId).set("msgId", msgId).set("toolId", id).set("ok", ok);
        ev.set("output", output);
        emit_(ev);
    };
    sink.onStatus = [&](const std::string& s) {
        json::Value ev = json::Value::object();
        ev.set("type", "msgStatus").set("convId", convId).set("msgId", msgId).set("status", s);
        emit_(ev);
    };

    AgentResult res = runAgent(cfg, sessionId, prompt, sink, cancel);

    // Session de reprise introuvable (supprimée, autre machine...) : on repart à neuf.
    if (!res.ok && !res.cancelled && !sessionId.empty() && util::trim(res.finalText).empty()) {
        bool hasParts = false;
        json::Value c = store_.get(convId);
        for (auto& m : c["messages"].items())
            if (m["id"].asString() == msgId) hasParts = m["parts"].size() > 0;
        if (!hasParts) {
            sink.onStatus(i18n::tr("Nouvelle session…", "New session…"));
            res = runAgent(cfg, "", prompt, sink, cancel);
        }
    }

    edit([&](json::Value& m) {
        m.set("streaming", false);
        if (!res.ok) m.set("error", res.error);
        if (!res.usage.isNull()) m.set("usage", res.usage);
        m.set("ended", util::nowMs());
    });
    store_.mutate(convId, [&](json::Value& c) {
        if (!res.sessionId.empty()) c.at("sessions").set(sessionKey, res.sessionId);
        c.set("updated", util::nowMs());
        if (res.contextWindow > 0) {
            if (!c["context"].isObject()) c.set("context", json::Value::object());
            json::Value ctx = json::Value::object();
            ctx.set("used", res.contextUsed).set("window", res.contextWindow).set("role", role);
            c.at("context").set(agent, ctx);
        }
    });
    if (res.contextWindow > 0) {
        json::Value ev = json::Value::object();
        ev.set("type", "context").set("convId", convId).set("agent", agent);
        ev.set("used", res.contextUsed).set("window", res.contextWindow);
        emit_(ev);
    }
    // Limites d'utilisation à jour après chaque tour (Codex : déjà lues dans son journal).
    if (kind == AgentKind::Claude) usage::refreshAsync(true, false, cfg.workspace);
    store_.save(convId);

    json::Value final = store_.get(convId);
    for (auto& m : final["messages"].items()) {
        if (m["id"].asString() == msgId) {
            json::Value ev = json::Value::object();
            ev.set("type", "msgEnd").set("convId", convId).set("msg", m);
            emit_(ev);
            break;
        }
    }
    return res;
}

// -------------------------------------------------------- orchestration ---

void Orchestrator::run(const std::string& convId, const std::string& text, std::shared_ptr<CancelToken> cancelPtr) {
    CancelToken& cancel = *cancelPtr;
    json::Value conv = store_.get(convId);
    if (conv.isNull()) return;
    json::Value settings = conv["settings"];
    std::string ws = settings["workspace"].asString();

    // Message de l'utilisateur.
    {
        json::Value msg = json::Value::object();
        json::Value parts = json::Value::array();
        json::Value p = json::Value::object();
        p.set("t", "text").set("text", text);
        parts.push(p);
        msg.set("id", util::newId()).set("from", "user").set("parts", parts).set("ts", util::nowMs());
        bool first = conv["messages"].size() == 0;
        store_.mutate(convId, [&](json::Value& c) {
            c.at("messages").push(msg);
            c.set("updated", util::nowMs());
            if (first) {
                std::string title = util::trim(text);
                size_t nl = title.find('\n');
                if (nl != std::string::npos) title = title.substr(0, nl);
                c.set("title", util::truncateUtf8(title, 60));
            }
        });
        store_.save(convId);
        json::Value ev = json::Value::object();
        ev.set("type", "msgAdd").set("convId", convId).set("msg", msg);
        emit_(ev);
        json::Value lst = json::Value::object();
        lst.set("type", "conversations").set("list", store_.list());
        emit_(lst);
    }

    if (ws.empty() || !util::dirExists(util::widen(ws))) {
        addSystemMessage(convId,
                         i18n::tr("Choisissez d'abord un dossier de projet valide, en haut de la conversation",
                                  "First choose a valid project folder, at the top of the conversation"),
                         "error", "noWorkspace");
        return;
    }

    AgentKind arch = settings["planner"].asString() == "codex" ? AgentKind::Codex : AgentKind::Claude;
    AgentKind dev = arch == AgentKind::Claude ? AgentKind::Codex : AgentKind::Claude;
    int maxRounds = static_cast<int>(settings["maxRounds"].asInt(3));

    auto finish = [&] {
        if (cancel.cancelled()) addSystemMessage(convId, i18n::tr("Arrêté à votre demande", "Stopped at your request"), "warn", "stopped");
        setPhase(convId, "idle", "");
    };

    // Mention directe : « @claude ... » ou « @codex ... » parle à un seul agent.
    std::string trimmed = util::trim(text);
    std::string lower = util::toLower(trimmed.substr(0, 8));
    if (lower.rfind("@claude", 0) == 0 || lower.rfind("@codex", 0) == 0) {
        AgentKind target = lower.rfind("@claude", 0) == 0 ? AgentKind::Claude : AgentKind::Codex;
        std::string body = util::trim(trimmed.substr(target == AgentKind::Claude ? 7 : 6));
        bool isArch = target == arch;
        setPhase(convId, "direct", std::string(agentName(target)) + i18n::tr(" répond", " is answering"), 0, agentId(target));
        std::string prompt = directPrompt(target, isArch ? dev : arch, isArch, ws, body);
        std::string role = isArch ? "architect" : "developer";
        // Commande « / » : envoyée telle quelle à Claude Code ; émulée pour Codex
        // (qui n'interprète pas les commandes en mode non interactif).
        if (!body.empty() && body[0] == '/') {
            size_t sp = body.find_first_of(" \n");
            std::string cmd = sp == std::string::npos ? body.substr(1) : body.substr(1, sp - 1);
            std::string args = sp == std::string::npos ? std::string() : util::trim(body.substr(sp));
            if (target == AgentKind::Claude) {
                prompt = body;
            } else if (cmd == "review") {
                prompt = "Fais une revue de code des changements en cours dans ce dépôt (git diff, fichiers non suivis). "
                         "Classe les problèmes par gravité (bugs, sécurité, régressions, cas limites), avec fichier:ligne "
                         "et une correction proposée. Ne modifie aucun fichier." +
                         (args.empty() ? std::string() : "\nPrécisions : " + args);
            } else if (cmd == "init") {
                prompt = "Analyse ce projet et crée (ou mets à jour) un fichier AGENTS.md à la racine : structure, "
                         "commandes de build et de test, conventions de code, points d'attention pour un agent de code." +
                         (args.empty() ? std::string() : "\nPrécisions : " + args);
            } else if (cmd == "compact") {
                store_.mutate(convId, [&](json::Value& c) { c.at("sessions").set("codex:" + role, ""); });
                store_.save(convId);
                addSystemMessage(convId, i18n::tr("Nouvelle session Codex : le contexte précédent est libéré",
                                                  "New Codex session: the previous context is cleared"),
                                 "ok", "compact");
                finish();
                return;
            }
        }
        turn(convId, settings, target, role, "direct", 0, prompt, cancel);
        finish();
        return;
    }

    // 1. Plan.
    setPhase(convId, "plan", std::string(agentName(arch)) + i18n::tr(" prépare le plan", " is writing the plan"), 0, agentId(arch));
    AgentResult plan = turn(convId, settings, arch, "architect", "plan", 0, planPrompt(arch, dev, ws, text), cancel);
    if (!plan.ok) { finish(); return; }
    if (marker(plan.finalText, "STATUT").find("REPONDU") != std::string::npos ||
        marker(plan.finalText, "STATUT").find("RÉPONDU") != std::string::npos) {
        finish();
        return;
    }

    // 2. Implémentation.
    setPhase(convId, "code", std::string(agentName(dev)) + i18n::tr(" écrit le code", " is writing the code"), 0, agentId(dev));
    AgentResult work = turn(convId, settings, dev, "developer", "code", 0,
                            codePrompt(dev, arch, ws, text, plan.finalText), cancel);
    if (!work.ok) { finish(); return; }

    // 3. Revue ↔ corrections.
    for (int round = 1; round <= maxRounds; ++round) {
        setPhase(convId, "review",
                 std::string(agentName(arch)) + i18n::tr(" relit le code (revue ", " is reviewing the code (review ") +
                     std::to_string(round) + ")",
                 round, agentId(arch));
        AgentResult review = turn(convId, settings, arch, "architect", "review", round,
                                  reviewPrompt(arch, dev, ws, work.finalText, round), cancel);
        if (!review.ok) { finish(); return; }
        std::string verdict = marker(review.finalText, "VERDICT");
        bool approved = verdict.find("APPROUV") != std::string::npos || verdict.find("APPROVED") != std::string::npos;
        // Sans verdict explicite, on n'approuve que si aucune correction n'est évoquée.
        if (verdict.empty()) approved = upper(review.finalText).find("CORRECTION") == std::string::npos;
        if (approved) {
            addSystemMessage(convId,
                             i18n::tr("Travail approuvé par " + std::string(agentName(arch)) + " après " +
                                          std::to_string(round) + (round > 1 ? " revues" : " revue"),
                                      "Work approved by " + std::string(agentName(arch)) + " after " +
                                          std::to_string(round) + (round > 1 ? " reviews" : " review")),
                             "success", "approved");
            finish();
            return;
        }
        if (round == maxRounds) {
            addSystemMessage(convId,
                             i18n::tr("Limite de " + std::to_string(maxRounds) +
                                          " cycles de revue atteinte sans approbation. Les remarques de l'architecte sont "
                                          "ci-dessus : envoyez un message pour continuer.",
                                      "Limit of " + std::to_string(maxRounds) +
                                          " review cycles reached without approval. The architect's notes are above: "
                                          "send a message to continue."),
                             "warn", "limit");
            finish();
            return;
        }
        setPhase(convId, "fix",
                 std::string(agentName(dev)) + i18n::tr(" corrige (revue ", " is fixing (review ") + std::to_string(round) + ")",
                 round, agentId(dev));
        work = turn(convId, settings, dev, "developer", "fix", round,
                    fixPrompt(dev, arch, ws, review.finalText, round), cancel);
        if (!work.ok) { finish(); return; }
    }
    finish();
}
