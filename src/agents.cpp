#include "agents.hpp"

#include "usage.hpp"

#include <set>

#include "checks.hpp"
#include "i18n.hpp"
#include "util.hpp"

const char* agentId(AgentKind k) { return k == AgentKind::Claude ? "claude" : "codex"; }
const char* agentName(AgentKind k) { return k == AgentKind::Claude ? "Claude" : "Codex"; }

static const size_t kMaxToolOutput = 4000;

// Rend un chemin relatif au dossier de travail pour un affichage compact.
static std::string relPath(const std::string& path, const std::wstring& workspace) {
    std::string ws = util::narrow(workspace);
    auto norm = [](std::string s) {
        for (auto& c : s) if (c == '/') c = '\\';
        return util::toLower(s);
    };
    std::string p = norm(path), w = norm(ws);
    if (!w.empty() && w.back() != '\\') w += '\\';
    if (!w.empty() && p.rfind(w, 0) == 0) {
        std::string r = path.substr(w.size());
        for (auto& c : r) if (c == '\\') c = '/';
        return r;
    }
    return path;
}

// ---------------------------------------------------------------- Claude ---

static std::string claudeToolDetail(const std::string& name, const json::Value& in, const std::wstring& ws) {
    if (in["command"].isString()) return in["command"].asString();
    if (in["file_path"].isString()) return relPath(in["file_path"].asString(), ws);
    if (in["notebook_path"].isString()) return relPath(in["notebook_path"].asString(), ws);
    if (in["pattern"].isString()) {
        std::string d = in["pattern"].asString();
        if (in["path"].isString()) d += "  dans " + relPath(in["path"].asString(), ws);
        return d;
    }
    if (in["url"].isString()) return in["url"].asString();
    if (in["query"].isString()) return in["query"].asString();
    if (in["description"].isString()) return in["description"].asString();
    if (name == "TodoWrite") {
        std::string d;
        for (auto& t : in["todos"].items()) {
            std::string st = t["status"].asString();
            d += (st == "completed" ? "[x] " : st == "in_progress" ? "[~] " : "[ ] ") + t["content"].asString() + "\n";
        }
        return util::trim(d);
    }
    return util::truncateUtf8(in.dump(), 300);
}

static std::string claudeToolLabel(const std::string& name) {
    if (name == "Bash" || name == "PowerShell") return "Commande";
    if (name == "Read") return "Lecture";
    if (name == "Write") return "Création";
    if (name == "Edit" || name == "MultiEdit") return "Modification";
    if (name == "Grep") return "Recherche";
    if (name == "Glob") return "Fichiers";
    if (name == "WebFetch") return "Page web";
    if (name == "WebSearch") return "Recherche web";
    if (name == "TodoWrite") return "Tâches";
    if (name == "Task" || name == "Agent") return "Sous-agent";
    return name;
}

static std::string toolResultText(const json::Value& content) {
    if (content.isString()) return content.asString();
    std::string out;
    for (auto& c : content.items())
        if (c["type"].asString() == "text") out += c["text"].asString();
    return out;
}

