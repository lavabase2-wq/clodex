// Test de la dictée : clodex_voicetest <audio16k.wav> — affiche le texte au fil des phrases.
#include <windows.h>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>

#include "util.hpp"
#include "voice.hpp"

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 1;
    SetConsoleOutputCP(CP_UTF8);
    std::mutex m;
    std::condition_variable cv;
    bool done = false;
    auto t0 = std::chrono::steady_clock::now();
    auto ms = [&] { return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(); };
    voice::init([&](const json::Value& v) {
        std::string type = v["type"].asString();
        if (type == "voiceText") printf("[%6lld ms] texte (%d en cours) : %s\n", ms(), (int)v["pending"].asInt(), v["text"].asString().c_str());
        else if (type == "voiceState") printf("[%6lld ms] état : %s %s\n", ms(), v["state"].asString().c_str(), v["error"].asString().c_str());
        else if (type == "voiceFinal") {
            printf("[%6lld ms] FINAL : %s\n", ms(), v["text"].asString().c_str());
            std::lock_guard<std::mutex> g(m);
            done = true;
            cv.notify_all();
        }
        fflush(stdout);
    });
    if (!voice::transcribeFile(argv[1])) { printf("lecture impossible\n"); return 1; }
    std::unique_lock<std::mutex> lk(m);
    cv.wait_for(lk, std::chrono::minutes(5), [&] { return done; });
    lk.unlock();
    voice::shutdown();
    return done ? 0 : 2;
}
