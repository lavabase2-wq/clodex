// Banc d'essai console : exécute une vraie collaboration Claude ↔ Codex sans
// interface et affiche les événements. Usage :
//   clodex_smoke <dossier> <claude|codex (architecte)> "<demande>" [modèle claude] [modèle codex] [effort codex]
#include <windows.h>

#include <cstdio>
#include <string>

#include "orchestrator.hpp"
#include "store.hpp"
#include "util.hpp"

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    if (argc < 4) {
        fprintf(stderr, "usage: clodex_smoke <dossier> <claude|codex> \"<demande>\" [claudeModel] [codexModel] [codexEffort]\n");
        return 2;
    }
    for (auto name : {L"ANTHROPIC_API_KEY", L"ANTHROPIC_AUTH_TOKEN", L"CODEX_API_KEY", L"OPENAI_API_KEY"})
        SetEnvironmentVariableW(name, nullptr);
    util::refreshPath();

    Store store;
    store.load();
    json::Value s = json::Value::object();
    s.set("workspace", util::narrow(argv[1])).set("planner", util::narrow(argv[2])).set("maxRounds", 2);
    if (argc > 4) s.set("claudeModel", util::narrow(argv[4]));
    if (argc > 5) s.set("codexModel", util::narrow(argv[5]));
    if (argc > 6) s.set("codexEffort", util::narrow(argv[6]));

    std::string lastMsg;
    Orchestrator orch(store, [&](const json::Value& v) {
        std::string t = v["type"].asString();
        if (t == "phase") {
            printf("\n==== PHASE %s : %s\n", v["phase"].asString().c_str(), v["label"].asString().c_str());
        } else if (t == "msgAdd") {
            const json::Value& m = v["msg"];
            if (m["from"].asString() == "system") printf("\n[système/%s] %s\n", m["tone"].asString().c_str(), m["parts"][0]["text"].asString().c_str());
            else if (m["from"].asString() != "user")
                printf("\n---- %s (%s/%s %lld)\n", m["from"].asString().c_str(), m["role"].asString().c_str(),
                       m["phase"].asString().c_str(), static_cast<long long>(m["round"].asInt()));
        } else if (t == "msgText") {
            printf("%s", v["text"].asString().c_str());
        } else if (t == "msgTool") {
            printf("\n  [outil] %s : %s\n", v["tool"]["name"].asString().c_str(),
                   util::truncateUtf8(v["tool"]["detail"].asString(), 160).c_str());
        } else if (t == "msgToolEnd") {
            printf("  [fin outil] %s\n", v["ok"].asBool() ? "ok" : "ÉCHEC");
        } else if (t == "msgEnd") {
            const json::Value& m = v["msg"];
            printf("\n---- fin %s%s%s\n", m["from"].asString().c_str(), m.has("error") ? " ERREUR: " : "",
                   m["error"].asString().c_str());
        }
        fflush(stdout);
    });

    std::string id = store.create(s);
    orch.start(id, util::narrow(argv[3]));
    while (orch.running(id)) Sleep(300);
    Sleep(300);
    json::Value conv = store.get(id);
    printf("\n\nSessions : %s\n", conv["sessions"].dump().c_str());
    return 0;
}