static std::vector<std::wstring> claudeArgs(const AgentConfig& cfg, const std::string& sessionId) {
    std::vector<std::wstring> a = {L"-p", L"--output-format", L"stream-json", L"--verbose",
                                   L"--include-partial-messages"};
    if (!cfg.model.empty()) { a.push_back(L"--model"); a.push_back(util::widen(cfg.model)); }
    if (!cfg.effort.empty()) { a.push_back(L"--effort"); a.push_back(util::widen(cfg.effort)); }
    if (!sessionId.empty()) { a.push_back(L"--resume"); a.push_back(util::widen(sessionId)); }
    if (cfg.canWrite) {
        a.push_back(L"--permission-mode");
        a.push_back(L"acceptEdits");
        a.push_back(L"--allowedTools");
        a.push_back(L"Bash,PowerShell,Read,Edit,MultiEdit,Write,Glob,Grep,NotebookEdit,TodoWrite,WebFetch,WebSearch,Task");
    } else {
        // Architecte / relecteur : lecture seule, commandes git en lecture, et
        // lancement des tests/builds usuels pour vérifier le travail (aucune édition).
        a.push_back(L"--allowedTools");
        a.push_back(L"Read,Glob,Grep,TodoWrite,WebFetch,WebSearch,"
                    L"Bash(git status:*),Bash(git diff:*),Bash(git log:*),Bash(git show:*),Bash(ls:*),Bash(dir:*),"
                    L"Bash(python -m unittest:*),Bash(python -B -m unittest:*),Bash(python -m pytest:*),Bash(pytest:*),"
                    L"Bash(py -m unittest:*),Bash(py -m pytest:*),"
                    L"Bash(npm test:*),Bash(npm run test:*),Bash(npm run build:*),Bash(npm run lint:*),"
                    L"Bash(pnpm test:*),Bash(yarn test:*),Bash(npx tsc:*),Bash(npx vitest run:*),Bash(node --test:*),"
                    L"Bash(cargo test:*),Bash(cargo build:*),Bash(cargo check:*),Bash(go test:*),Bash(go build:*),"
                    L"Bash(dotnet test:*),Bash(dotnet build:*),Bash(cmake --build:*),Bash(ctest:*),Bash(make test:*)");
        a.push_back(L"--disallowedTools");
        a.push_back(L"Edit,MultiEdit,Write,NotebookEdit");
    }
    return a;
}

