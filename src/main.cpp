// Clodex — fait travailler Claude Code et Codex ensemble.
// Fenêtre Win32 + interface WebView2 (servie depuis les ressources de l'exe).
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wrl.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "WebView2.h"
#include "WebView2EnvironmentOptions.h"
#include "checks.hpp"
#include "json.hpp"
#include "orchestrator.hpp"
#include "usage.hpp"
#include "voice.hpp"
#include "resource.h"
#include "store.hpp"
#include "i18n.hpp"
#include "util.hpp"

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace {

constexpr UINT WM_APP_EMIT = WM_APP + 1;
constexpr wchar_t kHost[] = L"https://clodex.app/";
constexpr COLORREF kBackground = RGB(0xFF, 0xFF, 0xFF);  // thème clair (= --bg de ui/app.css)

HWND g_hwnd = nullptr;
ComPtr<ICoreWebView2Environment> g_env;
ComPtr<ICoreWebView2Controller> g_controller;
ComPtr<ICoreWebView2> g_webview;
bool g_uiReady = false;
std::vector<std::wstring> g_pending;  // messages émis avant que l'interface soit prête
std::wstring g_devUiDir;              // CLODEX_UI_DIR : sert l'interface depuis le disque

std::unique_ptr<Store> g_store;
std::unique_ptr<Orchestrator> g_orch;
std::atomic<bool> g_fixing{false};

// ------------------------------------------------------------- émission ---

// Appelable depuis n'importe quel thread : le message est relayé au thread UI.
void emit(const json::Value& v) {
    auto* s = new std::wstring(util::widen(v.dump()));
    if (!g_hwnd || !PostMessageW(g_hwnd, WM_APP_EMIT, 0, reinterpret_cast<LPARAM>(s))) delete s;
}

void deliver(std::wstring* s) {
    std::unique_ptr<std::wstring> owned(s);
    if (!g_webview) return;
    if (!g_uiReady) {
        g_pending.push_back(*owned);
        return;
    }
    g_webview->PostWebMessageAsJson(owned->c_str());
}

// Travail court en arrière-plan (vérifications, installations) : threads
// détachés, qui ne communiquent qu'à travers emit().
void background(std::function<void()> fn) { std::thread(std::move(fn)).detach(); }

// ------------------------------------------------------------- actions ---

void sendChecks() {
    background([] {
        json::Value busy = json::Value::object();
        busy.set("type", "checking");
        emit(busy);
        json::Value r = checks::runAll();
        r.set("type", "checks");
        emit(r);
    });
}

void sendModels() {
    background([] {
        json::Value m = checks::models();
        m.set("type", "models");
        emit(m);
    });
}

void sendConversations() {
    json::Value v = json::Value::object();
    v.set("type", "conversations").set("list", g_store->list()).set("running", g_orch->runningList());
    emit(v);
}

void sendConversation(const std::string& id) {
    json::Value v = json::Value::object();
    v.set("type", "conversation").set("conv", g_store->get(id)).set("running", g_orch->running(id));
    emit(v);
}

void runFix(const std::vector<std::string>& ids) {
    if (g_fixing.exchange(true)) return;
    background([ids] {
        for (auto& id : ids) {
            json::Value s = json::Value::object();
            s.set("type", "fixStart").set("id", id);
            emit(s);
            bool ok = checks::fix(id, emit);
            json::Value d = json::Value::object();
            d.set("type", "fixDone").set("id", id).set("ok", ok);
            emit(d);
        }
        g_fixing = false;
        json::Value r = checks::runAll();
        r.set("type", "checks");
        emit(r);
        json::Value m = checks::models();
        m.set("type", "models");
        emit(m);
    });
}

// Démarrage : vérifie, puis installe et connecte automatiquement ce qui manque,
// sans clic. Plusieurs passes, car une installation (ex. Claude Code) révèle
// ensuite l'étape suivante (sa connexion). Chaque correction n'est tentée
// qu'une fois par lancement pour éviter toute boucle.
void autoSetup() {
    if (g_fixing.exchange(true)) return;
    background([] {
        static const char* order[] = {"node", "claude", "codex", "claude_auth", "codex_auth"};
        std::set<std::string> attempted;
        bool changed = false;
        // Termine toujours : chaque passe ajoute un élément à « attempted » (5 au plus).
        while (true) {
            json::Value busy = json::Value::object();
            busy.set("type", "checking");
            emit(busy);
            json::Value r = checks::runAll();
            r.set("type", "checks").set("autoFixing", true);

            std::vector<std::string> todo;
            for (auto id : order)
                for (auto& it : r["items"].items())
                    if (it["id"].asString() == id && it["status"].asString() != "ok" && it.has("fix") &&
                        !attempted.count(id))
                        todo.push_back(id);
            if (r["ready"].asBool() || todo.empty()) {
                r.set("autoFixing", false);
                emit(r);
                break;
            }
            emit(r);
            // Une étape à la fois, puis on revérifie (l'étape suivante peut en dépendre).
            const std::string id = todo.front();
            attempted.insert(id);
            json::Value s = json::Value::object();
            s.set("type", "fixStart").set("id", id).set("auto", true);
            emit(s);
            bool ok = checks::fix(id, emit);
            changed = true;
            json::Value d = json::Value::object();
            d.set("type", "fixDone").set("id", id).set("ok", ok);
            emit(d);
        }
        g_fixing = false;
        if (changed) {
            json::Value m = checks::models();
            m.set("type", "models");
            emit(m);
        }
        // Limites, contexte et commandes « / » des deux agents.
        usage::refreshAsync(true, true, util::widen(g_store->defaults()["workspace"].asString()));
        // Modèle de dictée vocale : téléchargé automatiquement s'il manque.
        if (!voice::modelInstalled()) {
            bool ok = voice::downloadModel(emit);
            json::Value v = json::Value::object();
            v.set("type", "voiceStatus").set("status", voice::status()).set("failed", !ok);
            emit(v);
        }
    });
}

void pickFiles() {
    ComPtr<IFileOpenDialog> dlg;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_ALLOWMULTISELECT | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    dlg->SetTitle(i18n::tr(L"Joindre des fichiers", L"Attach files"));
    std::string ws = g_store->defaults()["workspace"].asString();
    if (!ws.empty()) {
        ComPtr<IShellItem> start;
        if (SUCCEEDED(SHCreateItemFromParsingName(util::widen(ws).c_str(), nullptr, IID_PPV_ARGS(&start))))
            dlg->SetFolder(start.Get());
    }
    if (FAILED(dlg->Show(g_hwnd))) return;
    ComPtr<IShellItemArray> items;
    if (FAILED(dlg->GetResults(&items))) return;
    DWORD n = 0;
    items->GetCount(&n);
    json::Value paths = json::Value::array();
    for (DWORD i = 0; i < n; ++i) {
        ComPtr<IShellItem> it;
        PWSTR path = nullptr;
        if (SUCCEEDED(items->GetItemAt(i, &it)) && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
            paths.push(util::narrow(path));
            CoTaskMemFree(path);
        }
    }
    json::Value v = json::Value::object();
    v.set("type", "filesPicked").set("paths", paths);
    emit(v);
}

void pickFolder(const std::string& current) {
    ComPtr<IFileOpenDialog> dlg;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dlg->SetTitle(i18n::tr(L"Dossier du projet", L"Project folder"));
    if (!current.empty()) {
        ComPtr<IShellItem> start;
        if (SUCCEEDED(SHCreateItemFromParsingName(util::widen(current).c_str(), nullptr, IID_PPV_ARGS(&start))))
            dlg->SetFolder(start.Get());
    }
    if (FAILED(dlg->Show(g_hwnd))) return;
    ComPtr<IShellItem> item;
    if (FAILED(dlg->GetResult(&item))) return;
    PWSTR path = nullptr;
    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        json::Value v = json::Value::object();
        v.set("type", "folderPicked").set("path", util::narrow(path));
        emit(v);
        CoTaskMemFree(path);
    }
}

