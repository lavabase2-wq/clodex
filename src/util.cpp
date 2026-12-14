#include "util.hpp"

#include <shlobj.h>

#include <algorithm>
#include <chrono>
#include <random>
#include <set>

namespace util {

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

static std::wstring knownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) out = p;
    CoTaskMemFree(p);
    return out;
}

std::wstring homeDir() { return knownFolder(FOLDERID_Profile); }

std::wstring appDataDir() {
    // CLODEX_DATA_DIR permet d'isoler les données (tests).
    wchar_t buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"CLODEX_DATA_DIR", buf, MAX_PATH);
    std::wstring dir = (n > 0 && n < MAX_PATH) ? std::wstring(buf, n) : knownFolder(FOLDERID_RoamingAppData) + L"\\Clodex";
    ensureDir(dir);
    return dir;
}

bool fileExists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool dirExists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

void ensureDir(const std::wstring& path) { SHCreateDirectoryExW(nullptr, path.c_str(), nullptr); }

bool readFile(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    GetFileSizeEx(h, &size);
    out.resize(static_cast<size_t>(size.QuadPart));
    DWORD read = 0;
    BOOL ok = out.empty() || ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &read, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    out.resize(read);
    // Ignore un éventuel BOM UTF-8.
    if (out.size() >= 3 && static_cast<unsigned char>(out[0]) == 0xEF && static_cast<unsigned char>(out[1]) == 0xBB &&
        static_cast<unsigned char>(out[2]) == 0xBF)
        out.erase(0, 3);
    return true;
}

bool writeFileAtomic(const std::wstring& path, const std::string& data) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, data.data(), static_cast<DWORD>(data.size()), &written, nullptr);
    CloseHandle(h);
    if (!ok || written != data.size()) { DeleteFileW(tmp.c_str()); return false; }
    return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

static std::wstring regString(HKEY root, const wchar_t* sub, const wchar_t* name) {
    DWORD type = 0, size = 0;
    if (RegGetValueW(root, sub, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, &type, nullptr, &size) !=
        ERROR_SUCCESS)
        return {};
    std::wstring v(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(root, sub, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, &type, v.data(), &size) !=
        ERROR_SUCCESS)
        return {};
    v.resize(wcsnlen(v.c_str(), v.size()));
    if (type == REG_EXPAND_SZ) {
        wchar_t buf[32768];
        DWORD n = ExpandEnvironmentStringsW(v.c_str(), buf, 32768);
        if (n > 0 && n <= 32768) v = buf;
    }
    return v;
}

static std::vector<std::wstring> splitPath(const std::wstring& p) {
    std::vector<std::wstring> out;
    size_t start = 0;
    while (start <= p.size()) {
        size_t end = p.find(L';', start);
        if (end == std::wstring::npos) end = p.size();
        std::wstring part = p.substr(start, end - start);
        if (!part.empty()) out.push_back(part);
        start = end + 1;
    }
    return out;
}

void refreshPath() {
    std::vector<std::wstring> parts;
    std::set<std::wstring> seen;
    auto add = [&](const std::wstring& dir) {
        if (dir.empty()) return;
        std::wstring key = dir;
        while (!key.empty() && (key.back() == L'\\' || key.back() == L'/')) key.pop_back();
        std::transform(key.begin(), key.end(), key.begin(), ::towlower);
        if (seen.insert(key).second) parts.push_back(dir);
    };

    wchar_t cur[32768];
    DWORD n = GetEnvironmentVariableW(L"PATH", cur, 32768);
    std::wstring current = (n > 0 && n < 32768) ? std::wstring(cur, n) : std::wstring();

    for (auto& d : splitPath(current)) add(d);
    for (auto& d : splitPath(regString(HKEY_LOCAL_MACHINE,
                                       L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment", L"Path")))
        add(d);
    for (auto& d : splitPath(regString(HKEY_CURRENT_USER, L"Environment", L"Path"))) add(d);

    // Emplacements par défaut (au cas où le registre n'est pas encore à jour).
    std::wstring home = homeDir();
    add(home + L"\\.local\\bin");  // installeur natif de Claude Code
    add(knownFolder(FOLDERID_RoamingAppData) + L"\\npm");  // npm -g
    add(knownFolder(FOLDERID_ProgramFiles) + L"\\nodejs");

    std::wstring joined;
    for (auto& p : parts) {
        if (!joined.empty()) joined += L';';
        joined += p;
    }
    SetEnvironmentVariableW(L"PATH", joined.c_str());
}

std::wstring findExecutable(const std::wstring& name) {
    static const wchar_t* exts[] = {L".exe", L".cmd", L".bat"};
    wchar_t pathBuf[32768];
    DWORD n = GetEnvironmentVariableW(L"PATH", pathBuf, 32768);
    if (n == 0 || n >= 32768) return {};
    for (auto& dir : splitPath(std::wstring(pathBuf, n))) {
        for (auto ext : exts) {
            std::wstring candidate = dir;
            if (candidate.back() != L'\\') candidate += L'\\';
            candidate += name + ext;
            if (fileExists(candidate)) return candidate;
        }
    }
    return {};
}

std::wstring quoteArg(const std::wstring& arg) {
    if (!arg.empty() && arg.find_first_of(L" \t\n\v\"&|<>^()%!,;=") == std::wstring::npos) return arg;
    // Règles d'échappement de CommandLineToArgvW / CRT.
    std::wstring out = L"\"";
    for (size_t i = 0;; ++i) {
        size_t backslashes = 0;
        while (i < arg.size() && arg[i] == L'\\') { ++i; ++backslashes; }
        if (i == arg.size()) { out.append(backslashes * 2, L'\\'); break; }
        if (arg[i] == L'"') { out.append(backslashes * 2 + 1, L'\\'); out += L'"'; }
        else { out.append(backslashes, L'\\'); out += arg[i]; }
    }
    out += L'"';
    return out;
}

std::wstring buildCommandLine(const std::wstring& exe, const std::vector<std::wstring>& args) {
    std::wstring lower = exe;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::towlower);
    bool script = lower.size() > 4 &&
                  (lower.compare(lower.size() - 4, 4, L".cmd") == 0 || lower.compare(lower.size() - 4, 4, L".bat") == 0);
    std::wstring line = L"\"" + exe + L"\"";
    for (auto& a : args) line += L" " + quoteArg(a);
    if (!script) return line;
    // cmd.exe /s /c "<ligne>" : /s retire uniquement la paire de guillemets externe.
    wchar_t comspec[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"ComSpec", comspec, MAX_PATH);
    std::wstring cmd = (n > 0 && n < MAX_PATH) ? std::wstring(comspec, n) : L"C:\\Windows\\System32\\cmd.exe";
    return L"\"" + cmd + L"\" /d /s /c \"" + line + L"\"";
}

std::string newId() {
    static std::mt19937_64 rng{std::random_device{}() ^ static_cast<uint64_t>(nowMs())};
    static const char* hex = "0123456789abcdef";
    std::string id;
    uint64_t a = rng(), b = rng();
    for (int i = 0; i < 16; ++i) { id += hex[a & 15]; a >>= 4; }
    for (int i = 0; i < 8; ++i) { id += hex[b & 15]; b >>= 4; }
    return id;
}

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string toLower(std::string s) {
    for (auto& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string truncateUtf8(const std::string& s, size_t maxBytes) {
    if (s.size() <= maxBytes) return s;
    size_t cut = maxBytes;
    while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;
    return s.substr(0, cut) + "…";
}

}  // namespace util