static AgentResult runClaude(const AgentConfig& cfg, const std::string& sessionId, const std::string& prompt,
                             AgentSink& sink, CancelToken& cancel) {
    AgentResult res;
    res.sessionId = sessionId;
    checks::Tools tools = checks::locate();
    if (tools.claude.empty()) { res.error = i18n::tr("Claude Code est introuvable.", "Claude Code was not found."); return res; }

    std::mutex m;
    std::string stderrText;
    std::string streamMsgId;
    std::set<std::string> streamedMsgs;  // messages dont le texte a déjà été diffusé en flux
    bool gotResult = false;
    std::string lastText;
    std::string mainModel;

    auto onLine = [&](const std::string& line) {
        json::Value ev;
        if (!json::tryParse(line, ev) || !ev.isObject()) return;
        std::lock_guard<std::mutex> g(m);
        std::string type = ev["type"].asString();
        if (ev["session_id"].isString() && !ev["session_id"].asString().empty())
            res.sessionId = ev["session_id"].asString();

        if (type == "stream_event") {
            const json::Value& e = ev["event"];
            std::string et = e["type"].asString();
            if (et == "message_start") {
                streamMsgId = e["message"]["id"].asString();
            } else if (et == "content_block_start") {
                std::string bt = e["content_block"]["type"].asString();
                if (bt == "thinking" || bt == "redacted_thinking") sink.onStatus(i18n::tr("Réflexion…", "Thinking…"));
                else if (bt == "text") sink.onStatus("Rédaction…");
                else if (bt == "tool_use") sink.onStatus(i18n::tr("Prépare : ", "Preparing: ") + claudeToolLabel(e["content_block"]["name"].asString()));
            } else if (et == "content_block_delta" && e["delta"]["type"].asString() == "text_delta") {
                std::string t = e["delta"]["text"].asString();
                if (!t.empty()) {
                    streamedMsgs.insert(streamMsgId);
                    sink.onText(t);
                }
            }
        } else if (type == "assistant") {
            const json::Value& msg = ev["message"];
            std::string id = msg["id"].asString();
            if (ev["parent_tool_use_id"].isNull() && msg["usage"].isObject()) {
                const json::Value& u = msg["usage"];
                res.contextUsed = u["input_tokens"].asInt() + u["cache_creation_input_tokens"].asInt() +
                                  u["cache_read_input_tokens"].asInt() + u["output_tokens"].asInt();
                mainModel = msg["model"].asString();
            }
            for (auto& block : msg["content"].items()) {
                std::string bt = block["type"].asString();
                if (bt == "text") {
                    lastText = block["text"].asString();
                    if (!streamedMsgs.count(id)) sink.onText(block["text"].asString());
                } else if (bt == "tool_use") {
                    std::string name = block["name"].asString();
                    sink.onToolStart(block["id"].asString(), claudeToolLabel(name),
                                     claudeToolDetail(name, block["input"], cfg.workspace));
                    sink.onStatus(i18n::tr("Outil : ", "Tool: ") + claudeToolLabel(name));
                }
            }
        } else if (type == "user") {
            for (auto& block : ev["message"]["content"].items()) {
                if (block["type"].asString() != "tool_result") continue;
                sink.onToolEnd(block["tool_use_id"].asString(), !block["is_error"].asBool(),
                               util::truncateUtf8(toolResultText(block["content"]), kMaxToolOutput));
            }
        } else if (type == "rate_limit_event") {
            std::string st = ev["rate_limit_info"]["status"].asString();
            if (st == "rejected") sink.onStatus(i18n::tr("Limite d'utilisation Claude atteinte", "Claude usage limit reached"));
        } else if (type == "result") {
            gotResult = true;
            bool isError = ev["is_error"].asBool() || ev["subtype"].asString() != "success";
            res.finalText = ev["result"].isString() ? ev["result"].asString() : lastText;
            res.usage = ev["usage"];
            for (auto& mu : ev["modelUsage"].members()) {
                int64_t w = mu.second["contextWindow"].asInt();
                if (w > 0 && (mu.first == mainModel || res.contextWindow == 0)) res.contextWindow = w;
            }
            if (isError) {
                std::string sub = ev["subtype"].asString();
                res.error = !res.finalText.empty() ? res.finalText
                            : sub == "error_max_turns" ? std::string(i18n::tr("Nombre maximal de tours atteint.", "Maximum number of turns reached."))
                                                       : i18n::tr("Claude a signalé une erreur (", "Claude reported an error (") + sub + ").";
            } else {
                res.ok = true;
            }
        }
    };
    auto onErr = [&](const std::string& line) {
        std::lock_guard<std::mutex> g(m);
        if (stderrText.size() < 4000) stderrText += line + "\n";
    };

    ChildProcess proc;
    std::string startErr;
    if (!proc.start(util::buildCommandLine(tools.claude, claudeArgs(cfg, sessionId)), cfg.workspace, prompt, onLine,
                    onErr, &startErr)) {
        res.error = startErr;
        return res;
    }
    cancel.attach(&proc);
    DWORD code = proc.wait();
    cancel.detach();

    if (proc.killed() || cancel.cancelled()) {
        res.ok = false;
        res.cancelled = true;
        res.error = "Arrêté.";
        return res;
    }
    if (!gotResult) {
        res.ok = false;
        std::string e = util::trim(stderrText);
        res.error = e.empty() ? i18n::tr("Claude s'est arrêté sans réponse (code ", "Claude stopped without answering (code ") + std::to_string(code) + ")." : e;
    }
    if (res.finalText.empty()) res.finalText = lastText;
    return res;
}

// ----------------------------------------------------------------- Codex ---

// Extrait la commande utile d'un appel « powershell.exe -Command "..." ».
static std::string cleanCodexCommand(const std::string& cmd) {
    std::string lower = util::toLower(cmd);
    size_t p = lower.find("-command ");
    if (lower.find("powershell") != std::string::npos && p != std::string::npos) {
        std::string inner = util::trim(cmd.substr(p + 9));
        if (inner.size() >= 2 && inner.front() == '"' && inner.back() == '"') inner = inner.substr(1, inner.size() - 2);
        return inner;
    }
    return cmd;
}