void handleMessage(const json::Value& msg) {
    std::string type = msg["type"].asString();

    if (type == "ready") {
        g_uiReady = true;
        for (auto& p : g_pending) g_webview->PostWebMessageAsJson(p.c_str());
        g_pending.clear();
        json::Value boot = json::Value::object();
        boot.set("type", "boot").set("defaults", g_store->defaults()).set("lang", i18n::code());
        boot.set("dataDir", util::narrow(util::appDataDir()));
        emit(boot);
        sendConversations();
        autoSetup();
        sendModels();
        json::Value vs = json::Value::object();
        vs.set("type", "voiceStatus").set("status", voice::status());
        emit(vs);
        json::Value lim = json::Value::object();
        lim.set("type", "limits").set("limits", usage::limits());
        emit(lim);
        json::Value cmds = json::Value::object();
        cmds.set("type", "commands").set("commands", usage::commands());
        emit(cmds);
    } else if (type == "voiceStart") {
        voice::start();
    } else if (type == "voiceStop") {
        voice::stop();
    } else if (type == "voiceCancel") {
        voice::cancel();
    } else if (type == "refreshUsage") {
        usage::refreshAsync(msg["claude"].asBool(true), msg["codex"].asBool(true),
                            util::widen(msg["workspace"].asString()));
    } else if (type == "pickFiles") {
        pickFiles();
    } else if (type == "recheck") {
        sendChecks();
    } else if (type == "refreshModels") {
        sendModels();
    } else if (type == "fix") {
        runFix({msg["id"].asString()});
    } else if (type == "fixAll") {
        std::vector<std::string> ids;
        for (auto& i : msg["ids"].items()) ids.push_back(i.asString());
        runFix(ids);
    } else if (type == "newConversation") {
        std::string id = g_store->create(msg["settings"].isObject() ? msg["settings"] : g_store->defaults());
        sendConversations();
        sendConversation(id);
    } else if (type == "openConversation") {
        sendConversation(msg["id"].asString());
    } else if (type == "deleteConversation") {
        std::string id = msg["id"].asString();
        g_orch->stop(id);
        if (!g_orch->running(id)) g_store->remove(id);
        sendConversations();
    } else if (type == "renameConversation") {
        g_store->rename(msg["id"].asString(), msg["title"].asString());
        sendConversations();
    } else if (type == "updateSettings") {
        json::Value s = Store::sanitizeSettings(msg["settings"]);
        g_store->setDefaults(s);
        std::string id = msg["convId"].asString();
        if (!id.empty()) {
            g_store->setSettings(id, s);
            json::Value v = json::Value::object();
            v.set("type", "settingsSaved").set("convId", id).set("settings", g_store->get(id)["settings"]);
            emit(v);
            sendConversations();
        }
    } else if (type == "send") {
        std::string id = msg["convId"].asString();
        std::string text = util::trim(msg["text"].asString());
        if (text.empty()) return;
        if (id.empty() || g_store->get(id).isNull()) {
            id = g_store->create(msg["settings"].isObject() ? msg["settings"] : g_store->defaults());
            sendConversations();
            sendConversation(id);
        }
        if (!g_orch->start(id, text)) {
            json::Value v = json::Value::object();
            v.set("type", "toast").set("tone", "warn").set("text", i18n::tr("Les agents travaillent déjà sur cette conversation.", "The agents are already working on this conversation."));
            emit(v);
        }
    } else if (type == "stop") {
        g_orch->stop(msg["convId"].asString());
    } else if (type == "pickFolder") {
        pickFolder(msg["current"].asString());
    } else if (type == "openPath") {
        std::wstring p = util::widen(msg["path"].asString());
        if (util::dirExists(p)) ShellExecuteW(g_hwnd, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    } else if (type == "openUrl") {
        std::string url = msg["url"].asString();
        if (url.rfind("https://", 0) == 0)
            ShellExecuteW(g_hwnd, L"open", util::widen(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

// --------------------------------------------------------- ressources UI ---

bool loadResource(const wchar_t* name, std::string& out) {
    HRSRC r = FindResourceW(nullptr, name, RT_RCDATA);
    if (!r) return false;
    HGLOBAL h = LoadResource(nullptr, r);
    if (!h) return false;
    const char* data = static_cast<const char*>(LockResource(h));
    out.assign(data, SizeofResource(nullptr, r));
    return true;
}

bool uiAsset(const std::wstring& path, std::string& body, std::wstring& mime) {
    std::wstring file = path;
    if (file.empty() || file == L"/") file = L"/index.html";
    struct Entry { const wchar_t* path; const wchar_t* res; const wchar_t* mime; };
    static const Entry entries[] = {
        {L"/index.html", L"UI_INDEX", L"text/html; charset=utf-8"},
        {L"/app.css", L"UI_CSS", L"text/css; charset=utf-8"},
        {L"/app.js", L"UI_JS", L"text/javascript; charset=utf-8"},
    };
    for (auto& e : entries) {
        if (file != e.path) continue;
        mime = e.mime;
        if (!g_devUiDir.empty()) return util::readFile(g_devUiDir + L"\\" + (file.c_str() + 1), body);
        return loadResource(e.res, body);
    }
    return false;
}

void serveResource(ICoreWebView2WebResourceRequestedEventArgs* args) {
    ComPtr<ICoreWebView2WebResourceRequest> req;
    args->get_Request(&req);
    LPWSTR uriRaw = nullptr;
    req->get_Uri(&uriRaw);
    std::wstring uri = uriRaw ? uriRaw : L"";
    CoTaskMemFree(uriRaw);

    std::wstring path = uri.substr(wcslen(kHost) - 1);
    size_t q = path.find_first_of(L"?#");
    if (q != std::wstring::npos) path = path.substr(0, q);

    std::string body;
    std::wstring mime;
    ComPtr<ICoreWebView2WebResourceResponse> resp;
    if (uiAsset(path, body, mime)) {
        ComPtr<IStream> stream;
        stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(body.data()), static_cast<UINT>(body.size())));
        std::wstring headers =
            L"Content-Type: " + mime +
            L"\r\nCache-Control: no-store"
            L"\r\nContent-Security-Policy: default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; "
            L"img-src 'self' data:; connect-src 'none'; object-src 'none'; base-uri 'none'";
        g_env->CreateWebResourceResponse(stream.Get(), 200, L"OK", headers.c_str(), &resp);
    } else {
        g_env->CreateWebResourceResponse(nullptr, 404, L"Not Found", L"", &resp);
    }
    args->put_Response(resp.Get());
}

// -------------------------------------------------------------- WebView2 ---

void resizeWebView() {
    if (!g_controller) return;
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    g_controller->put_Bounds(rc);
}

void openExternal(const std::wstring& uri) {
    if (uri.rfind(L"https://", 0) == 0 || uri.rfind(L"http://", 0) == 0)
        ShellExecuteW(g_hwnd, L"open", uri.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void initWebView() {
    std::wstring dataDir;
    {
        PWSTR local = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) dataDir = local;
        CoTaskMemFree(local);
        dataDir += L"\\Clodex\\WebView2";
    }
    auto options = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
    options->put_Language(i18n::en() ? L"en-US" : L"fr-FR");
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, dataDir.c_str(), options.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(result) || !env) {
                    MessageBoxW(g_hwnd,
                                i18n::tr(L"Le composant Microsoft Edge WebView2 est introuvable.\n"
                                         L"Installez-le depuis https://developer.microsoft.com/microsoft-edge/webview2/",
                                         L"The Microsoft Edge WebView2 component was not found.\n"
                                         L"Install it from https://developer.microsoft.com/microsoft-edge/webview2/"),
                                L"Clodex", MB_ICONERROR);
                    PostQuitMessage(1);
                    return S_OK;
                }
                g_env = env;
                return env->CreateCoreWebView2Controller(
                    g_hwnd,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [](HRESULT res, ICoreWebView2Controller* controller) -> HRESULT {
                            if (FAILED(res) || !controller) return S_OK;
                            g_controller = controller;
                            g_controller->get_CoreWebView2(&g_webview);

                            ComPtr<ICoreWebView2Controller2> c2;
                            if (SUCCEEDED(g_controller.As(&c2))) {
                                COREWEBVIEW2_COLOR bg{255, 0xFF, 0xFF, 0xFF};  // = kBackground
                                c2->put_DefaultBackgroundColor(bg);
                            }

                            bool dev = !g_devUiDir.empty();
                            ComPtr<ICoreWebView2Settings> s;
                            g_webview->get_Settings(&s);
                            s->put_AreDevToolsEnabled(dev);
                            s->put_AreDefaultContextMenusEnabled(dev);
                            s->put_IsStatusBarEnabled(FALSE);
                            s->put_IsZoomControlEnabled(TRUE);
                            ComPtr<ICoreWebView2Settings3> s3;
                            if (SUCCEEDED(s.As(&s3))) s3->put_AreBrowserAcceleratorKeysEnabled(dev);

                            std::wstring filter = std::wstring(kHost) + L"*";
                            g_webview->AddWebResourceRequestedFilter(filter.c_str(),
                                                                     COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
                            g_webview->add_WebResourceRequested(
                                Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                                        serveResource(args);
                                        return S_OK;
                                    })
                                    .Get(),
                                nullptr);

                            // Toute navigation hors de l'application s'ouvre dans le navigateur.
                            g_webview->add_NavigationStarting(
                                Callback<ICoreWebView2NavigationStartingEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                                        LPWSTR uri = nullptr;
                                        args->get_Uri(&uri);
                                        std::wstring u = uri ? uri : L"";
                                        CoTaskMemFree(uri);
                                        if (u.rfind(kHost, 0) != 0) {
                                            args->put_Cancel(TRUE);
                                            openExternal(u);
                                        }
                                        return S_OK;
                                    })
                                    .Get(),
                                nullptr);
                            g_webview->add_NewWindowRequested(
                                Callback<ICoreWebView2NewWindowRequestedEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                                        LPWSTR uri = nullptr;
                                        args->get_Uri(&uri);
                                        if (uri) openExternal(uri);
                                        CoTaskMemFree(uri);
                                        args->put_Handled(TRUE);
                                        return S_OK;
                                    })
                                    .Get(),
                                nullptr);

                            g_webview->add_WebMessageReceived(
                                Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                        LPWSTR raw = nullptr;
                                        if (FAILED(args->get_WebMessageAsJson(&raw)) || !raw) return S_OK;
                                        std::string text = util::narrow(raw);
                                        CoTaskMemFree(raw);
                                        json::Value msg;
                                        if (json::tryParse(text, msg)) handleMessage(msg);
                                        return S_OK;
                                    })
                                    .Get(),
                                nullptr);

                            resizeWebView();
                            g_webview->Navigate((std::wstring(kHost) + L"index.html").c_str());
                            return S_OK;
                        })
                        .Get());
            })
            .Get());
    if (FAILED(hr)) {
        MessageBoxW(g_hwnd, i18n::tr(L"Impossible d'initialiser WebView2.", L"Could not start WebView2."), L"Clodex", MB_ICONERROR);
        PostQuitMessage(1);
    }
}

