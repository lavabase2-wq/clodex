#include "usage.hpp"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <regex>
#include <thread>

#include "checks.hpp"
#include "process.hpp"
#include "i18n.hpp"
#include "util.hpp"

namespace usage {
namespace {

Emit g_emit;
std::mutex g_m;
json::Value g_limits = json::Value::object();
json::Value g_commands = json::Value::object();
std::atomic<int64_t> g_lastClaude{0}, g_lastCodex{0};
std::atomic<bool> g_busyClaude{false}, g_busyCodex{false};

void emitLimits() {
    json::Value v = json::Value::object();
    v.set("type", "limits").set("limits", limits());
    if (g_emit) g_emit(v);
}
void emitCommands() {
    json::Value v = json::Value::object();
    v.set("type", "commands").set("commands", commands());
    if (g_emit) g_emit(v);
}

// ------------------------------------------------------- descriptions « / »

// Lit « description: » dans l'en-tête YAML d'un fichier Markdown.
std::string frontDescription(const std::wstring& path) {
    std::string s;
    if (!util::readFile(path, s)) return "";
    if (s.rfind("---", 0) != 0) return "";
    size_t end = s.find("\n---", 3);
    std::string head = s.substr(0, end == std::string::npos ? std::min<size_t>(s.size(), 4000) : end);
    size_t p = head.find("\ndescription:");
    if (p == std::string::npos) return "";
    p += 13;
    size_t nl = head.find('\n', p);
    std::string v = util::trim(head.substr(p, nl == std::string::npos ? std::string::npos : nl - p));
    if (v == ">" || v == "|" || v == ">-" || v == "|-" || v.empty()) {
        // Valeur sur plusieurs lignes indentées.
        v.clear();
        while (nl != std::string::npos) {
            size_t n2 = head.find('\n', nl + 1);
            std::string l = head.substr(nl + 1, n2 == std::string::npos ? std::string::npos : n2 - nl - 1);
            if (l.empty() || (l[0] != ' ' && l[0] != '\t')) break;
            v += (v.empty() ? "" : " ") + util::trim(l);
            nl = n2;
        }
    }
    if (v.size() >= 2 && (v.front() == '"' || v.front() == '\'') && v.back() == v.front()) v = v.substr(1, v.size() - 2);
    return util::truncateUtf8(v, 160);
}

std::wstring baseName(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? p : p.substr(s + 1);
}

// Parcourt un dossier : SKILL.md (nom = dossier parent) et commands/*.md.
void scanDescriptions(const std::wstring& dir, std::map<std::string, std::string>& out, int depth) {
    if (depth < 0) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    bool isCommands = util::toLower(util::narrow(baseName(dir))) == "commands";
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L".." || n == L"node_modules" || n == L".git") continue;
        std::wstring full = dir + L"\\" + n;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            scanDescriptions(full, out, depth - 1);
        } else if (_wcsicmp(n.c_str(), L"SKILL.md") == 0) {
            std::string key = util::narrow(baseName(dir));
            if (!out.count(key)) out[key] = frontDescription(full);
        } else if (isCommands && n.size() > 3 && _wcsicmp(n.c_str() + n.size() - 3, L".md") == 0) {
            std::string key = util::narrow(n.substr(0, n.size() - 3));
            if (!out.count(key)) out[key] = frontDescription(full);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

const std::map<std::string, std::string>& builtinClaude() {
    static const std::map<std::string, std::string> m = {
        {"compact", i18n::tr("Résume la conversation pour libérer du contexte", "Summarize the conversation to free up context")},
        {"clear", i18n::tr("Repart d'une conversation vide", "Start from an empty conversation")},
        {"context", i18n::tr("Montre ce qui occupe le contexte", "Show what fills the context")},
        {"usage", i18n::tr("Affiche vos limites d'utilisation", "Show your usage limits")},
        {"cost", i18n::tr("Coût et durée de la session", "Session cost and duration")},
        {"init", i18n::tr("Crée un CLAUDE.md qui décrit le projet", "Create a CLAUDE.md describing the project")},
        {"review", i18n::tr("Revue d'une pull request", "Review a pull request")},
        {"code-review", i18n::tr("Revue du diff en cours", "Review the current diff")},
        {"security-review", i18n::tr("Revue de sécurité des changements", "Security review of the changes")},
        {"simplify", i18n::tr("Simplifie le code modifié", "Simplify the changed code")},
        {"verify", i18n::tr("Vérifie que le travail fonctionne", "Check that the work runs")},
        {"debug", i18n::tr("Aide au débogage", "Debugging help")},
        {"insights", i18n::tr("Analyse de vos sessions", "Analysis of your sessions")},
        {"recap", i18n::tr("Récapitulatif de la session", "Session recap")},
        {"model", i18n::tr("Change de modèle", "Switch model")},
        {"effort", i18n::tr("Change l'effort de raisonnement", "Change reasoning effort")},
        {"memory", i18n::tr("Modifie la mémoire du projet", "Edit project memory")},
        {"agents", i18n::tr("Gère les sous-agents", "Manage subagents")},
        {"mcp", i18n::tr("Serveurs MCP", "MCP servers")},
        {"doctor", i18n::tr("Diagnostic de l'installation", "Check the installation")},
        {"loop", i18n::tr("Répète une tâche à intervalle", "Repeat a task on an interval")},
        {"goal", i18n::tr("Fixe un objectif à atteindre", "Set a goal to reach")},
        {"batch", i18n::tr("Lance un travail en lot", "Run a batch job")},
        {"advisor", i18n::tr("Demande l'avis d'un conseiller", "Ask an advisor")},
    };
    return m;
}

// ---------------------------------------------------------------- Claude

json::Value parseClaudeUsage(const std::string& text) {
    // « Current session: 38% used · resets Dec 13, 9:20pm (America/Los_Angeles) »
    json::Value windows = json::Value::array();
    static const std::regex re(R"(Current ([^:\n]+):\s*(\d+)%\s*used([^\n]*))");
    static const std::regex reset(R"(resets\s+([^(\n]+?)\s*(?:\(([^)]+)\))?\s*$)");
    for (std::sregex_iterator it(text.begin(), text.end(), re), end; it != end; ++it) {
        std::string what = util::trim((*it)[1].str());
        std::string lw = util::toLower(what);
        json::Value w = json::Value::object();
        std::string label = what, id = what;
        if (lw.find("session") != std::string::npos) { label = i18n::tr("Session (5 h)", "Session (5 h)"); id = "session"; }
        else if (lw.find("week") != std::string::npos) {
            id = "week";
            std::smatch sm;
            std::string scope;
            static const std::regex paren(R"(\(([^)]+)\))");
            if (std::regex_search(what, sm, paren)) scope = sm[1].str();
            label = scope.empty() || util::toLower(scope) == "all models" ? std::string(i18n::tr("Semaine", "Week")) : i18n::tr("Semaine · ", "Week · ") + scope;
            if (!scope.empty() && util::toLower(scope) != "all models") id = "week:" + scope;
        }
        w.set("id", id).set("label", label).set("usedPercent", std::stoi((*it)[2].str()));
        std::string rest = (*it)[3].str();
        std::smatch rm;
        if (std::regex_search(rest, rm, reset)) {
            w.set("resetsText", util::trim(rm[1].str()));
            if (rm[2].matched) w.set("resetsTz", rm[2].str());
        }
        windows.push(w);
    }
    return windows;
}

std::wstring tempCwd() {
    std::wstring d = util::appDataDir() + L"\\tmp";
    util::ensureDir(d);
    return d;
}

// ---------------------------------------------------------------- Codex

json::Value codexWindow(const json::Value& w, bool camel) {
    json::Value o = json::Value::object();
    if (!w.isObject()) return json::Value();
    double used = camel ? w["usedPercent"].asNumber() : w["used_percent"].asNumber();
    int64_t mins = camel ? w["windowDurationMins"].asInt() : w["window_minutes"].asInt();
    int64_t resets = camel ? w["resetsAt"].asInt() : w["resets_at"].asInt();
    std::string label = mins == 300 ? std::string("Session (5 h)") : mins == 10080 ? std::string(i18n::tr("Semaine", "Week"))
                        : mins % 1440 == 0 ? std::to_string(mins / 1440) + i18n::tr(" j", " d")
                                           : std::to_string(mins / 60) + " h";
    o.set("id", mins == 300 ? "session" : mins == 10080 ? "week" : std::to_string(mins))
        .set("label", label)
        .set("usedPercent", used)
        .set("resetsAt", resets);
    return o;
}

void setCodexWindows(const json::Value& rl, bool camel) {
    json::Value windows = json::Value::array();
    json::Value p = codexWindow(rl["primary"], camel), s = codexWindow(rl["secondary"], camel);
    if (p.isObject()) windows.push(p);
    if (s.isObject()) windows.push(s);
    std::lock_guard<std::mutex> g(g_m);
    json::Value c = g_limits["codex"].isObject() ? g_limits["codex"] : json::Value::object();
    c.set("windows", windows).set("updated", util::nowMs());
    std::string plan = rl[camel ? "planType" : "plan_type"].asString();
    if (!plan.empty()) c.set("plan", plan);
    g_limits.set("codex", c);
}

}  // namespace

void init(Emit emit) { g_emit = std::move(emit); }

json::Value limits() {
    std::lock_guard<std::mutex> g(g_m);
    return g_limits;
}
json::Value commands() {
    std::lock_guard<std::mutex> g(g_m);
    return g_commands;
}

void refreshClaude(const std::wstring& cwd) {
    checks::Tools t = checks::locate();
    if (t.claude.empty()) return;
    std::mutex m;
    json::Value init;
    std::string result;
    ChildProcess p;
    std::wstring dir = cwd.empty() || !util::dirExists(cwd) ? tempCwd() : cwd;
    bool ok = p.start(
        util::buildCommandLine(t.claude, {L"-p", L"--output-format", L"stream-json", L"--verbose",
                                          L"--no-session-persistence"}),
        dir, "/usage",
        [&](const std::string& line) {
            json::Value ev;
            if (!json::tryParse(line, ev)) return;
            std::lock_guard<std::mutex> g(m);
            if (ev["type"].asString() == "system" && ev["subtype"].asString() == "init") init = ev;
            if (ev["type"].asString() == "result" && ev["result"].isString()) result = ev["result"].asString();
        },
        nullptr);
    if (!ok) return;
    std::atomic<bool> done{false};
    std::thread dog([&] {
        for (int i = 0; i < 300 && !done; ++i) Sleep(100);
        if (!done) p.kill();
    });
    p.wait();
    done = true;
    dog.join();

    json::Value windows = parseClaudeUsage(result);
    {
        std::lock_guard<std::mutex> g(g_m);
        json::Value c = g_limits["claude"].isObject() ? g_limits["claude"] : json::Value::object();
        if (windows.size() > 0) c.set("windows", windows).set("updated", util::nowMs());
        if (init["model"].isString()) c.set("defaultModel", init["model"].asString());
        g_limits.set("claude", c);
    }

    if (init.isObject()) {
        std::map<std::string, std::string> desc;
        std::wstring home = util::homeDir();
        if (!cwd.empty()) scanDescriptions(cwd + L"\\.claude", desc, 3);
        scanDescriptions(home + L"\\.claude\\skills", desc, 2);
        scanDescriptions(home + L"\\.claude\\commands", desc, 1);
        scanDescriptions(home + L"\\.claude\\plugins\\cache", desc, 7);
        // Commandes intégrées d'abord (dans l'ordre de la table), puis skills et plugins.
        json::Value list = json::Value::array(), rest = json::Value::array();
        for (auto& c : init["slash_commands"].items()) {
            std::string name = c.asString();
            if (name.empty() || name.rfind("__", 0) == 0 || name == "heapdump" || name.find("workflow-launch") == 0)
                continue;
            std::string key = name;
            size_t colon = key.rfind(':');
            if (colon != std::string::npos) key = key.substr(colon + 1);
            std::string d;
            auto b = builtinClaude().find(name);
            if (b != builtinClaude().end()) d = b->second;
            else if (desc.count(name)) d = desc[name];
            else if (desc.count(key)) d = desc[key];
            json::Value o = json::Value::object();
            o.set("name", name).set("desc", d).set("insert", "/" + name);
            (b != builtinClaude().end() ? list : rest).push(o);
        }
        for (auto& o : rest.items()) list.push(o);
        std::lock_guard<std::mutex> g(g_m);
        g_commands.set("claude", list);
    }
    emitLimits();
    emitCommands();
}

void refreshCodex(const std::wstring& cwd) {
    checks::Tools t = checks::locate();
    if (t.codex.empty()) return;
    std::mutex m;
    std::condition_variable cv;
    json::Value rate, skills, config;
    bool gotRate = false, gotSkills = false, gotConfig = false;
    ChildProcess p;
    p.keepStdinOpen();
    json::Value cwds = json::Value::array();
    if (!cwd.empty() && util::dirExists(cwd)) cwds.push(util::narrow(cwd));
    json::Value skillParams = json::Value::object();
    if (cwds.size()) skillParams.set("cwds", cwds);
    json::Value r3 = json::Value::object();
    r3.set("jsonrpc", "2.0").set("id", 3).set("method", "skills/list").set("params", skillParams);
    std::string req =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"clientInfo\":{\"name\":\"clodex\","
        "\"version\":\"1.0\"}}}\n{\"jsonrpc\":\"2.0\",\"method\":\"initialized\"}\n"
        "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"account/rateLimits/read\"}\n" +
        r3.dump() + "\n{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"config/read\",\"params\":{}}\n";
    bool ok = p.start(
        util::buildCommandLine(t.codex, {L"app-server"}), cwd.empty() ? tempCwd() : cwd, req,
        [&](const std::string& line) {
            json::Value ev;
            if (!json::tryParse(line, ev)) return;
            std::lock_guard<std::mutex> g(m);
            if (ev["id"].asInt() == 2) { rate = ev["result"]; gotRate = true; }
            if (ev["id"].asInt() == 3) { skills = ev["result"]; gotSkills = true; }
            if (ev["id"].asInt() == 4) { config = ev["result"]; gotConfig = true; }
            cv.notify_all();
        },
        nullptr);
    if (!ok) return;
    {
        std::unique_lock<std::mutex> lk(m);
        cv.wait_for(lk, std::chrono::seconds(20), [&] { return gotRate && gotSkills && gotConfig; });
    }
    p.kill();
    p.wait();

    if (rate.isObject() && rate["rateLimits"].isObject()) setCodexWindows(rate["rateLimits"], true);
    std::string defModel = config["config"]["model"].asString();
    if (!defModel.empty()) {
        std::lock_guard<std::mutex> g(g_m);
        json::Value c = g_limits["codex"].isObject() ? g_limits["codex"] : json::Value::object();
        c.set("defaultModel", defModel);
        g_limits.set("codex", c);
    }

    json::Value list = json::Value::array();
    auto add = [&](const std::string& name, const std::string& d, const std::string& insert) {
        json::Value o = json::Value::object();
        o.set("name", name).set("desc", d).set("insert", insert);
        list.push(o);
    };
    // Commandes gérées par Clodex (Codex n'interprète pas « / » en mode non interactif).
    add("review", i18n::tr("Revue de code des changements en cours", "Code review of the current changes"), "/review");
    add("init", i18n::tr("Crée un AGENTS.md qui décrit le projet", "Create an AGENTS.md describing the project"), "/init");
    add("compact", i18n::tr("Repart d'une session neuve avec un résumé", "Start a fresh session with a summary"), "/compact");
    for (auto& entry : skills["data"].items()) {
        for (auto& s : entry["skills"].items()) {
            if (s.has("enabled") && !s["enabled"].asBool()) continue;
            std::string name = s["name"].asString();
            std::string key = name;
            size_t colon = key.rfind(':');
            if (colon != std::string::npos) key = key.substr(colon + 1);
            std::string d = s["interface"]["shortDescription"].asString();
            if (d.empty()) d = util::truncateUtf8(s["description"].asString(), 160);
            add(key, d, "$" + key);
        }
        break;
    }
    {
        std::lock_guard<std::mutex> g(g_m);
        g_commands.set("codex", list);
    }
    emitLimits();
    emitCommands();
}

void refreshAsync(bool claude, bool codex, const std::wstring& cwd) {
    int64_t now = util::nowMs();
    if (claude && now - g_lastClaude > 20000 && !g_busyClaude.exchange(true)) {
        g_lastClaude = now;
        std::thread([cwd] { refreshClaude(cwd); g_busyClaude = false; }).detach();
    }
    if (codex && now - g_lastCodex > 20000 && !g_busyCodex.exchange(true)) {
        g_lastCodex = now;
        std::thread([cwd] { refreshCodex(cwd); g_busyCodex = false; }).detach();
    }
}

void setCodexLimits(const json::Value& rl) {
    if (!rl.isObject()) return;
    setCodexWindows(rl, false);
    emitLimits();
}

json::Value codexThreadInfo(const std::string& threadId) {
    json::Value out = json::Value::object();
    if (threadId.empty()) return out;
    std::wstring root = util::homeDir() + L"\\.codex\\sessions";
    std::wstring want = util::widen(threadId) + L".jsonl";
    // Dossiers AAAA\MM\JJ, du plus récent au plus ancien.
    auto listDirs = [](const std::wstring& d) {
        std::vector<std::wstring> v;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return v;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') v.push_back(fd.cFileName);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
        std::sort(v.rbegin(), v.rend());
        return v;
    };
    std::wstring found;
    int checked = 0;
    for (auto& y : listDirs(root)) {
        for (auto& mo : listDirs(root + L"\\" + y)) {
            for (auto& d : listDirs(root + L"\\" + y + L"\\" + mo)) {
                std::wstring dir = root + L"\\" + y + L"\\" + mo + L"\\" + d;
                WIN32_FIND_DATAW fd;
                HANDLE h = FindFirstFileW((dir + L"\\*" + want).c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) {
                    found = dir + L"\\" + fd.cFileName;
                    FindClose(h);
                }
                if (!found.empty() || ++checked > 10) goto done;
            }
        }
    }
done:
    if (found.empty()) return out;
    std::string s;
    if (!util::readFile(found, s)) return out;
    size_t pos = s.rfind("\"token_count\"");
    if (pos == std::string::npos) return out;
    size_t a = s.rfind('\n', pos);
    size_t b = s.find('\n', pos);
    json::Value ev;
    if (!json::tryParse(s.substr(a == std::string::npos ? 0 : a + 1, b == std::string::npos ? std::string::npos : b - a - 1),
                        ev))
        return out;
    const json::Value& pl = ev["payload"];
    const json::Value& last = pl["info"]["last_token_usage"];
    int64_t used = last["input_tokens"].asInt() + last["output_tokens"].asInt();
    out.set("used", used).set("window", pl["info"]["model_context_window"].asInt());
    if (pl["rate_limits"].isObject()) out.set("limits", pl["rate_limits"]);
    return out;
}

}  // namespace usage