static std::vector<std::wstring> codexArgs(const AgentConfig& cfg, const std::string& sessionId) {
    std::vector<std::wstring> a = {L"exec"};
    if (!sessionId.empty()) a.push_back(L"resume");
    a.push_back(L"--json");
    a.push_back(L"--skip-git-repo-check");
    std::wstring sandbox = cfg.canWrite ? L"workspace-write" : L"read-only";
    // « exec resume » n'accepte pas -s : la politique passe par -c.
    a.push_back(L"-c");
    a.push_back(L"sandbox_mode='" + sandbox + L"'");
    a.push_back(L"-c");
    a.push_back(L"approval_policy='never'");
    if (cfg.canWrite) {
        // Le développeur peut avoir besoin du réseau (npm install, pip...).
        a.push_back(L"-c");
        a.push_back(L"sandbox_workspace_write.network_access=true");
    }
    if (!cfg.model.empty()) { a.push_back(L"-m"); a.push_back(util::widen(cfg.model)); }
    if (!cfg.effort.empty()) {
        a.push_back(L"-c");
        a.push_back(L"model_reasoning_effort='" + util::widen(cfg.effort) + L"'");
    }
    if (sessionId.empty()) {
        a.push_back(L"-C");
        a.push_back(cfg.workspace);
    } else {
        a.push_back(util::widen(sessionId));
    }
    a.push_back(L"-");  // prompt lu sur stdin
    return a;
}