// ---------------------------------------------------------------- fenêtre ---

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        resizeWebView();
        return 0;
    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        UINT dpi = GetDpiForWindow(hwnd);
        mmi->ptMinTrackSize.x = MulDiv(760, dpi, 96);
        mmi->ptMinTrackSize.y = MulDiv(540, dpi, 96);
        return 0;
    }
    case WM_APP_EMIT:
        deliver(reinterpret_cast<std::wstring*>(lp));
        return 0;
    case WM_ERASEBKGND: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH b = CreateSolidBrush(kBackground);
        FillRect(reinterpret_cast<HDC>(wp), &rc, b);
        DeleteObject(b);
        return 1;
    }
    case WM_CLOSE:
        if (g_orch && g_orch->runningList().size() > 0) {
            if (MessageBoxW(hwnd, i18n::tr(L"Des agents sont en train de travailler. Les arrêter et quitter ?",
                                     L"Agents are still working. Stop them and quit?"),
                            L"Clodex",
                            MB_ICONQUESTION | MB_YESNO) != IDYES)
                return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        voice::shutdown();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void removeApiKeys() {
    // Clodex utilise exclusivement les abonnements : on retire les clés d'API de
    // l'environnement transmis aux CLI pour qu'elles utilisent la connexion du compte.
    for (auto name : {L"ANTHROPIC_API_KEY", L"ANTHROPIC_AUTH_TOKEN", L"CODEX_API_KEY", L"OPENAI_API_KEY"})
        SetEnvironmentVariableW(name, nullptr);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    removeApiKeys();
    util::refreshPath();

    wchar_t devDir[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"CLODEX_UI_DIR", devDir, MAX_PATH);
    if (n > 0 && n < MAX_PATH) g_devUiDir = devDir;

    g_store = std::make_unique<Store>();
    g_store->load();
    g_orch = std::make_unique<Orchestrator>(*g_store, emit);
    usage::init(emit);
    voice::init(emit);

    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"ClodexWindow";
    RegisterClassExW(&wc);

    UINT dpi = GetDpiForSystem();
    int w = MulDiv(1280, dpi, 96), h = MulDiv(840, dpi, 96);
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    w = std::min(w, static_cast<int>(work.right - work.left));
    h = std::min(h, static_cast<int>(work.bottom - work.top));
    int x = work.left + ((work.right - work.left) - w) / 2;
    int y = work.top + ((work.bottom - work.top) - h) / 2;

    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"Clodex", WS_OVERLAPPEDWINDOW, x, y, w, h, nullptr, nullptr, inst,
                             nullptr);
    BOOL dark = FALSE;  // barre de titre claire, assortie à l'interface
    DwmSetWindowAttribute(g_hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    COLORREF caption = kBackground;
    DwmSetWindowAttribute(g_hwnd, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof caption);
    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);

    initWebView();

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    // Arrêt : on tue les agents en cours (et tous leurs sous-processus).
    g_hwnd = nullptr;
    g_orch->stopAll();
    g_controller.Reset();
    g_webview.Reset();
    g_env.Reset();
    CoUninitialize();
    return static_cast<int>(m.wParam);
}
