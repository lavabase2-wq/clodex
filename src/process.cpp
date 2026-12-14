#include "process.hpp"

#include "i18n.hpp"
#include "util.hpp"

ChildProcess::~ChildProcess() {
    if (process_) {
        kill();
        wait();
    }
    if (outThread_.joinable()) outThread_.join();
    if (errThread_.joinable()) errThread_.join();
    if (inThread_.joinable()) inThread_.join();
    if (stdinHandle_) CloseHandle(stdinHandle_);
    if (process_) CloseHandle(process_);
    if (job_) CloseHandle(job_);
}

void ChildProcess::readerLoop(HANDLE pipe, LineFn fn) {
    std::string buffer;
    char chunk[8192];
    DWORD read = 0;
    while (ReadFile(pipe, chunk, sizeof chunk, &read, nullptr) && read > 0) {
        buffer.append(chunk, read);
        size_t pos;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            std::string line = buffer.substr(0, pos);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            buffer.erase(0, pos + 1);
            if (fn) fn(line);
        }
    }
    if (!buffer.empty() && fn) {
        if (buffer.back() == '\r') buffer.pop_back();
        fn(buffer);
    }
    CloseHandle(pipe);
}

bool ChildProcess::start(const std::wstring& commandLine, const std::wstring& cwd, const std::string& stdinData,
                         LineFn onOut, LineFn onErr, std::string* error) {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE outRead = nullptr, outWrite = nullptr, errRead = nullptr, errWrite = nullptr, inRead = nullptr,
           inWrite = nullptr;
    if (!CreatePipe(&outRead, &outWrite, &sa, 0) || !CreatePipe(&errRead, &errWrite, &sa, 0) ||
        !CreatePipe(&inRead, &inWrite, &sa, 0)) {
        if (error) *error = i18n::tr("CreatePipe a échoué", "CreatePipe failed");
        return false;
    }
    // Les extrémités côté parent ne doivent pas être héritées.
    SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(errRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);

    // Job : tuer le job tue tout l'arbre (cmd.exe -> node -> binaire...).
    job_ = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &limits, sizeof limits);

    // Liste explicite des handles hérités : évite que d'autres processus
    // lancés en parallèle n'héritent de nos tubes (sinon ils restent ouverts).
    HANDLE inherit[3] = {inRead, outWrite, errWrite};
    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attrSize);
    std::vector<char> attrBuf(attrSize);
    auto attrs = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attrBuf.data());
    InitializeProcThreadAttributeList(attrs, 1, 0, &attrSize);
    UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof inherit, nullptr, nullptr);

    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = inRead;
    si.StartupInfo.hStdOutput = outWrite;
    si.StartupInfo.hStdError = errWrite;
    si.lpAttributeList = attrs;

    PROCESS_INFORMATION pi{};
    std::wstring cmd = commandLine;  // CreateProcessW peut modifier le tampon
    BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT |
                                 EXTENDED_STARTUPINFO_PRESENT,
                             nullptr, cwd.empty() ? nullptr : cwd.c_str(), &si.StartupInfo, &pi);
    DeleteProcThreadAttributeList(attrs);
    CloseHandle(outWrite);
    CloseHandle(errWrite);
    CloseHandle(inRead);
    if (!ok) {
        DWORD code = GetLastError();
        CloseHandle(outRead);
        CloseHandle(errRead);
        CloseHandle(inWrite);
        if (error) *error = i18n::tr("Impossible de lancer la commande (erreur Windows ", "Could not start the command (Windows error ") + std::to_string(code) + ")";
        return false;
    }
    AssignProcessToJobObject(job_, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    process_ = pi.hProcess;

    outThread_ = std::thread([this, outRead, onOut] { readerLoop(outRead, onOut); });
    errThread_ = std::thread([this, errRead, onErr] { readerLoop(errRead, onErr); });
    if (keepStdin_) stdinHandle_ = inWrite;
    inThread_ = std::thread([inWrite, data = stdinData, keep = keepStdin_] {
        size_t off = 0;
        while (off < data.size()) {
            DWORD written = 0;
            DWORD chunk = static_cast<DWORD>(std::min<size_t>(data.size() - off, 65536));
            if (!WriteFile(inWrite, data.data() + off, chunk, &written, nullptr)) break;
            off += written;
        }
        if (!keep) CloseHandle(inWrite);
    });
    return true;
}

DWORD ChildProcess::wait() {
    if (!process_) return static_cast<DWORD>(-1);
    WaitForSingleObject(process_, INFINITE);
    // Les descendants peuvent garder les tubes ouverts : on attend la fin des
    // lectures, et on tue le job si elles traînent trop après la sortie.
    if (outThread_.joinable()) {
        if (WaitForSingleObject(outThread_.native_handle(), 15000) == WAIT_TIMEOUT) TerminateJobObject(job_, 1);
        outThread_.join();
    }
    if (errThread_.joinable()) {
        if (WaitForSingleObject(errThread_.native_handle(), 5000) == WAIT_TIMEOUT) TerminateJobObject(job_, 1);
        errThread_.join();
    }
    if (inThread_.joinable()) inThread_.join();
    DWORD code = 0;
    GetExitCodeProcess(process_, &code);
    return code;
}

void ChildProcess::kill() {
    killed_ = true;
    if (job_) TerminateJobObject(job_, 1);
    else if (process_) TerminateProcess(process_, 1);
}

CaptureResult runCapture(const std::wstring& exe, const std::vector<std::wstring>& args, DWORD timeoutMs,
                         const std::wstring& cwd) {
    CaptureResult r;
    std::mutex m;
    ChildProcess p;
    std::string err;
    r.started = p.start(
        util::buildCommandLine(exe, args), cwd, "",
        [&](const std::string& l) { std::lock_guard<std::mutex> g(m); r.out += l + "\n"; },
        [&](const std::string& l) { std::lock_guard<std::mutex> g(m); r.err += l + "\n"; }, &err);
    if (!r.started) {
        r.err = err;
        return r;
    }
    std::atomic<bool> done{false};
    std::thread watchdog([&] {
        DWORD waited = 0;
        while (!done && waited < timeoutMs) {
            Sleep(100);
            waited += 100;
        }
        if (!done) {
            r.timedOut = true;
            p.kill();
        }
    });
    r.exitCode = p.wait();
    done = true;
    watchdog.join();
    return r;
}

HANDLE launchInConsole(const std::wstring& commandLine, const std::wstring& title) {
    STARTUPINFOW si{};
    si.cb = sizeof si;
    std::wstring t = title;
    si.lpTitle = t.data();
    PROCESS_INFORMATION pi{};
    std::wstring cmd = commandLine;
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE | CREATE_UNICODE_ENVIRONMENT,
                        nullptr, nullptr, &si, &pi))
        return nullptr;
    CloseHandle(pi.hThread);
    return pi.hProcess;
}