static AgentResult runCodex(const AgentConfig& cfg, const std::string& sessionId, const std::string& prompt,
                            AgentSink& sink, CancelToken& cancel) {
    AgentResult res;
    res.sessionId = sessionId;
    checks::Tools tools = checks::locate();
    if (tools.codex.empty()) { res.error = i18n::tr("Codex est introuvable.", "Codex was not found."); return res; }

    std::mutex m;
    std::string stderrText, lastError, finalAnswer, lastMessage;
    bool turnDone = false, turnFailed = false;
    std::set<std::string> startedTools;

    auto onLine = [&](const std::string& line) {
        json::Value ev;
        if (!json::tryParse(line, ev) || !ev.isObject()) return;
        std::lock_guard<std::mutex> g(m);
        std::string type = ev["type"].asString();
        const json::Value& it = ev["item"];
        std::string itType = it["type"].asString();
        std::string id = it["id"].asString();

        if (type == "thread.started") {
            res.sessionId = ev["thread_id"].asString();
        } else if (type == "turn.started") {
            sink.onStatus(i18n::tr("Réflexion…", "Thinking…"));
        } else if (type == "item.started" || type == "item.updated") {
            if (itType == "command_execution" && !startedTools.count(id)) {
                startedTools.insert(id);
                sink.onToolStart(id, "Commande", cleanCodexCommand(it["command"].asString()));
                sink.onStatus(i18n::tr("Exécute une commande…", "Running a command…"));
            } else if (itType == "mcp_tool_call" && !startedTools.count(id)) {
                startedTools.insert(id);
                sink.onToolStart(id, "Outil", it["server"].asString() + " · " + it["tool"].asString());
            } else if (itType == "web_search" && !startedTools.count(id)) {
                startedTools.insert(id);
                sink.onToolStart(id, "Recherche web", it["query"].asString());
            } else if (itType == "reasoning") {
                sink.onStatus(i18n::tr("Réflexion…", "Thinking…"));
            } else if (itType == "todo_list") {
                sink.onStatus(i18n::tr("Planifie ses tâches…", "Planning its tasks…"));
            }
        } else if (type == "item.completed") {
            if (itType == "agent_message") {
                std::string text = it["text"].asString();
                lastMessage = text;
                if (it["phase"].asString() == "final_answer") finalAnswer += (finalAnswer.empty() ? "" : "\n\n") + text;
                sink.onText(text + "\n\n");
                sink.onStatus("Rédaction…");
            } else if (itType == "command_execution") {
                if (!startedTools.count(id)) {
                    startedTools.insert(id);
                    sink.onToolStart(id, "Commande", cleanCodexCommand(it["command"].asString()));
                }
                bool ok = it["exit_code"].isNumber() ? it["exit_code"].asInt() == 0 : it["status"].asString() == "completed";
                sink.onToolEnd(id, ok, util::truncateUtf8(it["aggregated_output"].asString(), kMaxToolOutput));
            } else if (itType == "file_change") {
                std::string detail;
                for (auto& c : it["changes"].items()) {
                    std::string kind = c["kind"].asString();
                    std::string verb = kind == "add" ? "+ " : kind == "delete" ? "− " : "~ ";
                    detail += verb + relPath(c["path"].asString(), cfg.workspace) + "\n";
                }
                sink.onToolStart(id, "Modification", util::trim(detail));
                sink.onToolEnd(id, it["status"].asString() != "failed", "");
            } else if (itType == "mcp_tool_call" || itType == "web_search") {
                if (!startedTools.count(id)) {
                    startedTools.insert(id);
                    sink.onToolStart(id, itType == "web_search" ? "Recherche web" : "Outil",
                                     itType == "web_search" ? it["query"].asString() : it["tool"].asString());
                }
                sink.onToolEnd(id, it["status"].asString() != "failed", "");
            } else if (itType == "todo_list") {
                std::string d;
                for (auto& t : it["items"].items())
                    d += std::string(t["completed"].asBool() ? "[x] " : "[ ] ") + t["text"].asString() + "\n";
                if (!d.empty()) {
                    sink.onToolStart(id, "Tâches", util::trim(d));
                    sink.onToolEnd(id, true, "");
                }
            } else if (itType == "error") {
                lastError = it["message"].asString();
            }
        } else if (type == "turn.completed") {
            turnDone = true;
            res.usage = ev["usage"];
        } else if (type == "turn.failed") {
            turnFailed = true;
            lastError = ev["error"]["message"].asString();
        } else if (type == "error") {
            lastError = ev["message"].asString();
            sink.onStatus(util::truncateUtf8(lastError, 140));
        }
    };
    auto onErr = [&](const std::string& line) {
        std::lock_guard<std::mutex> g(m);
        if (line.find("Reading additional input from stdin") != std::string::npos) return;
        if (stderrText.size() < 4000) stderrText += line + "\n";
    };

    ChildProcess proc;
    std::string startErr;
    if (!proc.start(util::buildCommandLine(tools.codex, codexArgs(cfg, sessionId)), cfg.workspace, prompt, onLine, onErr,
                    &startErr)) {
        res.error = startErr;
        return res;
    }
    cancel.attach(&proc);
    DWORD code = proc.wait();
    cancel.detach();

    if (proc.killed() || cancel.cancelled()) {
        res.cancelled = true;
        res.error = "Arrêté.";
        return res;
    }
    res.finalText = !finalAnswer.empty() ? finalAnswer : lastMessage;
    json::Value info = usage::codexThreadInfo(res.sessionId);
    if (info.has("window")) {
        res.contextUsed = info["used"].asInt();
        res.contextWindow = info["window"].asInt();
    }
    if (info["limits"].isObject()) usage::setCodexLimits(info["limits"]);
    if (turnDone && !turnFailed) {
        res.ok = true;
    } else {
        std::string e = !lastError.empty() ? lastError : util::trim(stderrText);
        res.error = e.empty() ? i18n::tr("Codex s'est arrêté sans réponse (code ", "Codex stopped without answering (code ") + std::to_string(code) + ")." : e;
    }
    return res;
}

AgentResult runAgent(const AgentConfig& cfg, const std::string& sessionId, const std::string& prompt, AgentSink& sink,
                     CancelToken& cancel) {
    if (cancel.cancelled()) {
        AgentResult r;
        r.cancelled = true;
        r.error = "Arrêté.";
        return r;
    }
    return cfg.kind == AgentKind::Claude ? runClaude(cfg, sessionId, prompt, sink, cancel)
                                         : runCodex(cfg, sessionId, prompt, sink, cancel);
}
