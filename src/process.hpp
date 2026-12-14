// Lancement de processus enfants (sans fenêtre console), lecture ligne par
// ligne de stdout/stderr, écriture du prompt sur stdin, arrêt de l'arbre complet.
#pragma once
#include <windows.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class ChildProcess {
public:
    using LineFn = std::function<void(const std::string& line)>;

    ChildProcess() = default;
    ~ChildProcess();
    ChildProcess(const ChildProcess&) = delete;
    ChildProcess& operator=(const ChildProcess&) = delete;

    // Démarre la commande. stdinData est écrit puis stdin est fermé.
    // onOut / onErr sont appelés depuis des threads de lecture.
    bool start(const std::wstring& commandLine, const std::wstring& cwd, const std::string& stdinData, LineFn onOut,
               LineFn onErr, std::string* error = nullptr);

    // Attend la fin (et la fin des lectures). Renvoie le code de sortie.
    DWORD wait();
    // Termine le processus et tous ses descendants.
    void kill();
    bool killed() const { return killed_; }
    // À appeler avant start() : laisse stdin ouvert après l'écriture de
    // stdinData (serveurs JSON-RPC qui s'arrêtent à la fermeture de stdin).
    void keepStdinOpen() { keepStdin_ = true; }

private:
    void readerLoop(HANDLE pipe, LineFn fn);

    HANDLE process_ = nullptr;
    HANDLE job_ = nullptr;
    std::thread outThread_, errThread_, inThread_;
    std::atomic<bool> killed_{false};
    bool keepStdin_ = false;
    HANDLE stdinHandle_ = nullptr;
};

struct CaptureResult {
    bool started = false;
    DWORD exitCode = 0;
    bool timedOut = false;
    std::string out;  // stdout
    std::string err;  // stderr
};

// Exécute une commande et capture sa sortie, avec délai maximal.
CaptureResult runCapture(const std::wstring& exe, const std::vector<std::wstring>& args, DWORD timeoutMs = 30000,
                         const std::wstring& cwd = L"");

// Ouvre une commande dans une nouvelle fenêtre console visible (connexion
// interactive, installations). Renvoie le handle du processus (à fermer).
HANDLE launchInConsole(const std::wstring& commandLine, const std::wstring& title);
