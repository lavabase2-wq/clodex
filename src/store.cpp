#include "store.hpp"

#include <windows.h>

#include <algorithm>
#include <vector>

#include "i18n.hpp"
#include "util.hpp"

json::Value Store::sanitizeSettings(const json::Value& in) {
    json::Value s = json::Value::object();
    s.set("workspace", in["workspace"].asString());
    std::string planner = in["planner"].asString();
    s.set("planner", planner == "codex" ? "codex" : "claude");
    s.set("claudeModel", in["claudeModel"].asString());
    s.set("claudeEffort", in["claudeEffort"].asString());
    s.set("codexModel", in["codexModel"].asString());
    s.set("codexEffort", in["codexEffort"].asString());
    int64_t rounds = in["maxRounds"].asInt(3);
    s.set("maxRounds", static_cast<int64_t>(std::clamp<int64_t>(rounds, 1, 10)));
    return s;
}

std::wstring Store::pathFor(const std::string& id) const { return dir_ + L"\\" + util::widen(id) + L".json"; }

void Store::load() {
    std::lock_guard<std::mutex> g(m_);
    std::wstring root = util::appDataDir();
    dir_ = root + L"\\conversations";
    util::ensureDir(dir_);

    std::string raw;
    json::Value d;
    if (util::readFile(root + L"\\settings.json", raw) && json::tryParse(raw, d)) defaults_ = sanitizeSettings(d);
    else defaults_ = sanitizeSettings(json::Value::object());

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir_ + L"\\*.json").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::string content;
        json::Value c;
        if (util::readFile(dir_ + L"\\" + fd.cFileName, content) && json::tryParse(content, c) && c["id"].isString()) {
            // Un message resté « en cours » (application fermée pendant un tour) est clos.
            if (c["messages"].isArray()) {
                for (size_t i = 0; i < c["messages"].size(); ++i) {
                    json::Value& msg = c.at("messages").at(i);
                    if (msg["streaming"].asBool()) {
                        msg.set("streaming", false);
                        if (!msg.has("error")) msg.set("error", i18n::tr("Interrompu (application fermée).", "Interrupted (app closed)."));
                    }
                }
            }
            convs_[c["id"].asString()] = c;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

json::Value Store::list() {
    std::lock_guard<std::mutex> g(m_);
    std::vector<const json::Value*> v;
    for (auto& kv : convs_) v.push_back(&kv.second);
    std::sort(v.begin(), v.end(),
              [](const json::Value* a, const json::Value* b) { return (*a)["updated"].asInt() > (*b)["updated"].asInt(); });
    json::Value out = json::Value::array();
    for (auto* c : v) {
        json::Value e = json::Value::object();
        e.set("id", (*c)["id"]).set("title", (*c)["title"]).set("updated", (*c)["updated"]);
        e.set("workspace", (*c)["settings"]["workspace"]);
        out.push(e);
    }
    return out;
}

json::Value Store::get(const std::string& id) {
    std::lock_guard<std::mutex> g(m_);
    auto it = convs_.find(id);
    return it == convs_.end() ? json::Value() : it->second;
}

std::string Store::create(const json::Value& settings) {
    std::lock_guard<std::mutex> g(m_);
    std::string id = util::newId();
    json::Value c = json::Value::object();
    int64_t now = util::nowMs();
    c.set("id", id).set("title", i18n::tr("Nouvelle conversation", "New conversation")).set("created", now).set("updated", now);
    c.set("settings", sanitizeSettings(settings));
    c.set("sessions", json::Value::object());
    c.set("messages", json::Value::array());
    convs_[id] = c;
    saveLocked(id);
    return id;
}

void Store::remove(const std::string& id) {
    std::lock_guard<std::mutex> g(m_);
    convs_.erase(id);
    DeleteFileW(pathFor(id).c_str());
}

void Store::rename(const std::string& id, const std::string& title) {
    std::lock_guard<std::mutex> g(m_);
    auto it = convs_.find(id);
    if (it == convs_.end()) return;
    std::string t = util::truncateUtf8(util::trim(title), 120);
    if (t.empty()) return;
    it->second.set("title", t);
    saveLocked(id);
}

void Store::setSettings(const std::string& id, const json::Value& settings) {
    std::lock_guard<std::mutex> g(m_);
    auto it = convs_.find(id);
    if (it == convs_.end()) return;
    json::Value s = sanitizeSettings(settings);
    // Changer de dossier invalide les sessions des agents (autre projet).
    if (s["workspace"].asString() != it->second["settings"]["workspace"].asString())
        it->second.set("sessions", json::Value::object());
    it->second.set("settings", s);
    saveLocked(id);
}

bool Store::mutate(const std::string& id, const std::function<void(json::Value&)>& fn) {
    std::lock_guard<std::mutex> g(m_);
    auto it = convs_.find(id);
    if (it == convs_.end()) return false;
    fn(it->second);
    return true;
}

void Store::save(const std::string& id) {
    std::lock_guard<std::mutex> g(m_);
    saveLocked(id);
}

void Store::saveLocked(const std::string& id) {
    auto it = convs_.find(id);
    if (it == convs_.end()) return;
    util::writeFileAtomic(pathFor(id), it->second.dump(true));
}

json::Value Store::defaults() {
    std::lock_guard<std::mutex> g(m_);
    return defaults_;
}

void Store::setDefaults(const json::Value& settings) {
    std::lock_guard<std::mutex> g(m_);
    defaults_ = sanitizeSettings(settings);
    util::writeFileAtomic(util::appDataDir() + L"\\settings.json", defaults_.dump(true));
}
