#include "checks.hpp"

#include <windows.h>

#include <thread>

#include "process.hpp"
#include "i18n.hpp"
#include "util.hpp"

namespace checks {

Tools locate() {
    util::refreshPath();
    Tools t;
    t.node = util::findExecutable(L"node");
    t.npm = util::findExecutable(L"npm");
    t.claude = util::findExecutable(L"claude");
    t.codex = util::findExecutable(L"codex");
    return t;
}

bool claudePlanOk(const std::string& plan) {
    std::string p = util::toLower(plan);
    return p == "pro" || p == "max" || p == "team" || p == "enterprise";
}

bool codexPlanOk(const std::string& plan) {
    std::string p = util::toLower(plan);
    return p == "plus" || p == "pro" || p == "prolite" || p == "business" || p == "team" || p == "enterprise" ||
           p == "edu" || p == "education";
}

static std::string planLabel(const std::string& plan) {
    if (plan.empty()) return "inconnu";
    std::string p = util::toLower(plan);
    if (p == "pro") return "Pro";
    if (p == "max") return "Max";
    if (p == "plus") return "Plus";
    if (p == "free") return i18n::tr("Gratuit", "Free");
    if (p == "team") return "Team";
    if (p == "business") return "Business";
    if (p == "enterprise") return "Enterprise";
    std::string out = plan;
    out[0] = static_cast<char>(toupper(static_cast<unsigned char>(out[0])));
    return out;
}

static std::string firstLine(const std::string& s) {
    std::string t = util::trim(s);
    size_t n = t.find('\n');
    return util::trim(n == std::string::npos ? t : t.substr(0, n));
}

static json::Value item(const std::string& id, const std::string& label, const std::string& status,
                        const std::string& detail, const std::string& fixKind = "", const std::string& fixLabel = "") {
    json::Value v = json::Value::object();
    v.set("id", id).set("label", label).set("status", status).set("detail", detail);
    if (!fixKind.empty()) {
        json::Value f = json::Value::object();
        f.set("kind", fixKind).set("label", fixLabel);
        v.set("fix", f);
    }
    return v;
}

// Décode la partie « payload » d'un JWT (base64url) — utilisé uniquement pour
// lire le champ du forfait ChatGPT ; aucun jeton n'est transmis ni conservé.
static std::string base64UrlDecode(const std::string& in) {
    std::string s = in;
    for (auto& c : s) {
        if (c == '-') c = '+';
        else if (c == '_') c = '/';
    }
    while (s.size() % 4) s += '=';
    static const std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int val = 0, bits = -8;
    for (char c : s) {
        if (c == '=') break;
        size_t pos = chars.find(c);
        if (pos == std::string::npos) return {};
        val = (val << 6) + static_cast<int>(pos);
        bits += 6;
        if (bits >= 0) {
            out += static_cast<char>((val >> bits) & 0xFF);
            bits -= 8;
        }
    }
    return out;
}

static std::wstring codexHome() {
    wchar_t buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"CODEX_HOME", buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return std::wstring(buf, n);
    return util::homeDir() + L"\\.codex";
}

static std::string codexPlanFromAuthFile() {
    std::string raw;
    if (!util::readFile(codexHome() + L"\\auth.json", raw)) return {};
    json::Value auth;
    if (!json::tryParse(raw, auth)) return {};
    const json::Value& idTok = auth["tokens"]["id_token"];
    std::string jwt = idTok.isString() ? idTok.asString() : idTok["raw_jwt"].asString();
    size_t a = jwt.find('.');
    size_t b = jwt.find('.', a + 1);
    if (a == std::string::npos || b == std::string::npos) return {};
    json::Value claims;
    if (!json::tryParse(base64UrlDecode(jwt.substr(a + 1, b - a - 1)), claims)) return {};
    return claims["https://api.openai.com/auth"]["chatgpt_plan_type"].asString();
}

json::Value runAll() {
    Tools t = locate();
    json::Value items = json::Value::array();
    bool ready = true;
    json::Value claudeInfo = json::Value::object();
    json::Value codexInfo = json::Value::object();

    // Les vérifications indépendantes tournent en parallèle.
    CaptureResult nodeV, claudeV, codexV, claudeAuth, codexAuth;
    std::thread th1([&] { if (!t.node.empty()) nodeV = runCapture(t.node, {L"--version"}, 15000); });
    std::thread th2([&] {
        if (t.claude.empty()) return;
        claudeV = runCapture(t.claude, {L"--version"}, 30000);
        claudeAuth = runCapture(t.claude, {L"auth", L"status"}, 30000);
    });
    std::thread th3([&] {
        if (t.codex.empty()) return;
        codexV = runCapture(t.codex, {L"--version"}, 30000);
        codexAuth = runCapture(t.codex, {L"login", L"status"}, 30000);
    });
    th1.join();
    th2.join();
    th3.join();

    // 1. Node.js (requis pour installer et exécuter Codex via npm).
    if (t.node.empty() || t.npm.empty()) {
        items.push(item("node", "Node.js", t.codex.empty() ? "error" : "warn",
                        i18n::tr("Node.js et npm sont nécessaires pour installer Codex", "Node.js and npm are needed to install Codex"),
                        "install", i18n::tr("Installer Node.js", "Install Node.js")));
        if (t.codex.empty()) ready = false;
    } else {
        items.push(item("node", "Node.js", "ok", firstLine(nodeV.out)));
    }

    // 2. Claude Code installé.
    if (t.claude.empty()) {
        ready = false;
        items.push(item("claude", "Claude Code", "error", i18n::tr("Non installé", "Not installed"), "install",
                        i18n::tr("Installer Claude Code", "Install Claude Code")));
        items.push(item("claude_auth", i18n::tr("Compte Claude", "Claude account"), "error",
                        i18n::tr("Installez d'abord Claude Code", "Install Claude Code first")));
    } else {
        std::string v = firstLine(claudeV.out);
        items.push(item("claude", "Claude Code", claudeV.exitCode == 0 && !v.empty() ? "ok" : "warn",
                        v.empty() ? std::string(i18n::tr("Installé, version illisible", "Installed, unreadable version")) : v));

        // 3. Compte Claude + forfait.
        json::Value st;
        bool parsed = json::tryParse(util::trim(claudeAuth.out), st) && st.isObject();
        bool loggedIn = parsed && st["loggedIn"].asBool();
        std::string method = parsed ? st["authMethod"].asString() : "";
        std::string plan = parsed ? st["subscriptionType"].asString() : "";
        if (plan.empty() && parsed) plan = st["planTier"].asString();
        claudeInfo.set("plan", plan).set("email", parsed ? st["email"].asString() : "");
        if (!loggedIn) {
            ready = false;
            items.push(item("claude_auth", i18n::tr("Compte Claude", "Claude account"), "error", i18n::tr("Non connecté", "Not signed in"),
                            "login", i18n::tr("Se connecter", "Sign in")));
        } else if (method != "claude.ai") {
            ready = false;
            items.push(item("claude_auth", i18n::tr("Compte Claude", "Claude account"), "error",
                            i18n::tr("Connecté par clé API (" + method + ") : Clodex exige un abonnement Claude Pro ou Max",
                                     "Signed in with an API key (" + method + "): Clodex needs a Claude Pro or Max plan"),
                            "login", i18n::tr("Se connecter avec claude.ai", "Sign in with claude.ai")));
        } else if (!claudePlanOk(plan)) {
            ready = false;
            items.push(item("claude_auth", i18n::tr("Compte Claude", "Claude account"), "error",
                            i18n::tr("Forfait " + planLabel(plan) + " : Claude Pro ou supérieur requis",
                                     planLabel(plan) + " plan: Claude Pro or higher required"),
                            "login", i18n::tr("Changer de compte", "Switch account")));
        } else {
            std::string email = st["email"].asString();
            items.push(item("claude_auth", i18n::tr("Compte Claude", "Claude account"), "ok",
                            "Claude " + planLabel(plan) + (email.empty() ? "" : " · " + email)));
        }
    }

    // 4. Codex installé.
    if (t.codex.empty()) {
        ready = false;
        items.push(item("codex", "Codex CLI", "error", i18n::tr("Non installé", "Not installed"), "install",
                        i18n::tr("Installer Codex", "Install Codex")));
        items.push(item("codex_auth", i18n::tr("Compte ChatGPT", "ChatGPT account"), "error",
                        i18n::tr("Installez d'abord Codex", "Install Codex first")));
    } else {
        std::string v = firstLine(codexV.out);
        items.push(item("codex", "Codex CLI", codexV.exitCode == 0 && !v.empty() ? "ok" : "warn",
                        v.empty() ? std::string(i18n::tr("Installé, version illisible", "Installed, unreadable version")) : v));

        // 5. Compte ChatGPT + forfait.
        std::string status = util::toLower(codexAuth.out + "\n" + codexAuth.err);
        bool chatgpt = status.find("logged in using chatgpt") != std::string::npos;
        bool apiKey = status.find("api key") != std::string::npos && !chatgpt;
        std::string plan = chatgpt ? codexPlanFromAuthFile() : "";
        codexInfo.set("plan", plan);
        if (apiKey) {
            ready = false;
            items.push(item("codex_auth", i18n::tr("Compte ChatGPT", "ChatGPT account"), "error",
                            i18n::tr("Connecté par clé API : Clodex exige un abonnement ChatGPT Plus ou supérieur",
                                     "Signed in with an API key: Clodex needs a ChatGPT Plus plan or higher"),
                            "login", i18n::tr("Se connecter avec ChatGPT", "Sign in with ChatGPT")));
        } else if (!chatgpt) {
            ready = false;
            items.push(item("codex_auth", i18n::tr("Compte ChatGPT", "ChatGPT account"), "error", i18n::tr("Non connecté", "Not signed in"),
                            "login", i18n::tr("Se connecter", "Sign in")));
        } else if (plan.empty()) {
            items.push(item("codex_auth", i18n::tr("Compte ChatGPT", "ChatGPT account"), "warn",
                            i18n::tr("Connecté avec ChatGPT, forfait non vérifiable. Plus ou supérieur requis.",
                                     "Signed in with ChatGPT, plan could not be checked. Plus or higher required.")));
        } else if (!codexPlanOk(plan)) {
            ready = false;
            items.push(item("codex_auth", i18n::tr("Compte ChatGPT", "ChatGPT account"), "error",
                            i18n::tr("Forfait " + planLabel(plan) + " : ChatGPT Plus ou supérieur requis",
                                     planLabel(plan) + " plan: ChatGPT Plus or higher required"),
                            "login", i18n::tr("Changer de compte", "Switch account")));
        } else {
            items.push(item("codex_auth", i18n::tr("Compte ChatGPT", "ChatGPT account"), "ok", "ChatGPT " + planLabel(plan)));
        }
    }

    json::Value out = json::Value::object();
    out.set("items", items).set("ready", ready).set("claude", claudeInfo).set("codex", codexInfo);
    return out;
}

// Exécute une commande d'installation en relayant sa sortie dans l'interface.
static bool runLogged(const std::string& id, const std::wstring& exe, const std::vector<std::wstring>& args,
                      const Emit& emit) {
    auto log = [&](const std::string& line) {
        if (util::trim(line).empty()) return;
        json::Value m = json::Value::object();
        m.set("type", "fixLog").set("id", id).set("line", util::truncateUtf8(line, 600));
        emit(m);
    };
    log("> " + util::narrow(util::buildCommandLine(exe, args)));
    ChildProcess p;
    std::string err;
    if (!p.start(util::buildCommandLine(exe, args), util::homeDir(), "", log, log, &err)) {
        log(err);
        return false;
    }
    DWORD code = p.wait();
    log(code == 0 ? std::string(i18n::tr("Terminé.", "Done.")) : i18n::tr("Échec (code ", "Failed (code ") + std::to_string(code) + ").");
    return code == 0;
}

// Ouvre une console visible pour une connexion interactive et attend sa fermeture.
static bool runInteractive(const std::string& id, const std::wstring& exe, const std::vector<std::wstring>& args,
                           const std::wstring& title, const Emit& emit) {
    json::Value m = json::Value::object();
    m.set("type", "fixLog").set("id", id).set("line", i18n::tr("Connexion : validez-la dans la page qui s'ouvre dans votre "
                                                               "navigateur. La fenêtre se fermera toute seule.",
                                                               "Sign-in: confirm it on the page that opens in your browser. "
                                                               "This window will close by itself."));
    emit(m);
    // La console se ferme seule si la connexion réussit ; en cas d'échec elle
    // reste ouverte (pause) pour que l'erreur reste lisible.
    // cmd.exe exécute directement .exe comme .cmd : pas de second cmd imbriqué.
    std::wstring inner = L"\"" + exe + L"\"";
    for (auto& a : args) inner += L" " + util::quoteArg(a);
    std::wstring cmd = L"cmd.exe /d /s /c \"" + inner + L" || (echo. & echo " +
                       std::wstring(i18n::tr(L"La connexion a echoue. Appuyez sur une touche pour fermer.",
                                              L"Sign-in failed. Press any key to close.")) +
                       L" & pause >nul)\"";
    HANDLE h = launchInConsole(cmd, title);
    if (!h) return false;
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
    return true;
}

bool fix(const std::string& id, const Emit& emit) {
    Tools t = locate();
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring powershell = std::wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    bool ok = false;

    if (id == "node") {
        std::wstring winget = util::findExecutable(L"winget");
        if (winget.empty()) {
            json::Value m = json::Value::object();
            m.set("type", "fixLog").set("id", id).set(
                "line", "winget est introuvable : installez Node.js LTS depuis https://nodejs.org puis relancez.");
            emit(m);
            return false;
        }
        ok = runLogged(id, winget,
                       {L"install", L"-e", L"--id", L"OpenJS.NodeJS.LTS", L"--accept-source-agreements",
                        L"--accept-package-agreements", L"--disable-interactivity"},
                       emit);
    } else if (id == "claude") {
        // Installeur natif officiel de Claude Code ; npm en secours.
        ok = runLogged(id, powershell,
                       {L"-NoProfile", L"-ExecutionPolicy", L"Bypass", L"-Command", L"irm https://claude.ai/install.ps1 | iex"},
                       emit);
        if (!ok && !t.npm.empty()) ok = runLogged(id, t.npm, {L"install", L"-g", L"@anthropic-ai/claude-code"}, emit);
    } else if (id == "codex") {
        if (t.npm.empty()) {
            json::Value m = json::Value::object();
            m.set("type", "fixLog").set("id", id).set("line", i18n::tr("npm est introuvable : installez d'abord Node.js.", "npm not found: install Node.js first."));
            emit(m);
            return false;
        }
        ok = runLogged(id, t.npm, {L"install", L"-g", L"@openai/codex"}, emit);
    } else if (id == "claude_auth") {
        if (t.claude.empty()) return false;
        ok = runInteractive(id, t.claude, {L"auth", L"login"}, i18n::tr(L"Clodex - Connexion Claude", L"Clodex - Claude sign-in"), emit);
    } else if (id == "codex_auth") {
        if (t.codex.empty()) return false;
        ok = runInteractive(id, t.codex, {L"login"}, i18n::tr(L"Clodex - Connexion ChatGPT", L"Clodex - ChatGPT sign-in"), emit);
    }
    util::refreshPath();
    return ok;
}

json::Value models() {
    json::Value out = json::Value::object();

    json::Value claude = json::Value::array();
    auto add = [](json::Value& arr, const std::string& id, const std::string& label, const std::string& hint) {
        json::Value m = json::Value::object();
        m.set("id", id).set("label", label).set("hint", hint);
        arr.push(m);
    };
    add(claude, "", i18n::tr("Par défaut", "Default"), i18n::tr("Modèle par défaut de votre compte", "Your account's default model"));
    add(claude, "opus", "Opus 5.5", i18n::tr("Très capable, pour les tâches complexes", "Very capable, for complex tasks"));
    add(claude, "sonnet", "Sonnet 5.5", i18n::tr("Équilibré, rapide et capable", "Balanced, fast and capable"));
    add(claude, "fable", "Fable 5.2", i18n::tr("Le plus capable (peut nécessiter des crédits d'utilisation)", "Most capable (may require usage credits)"));
    add(claude, "haiku", "Haiku 5.5", i18n::tr("Le plus rapide", "Fastest"));
    out.set("claude", claude);
    json::Value claudeEfforts = json::Value::array();
    for (auto e : {"low", "medium", "high", "xhigh", "max"}) claudeEfforts.push(e);
    out.set("claudeEfforts", claudeEfforts);

    json::Value codex = json::Value::array();
    add(codex, "", i18n::tr("Par défaut", "Default"), i18n::tr("Modèle configuré dans Codex", "Model set in Codex"));
    json::Value codexEfforts = json::Value::array();
    Tools t = locate();
    if (!t.codex.empty()) {
        CaptureResult r = runCapture(t.codex, {L"debug", L"models"}, 30000);
        json::Value cat;
        if (json::tryParse(r.out, cat)) {
            for (auto& m : cat["models"].items()) {
                if (m["visibility"].asString() != "list") continue;
                std::string slug = m["slug"].asString();
                if (slug.empty()) continue;
                json::Value e = json::Value::object();
                e.set("id", slug).set("label", m["display_name"].asString(slug)).set("hint", m["description"].asString());
                json::Value levels = json::Value::array();
                for (auto& l : m["supported_reasoning_levels"].items()) levels.push(l["effort"].asString());
                e.set("efforts", levels);
                codex.push(e);
            }
        }
    }
    for (auto e : {"low", "medium", "high", "xhigh"}) codexEfforts.push(e);
    out.set("codex", codex);
    out.set("codexEfforts", codexEfforts);
    return out;
}

}  // namespace checks
