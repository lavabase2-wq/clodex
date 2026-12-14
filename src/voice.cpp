#include "voice.hpp"

#include <windows.h>
#include <bcrypt.h>
#include <mmsystem.h>
#include <winhttp.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include "i18n.hpp"
#include "util.hpp"
#include "whisper.h"

namespace voice {
namespace {

// Modèle multilingue rapide, excellente qualité en français (~550 Mo).
const wchar_t* kModelFile = L"ggml-large-v3-turbo-q5_0.bin";
const wchar_t* kModelHost = L"huggingface.co";
const wchar_t* kModelPath = L"/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin";
const char* kModelSha256 = "394221709cd5ad1f40c46e6031ca61bce88931e6e088c188294c6d5a55ffa7e2";
const unsigned long long kModelSize = 574041195ULL;

const int kRate = 16000;
const int kFrame = 320;  // 20 ms

Emit g_emit;
std::mutex g_m;
std::condition_variable g_cv;

// --- état de la dictée (protégé par g_m) ---
std::atomic<bool> g_recording{false};
std::atomic<bool> g_cancel{false};
std::deque<std::vector<float>> g_queue;  // phrases à transcrire
int g_pending = 0;                       // phrases en file + en cours
std::string g_text;                      // texte validé de la dictée en cours
bool g_finishing = false;
bool g_wantLoad = false;
uint64_t g_session = 0;

std::thread g_worker;    // transcription (vit toute la durée de l'application)
std::thread g_capture;   // capture (une par dictée)
std::atomic<bool> g_quit{false};
whisper_context* g_ctx = nullptr;

void emit(json::Value v) {
    if (g_emit) g_emit(v);
}
void emitState(const std::string& s, const std::string& err = "") {
    json::Value v = json::Value::object();
    v.set("type", "voiceState").set("state", s);
    if (!err.empty()) v.set("error", err);
    emit(v);
}

// Modèles : %LOCALAPPDATA%\Clodex\models (gros fichier, non synchronisé avec le profil
// itinérant, partagé quel que soit le dossier de données).
std::wstring modelsDir() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH * 2);
    std::wstring base = n && n < MAX_PATH * 2 ? std::wstring(buf, n) : util::appDataDir();
    util::ensureDir(base + L"\\Clodex");
    std::wstring d = base + L"\\Clodex\\models";
    util::ensureDir(d);
    return d;
}
std::wstring modelPath() { return modelsDir() + L"\\" + kModelFile; }

// ------------------------------------------------------------ transcription

// Chargement depuis un chemin Unicode (whisper ouvre sinon en ANSI).
bool loadModel(std::string& err) {
    if (g_ctx) return true;
    FILE* f = _wfopen(modelPath().c_str(), L"rb");
    if (!f) { err = i18n::tr("Modèle de dictée introuvable.", "Dictation model not found."); return false; }
    whisper_model_loader loader{};
    loader.context = f;
    loader.read = [](void* ctx, void* out, size_t n) -> size_t { return fread(out, 1, n, (FILE*)ctx); };
    loader.eof = [](void* ctx) -> bool { return feof((FILE*)ctx) != 0; };
    loader.close = [](void* ctx) { fclose((FILE*)ctx); };
    whisper_context_params cp = whisper_context_default_params();
    cp.use_gpu = false;
    cp.flash_attn = true;
    g_ctx = whisper_init_with_params(&loader, cp);
    if (!g_ctx) { err = i18n::tr("Impossible de charger le modèle de dictée.", "Could not load the dictation model."); return false; }
    return true;
}

bool isHallucination(const std::string& t) {
    std::string l = util::toLower(t);
    static const char* bad[] = {"amara.org", "sous-titres", "sous-titrage", "merci d'avoir regardé",
                                "abonnez-vous", "[musique]", "(musique)", "[blank_audio]"};
    for (auto b : bad)
        if (l.find(b) != std::string::npos) return true;
    return false;
}

// Supprime une phrase finale répétée (défaut connu des contextes audio réduits).
std::string dedupeTail(std::string t) {
    t = util::trim(t);
    for (size_t len = t.size() / 2; len >= 12; --len) {
        size_t a = t.size() - len;
        if (a < len) continue;
        std::string tail = util::trim(t.substr(a));
        std::string prev = util::trim(t.substr(a - len, len));
        if (!tail.empty() && tail == prev) return util::trim(t.substr(0, a));
    }
    return t;
}

std::string transcribe(const std::vector<float>& pcm, const std::string& context) {
    whisper_full_params p = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    p.language = "fr";
    unsigned hw = std::thread::hardware_concurrency();
    p.n_threads = (int)std::clamp(hw ? hw : 4u, 2u, 8u);
    p.no_context = true;
    p.print_progress = p.print_realtime = p.print_timestamps = p.print_special = false;
    p.suppress_blank = true;
    p.no_speech_thold = 0.6f;
    // Pas de nouvelles passes à température plus élevée : phrases courtes, réponse rapide.
    p.temperature_inc = 0.0f;
    p.single_segment = pcm.size() < (size_t)kRate * 15;
    // Borne le décodage (≈ 10 jetons par seconde de parole) : évite les boucles sur les phrases courtes.
    p.max_tokens = (int)(pcm.size() / kRate) * 10 + 24;
    // Contexte audio proportionnel à la durée : beaucoup plus rapide sur des phrases courtes.
    p.audio_ctx = (std::min)(1500, (int)(pcm.size() / kFrame) + 128);
    std::string prompt = context.size() > 200 ? context.substr(context.size() - 200) : context;
    if (!prompt.empty()) p.initial_prompt = prompt.c_str();
    if (whisper_full(g_ctx, p, pcm.data(), (int)pcm.size()) != 0) return "";
    std::string out;
    for (int i = 0; i < whisper_full_n_segments(g_ctx); ++i) {
        std::string seg = whisper_full_get_segment_text(g_ctx, i);
        if (isHallucination(seg)) continue;
        out += seg;
    }
    return dedupeTail(out);
}

void emitText() {
    json::Value v = json::Value::object();
    v.set("type", "voiceText").set("text", g_text).set("pending", g_pending);
    emit(v);
}

void workerLoop() {
    while (!g_quit) {
        std::vector<float> chunk;
        uint64_t session;
        {
            std::unique_lock<std::mutex> lk(g_m);
            g_cv.wait(lk, [] {
                return g_quit || !g_queue.empty() || (g_finishing && g_pending == 0) || (g_wantLoad && !g_ctx);
            });
            if (g_quit) break;
            if (g_queue.empty() && g_wantLoad && !g_ctx && !g_finishing) {
                g_wantLoad = false;
                lk.unlock();
                std::string err;
                if (!loadModel(err)) {
                    g_recording = false;
                    emitState("idle", err);
                } else if (g_recording) {
                    emitState("listening");
                }
                continue;
            }
            g_wantLoad = false;
            if (g_queue.empty()) {
                // Dictée terminée et tout est transcrit.
                g_finishing = false;
                json::Value v = json::Value::object();
                v.set("type", "voiceFinal").set("text", g_cancel ? std::string() : g_text);
                g_text.clear();
                lk.unlock();
                emit(v);
                emitState("idle");
                continue;
            }
            chunk = std::move(g_queue.front());
            g_queue.pop_front();
            session = g_session;
        }
        std::string err;
        if (!g_ctx) {
            emitState("loading");
            if (!loadModel(err)) {
                std::lock_guard<std::mutex> g(g_m);
                g_queue.clear();
                g_pending = 0;
                g_recording = false;
                emitState("idle", err);
                continue;
            }
            emitState(g_recording ? "listening" : "finishing");
        }
        std::string ctx;
        {
            std::lock_guard<std::mutex> g(g_m);
            ctx = g_text;
        }
        auto tq = std::chrono::steady_clock::now();
        std::string t = g_cancel ? std::string() : transcribe(chunk, ctx);
        if (getenv("CLODEX_VOICE_DEBUG")) fprintf(stderr, "[voice] %.2fs audio -> %lld ms\n", chunk.size() / 16000.0, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - tq).count());
        {
            std::lock_guard<std::mutex> g(g_m);
            if (session == g_session && !t.empty()) {
                if (!g_text.empty() && g_text.back() != ' ') g_text += ' ';
                g_text += util::trim(t);
            }
            --g_pending;
            emitText();
        }
        g_cv.notify_all();
    }
}

void enqueue(std::vector<float>&& chunk) {
    {
        std::lock_guard<std::mutex> g(g_m);
        g_queue.push_back(std::move(chunk));
        ++g_pending;
        emitText();
    }
    g_cv.notify_all();
}

// ------------------------------------------------------------ capture

// Découpage aux pauses : une phrase part en transcription dès que l'on
// marque un silence, pendant que l'on continue à parler.
struct Segmenter {
    std::vector<float> cur;     // phrase en cours (avec un peu de pré-roll)
    std::deque<float> preroll;  // 300 ms avant le début de la parole
    bool inSpeech = false;
    int silentFrames = 0, speechFrames = 0;
    float noise = 0.004f;
    float levelSmooth = 0;

    void flush(bool force) {
        if (speechFrames >= 8 || (force && speechFrames >= 3)) enqueue(std::move(cur));
        cur.clear();
        inSpeech = false;
        silentFrames = speechFrames = 0;
    }
    void feed(const int16_t* s, int n) {
        for (int off = 0; off + kFrame <= n; off += kFrame) {
            float frame[kFrame];
            double e = 0;
            for (int i = 0; i < kFrame; ++i) {
                frame[i] = s[off + i] / 32768.0f;
                e += frame[i] * frame[i];
            }
            float rms = (float)std::sqrt(e / kFrame);
            // Bruit de fond : suit lentement le minimum.
            noise = rms < noise ? noise * 0.9f + rms * 0.1f : noise * 0.999f + rms * 0.001f;
            bool speech = rms > (std::max)(0.012f, noise * 3.0f);
            levelSmooth = (std::max)(rms, levelSmooth * 0.85f);

            if (!inSpeech) {
                preroll.insert(preroll.end(), frame, frame + kFrame);
                while (preroll.size() > (size_t)kRate * 3 / 10) preroll.pop_front();
                if (speech) {
                    inSpeech = true;
                    cur.assign(preroll.begin(), preroll.end());
                    preroll.clear();
                }
            } else {
                cur.insert(cur.end(), frame, frame + kFrame);
            }
            if (inSpeech) {
                if (speech) { ++speechFrames; silentFrames = 0; }
                else ++silentFrames;
                size_t len = cur.size();
                if (silentFrames >= 30 && len >= (size_t)kRate) flush(false);           // pause de 600 ms
                else if (silentFrames >= 60) flush(false);                              // bruit isolé
                else if (len >= (size_t)kRate * 12 && silentFrames >= 8) flush(false);  // phrase longue
                else if (len >= (size_t)kRate * 20) flush(true);                        // coupe forcée
            }
        }
    }
    // Fin de dictée : la dernière phrase part, puis le message final.
    void finish(bool cancelled) {
        if (!cancelled && inSpeech) flush(true);
        {
            std::lock_guard<std::mutex> g(g_m);
            g_finishing = true;
        }
        g_cv.notify_all();
    }
};

void captureLoop() {
    HANDLE evt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    WAVEFORMATEX fmt{};
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 1;
    fmt.nSamplesPerSec = kRate;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 2;
    fmt.nAvgBytesPerSec = kRate * 2;
    HWAVEIN wi = nullptr;
    if (waveInOpen(&wi, WAVE_MAPPER, &fmt, (DWORD_PTR)evt, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(evt);
        g_recording = false;
        emitState("idle", i18n::tr("Aucun micro disponible. Vérifiez qu'un micro est branché et autorisé dans "
                                   "Paramètres > Confidentialité > Microphone.",
                                   "No microphone available. Check that a microphone is plugged in and allowed in "
                                   "Settings > Privacy > Microphone."));
        return;
    }
    const int kBuf = 8, kBufSamples = kFrame * 2;  // 8 × 40 ms
    std::vector<std::vector<int16_t>> bufs(kBuf, std::vector<int16_t>(kBufSamples));
    std::vector<WAVEHDR> hdrs(kBuf);
    for (int i = 0; i < kBuf; ++i) {
        hdrs[i] = {};
        hdrs[i].lpData = (LPSTR)bufs[i].data();
        hdrs[i].dwBufferLength = kBufSamples * 2;
        waveInPrepareHeader(wi, &hdrs[i], sizeof(WAVEHDR));
        waveInAddBuffer(wi, &hdrs[i], sizeof(WAVEHDR));
    }
    waveInStart(wi);
    if (g_ctx) emitState("listening");

    Segmenter seg;
    auto lastLevel = std::chrono::steady_clock::now();

    while (g_recording) {
        WaitForSingleObject(evt, 100);
        for (auto& h : hdrs) {
            if (!(h.dwFlags & WHDR_DONE)) continue;
            seg.feed((const int16_t*)h.lpData, (int)(h.dwBytesRecorded / 2));
            h.dwFlags &= ~WHDR_DONE;
            waveInAddBuffer(wi, &h, sizeof(WAVEHDR));
        }
        auto now = std::chrono::steady_clock::now();
        if (now - lastLevel > std::chrono::milliseconds(50)) {
            lastLevel = now;
            float lv = (std::min)(1.0f, std::sqrt(seg.levelSmooth * 6.0f));
            json::Value v = json::Value::object();
            v.set("type", "voiceLevel").set("level", (double)std::round(lv * 1000) / 1000);
            emit(v);
        }
    }
    waveInReset(wi);
    for (auto& h : hdrs) waveInUnprepareHeader(wi, &h, sizeof(WAVEHDR));
    waveInClose(wi);
    CloseHandle(evt);
    seg.finish(g_cancel);
}

// ------------------------------------------------------------ téléchargement

std::string hex(const unsigned char* d, size_t n) {
    static const char* h = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; ++i) { s += h[d[i] >> 4]; s += h[d[i] & 15]; }
    return s;
}

}  // namespace

void init(Emit e) {
    g_emit = std::move(e);
    g_worker = std::thread(workerLoop);
}

void shutdown() {
    g_cancel = true;
    g_recording = false;
    if (g_capture.joinable()) g_capture.join();
    g_quit = true;
    g_cv.notify_all();
    if (g_worker.joinable()) g_worker.join();
    if (g_ctx) whisper_free(g_ctx);
    g_ctx = nullptr;
}

bool modelInstalled() {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExW(modelPath().c_str(), GetFileExInfoStandard, &a)) return false;
    unsigned long long size = ((unsigned long long)a.nFileSizeHigh << 32) | a.nFileSizeLow;
    return size == kModelSize;
}

json::Value status() {
    json::Value v = json::Value::object();
    v.set("installed", modelInstalled()).set("model", "Whisper large-v3-turbo").set("sizeMb", (int)(kModelSize >> 20));
    return v;
}

bool downloadModel(const Emit& log) {
    int progress = 0;
    auto line = [&](const std::string& t) {
        json::Value m = json::Value::object();
        m.set("type", "voiceInstall").set("line", t).set("progress", progress);
        log(m);
    };
    if (modelInstalled()) return true;
    std::wstring part = modelPath() + L".part";
    line(i18n::tr("Téléchargement du modèle de dictée Whisper large-v3-turbo (", "Downloading the Whisper large-v3-turbo dictation model (") +
         std::to_string(kModelSize >> 20) + i18n::tr(" Mo)…", " MB)…"));

    HINTERNET ses = WinHttpOpen(L"Clodex/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) { line(i18n::tr("Connexion impossible.", "Could not connect.")); return false; }
    HINTERNET con = WinHttpConnect(ses, kModelHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", kModelPath, nullptr, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                        : nullptr;
    bool ok = req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
              WinHttpReceiveResponse(req, nullptr);
    DWORD statusCode = 0, sz = sizeof statusCode;
    if (ok)
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                            &statusCode, &sz, WINHTTP_NO_HEADER_INDEX);
    if (!ok || statusCode != 200) {
        line(i18n::tr("Échec du téléchargement (HTTP ", "Download failed (HTTP ") + std::to_string(statusCode) + ").");
        if (req) WinHttpCloseHandle(req);
        if (con) WinHttpCloseHandle(con);
        WinHttpCloseHandle(ses);
        return false;
    }

    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0);
    FILE* f = _wfopen(part.c_str(), L"wb");
    unsigned long long total = 0;
    int lastPct = -1;
    std::vector<char> buf(1 << 20);
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(req, buf.data(), (DWORD)buf.size(), &got)) { ok = false; break; }
        if (got == 0) break;
        if (f) fwrite(buf.data(), 1, got, f);
        BCryptHashData(hash, (PUCHAR)buf.data(), got, 0);
        total += got;
        int pct = (int)(total * 100 / kModelSize);
        if (pct != lastPct) {
            lastPct = pct;
            progress = (std::min)(pct, 100);
            line(i18n::tr("Modèle de dictée : ", "Dictation model: ") + std::to_string((std::min)(pct, 100)) + " %");
        }
    }
    if (f) fclose(f);
    unsigned char digest[32];
    BCryptFinishHash(hash, digest, 32, 0);
    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    WinHttpCloseHandle(req);
    WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);

    if (!ok || !f || total != kModelSize || hex(digest, 32) != kModelSha256) {
        DeleteFileW(part.c_str());
        line(i18n::tr("Le fichier téléchargé est incomplet ou ne correspond pas à l'empreinte attendue.",
                 "The downloaded file is incomplete or does not match the expected checksum."));
        return false;
    }
    if (!MoveFileExW(part.c_str(), modelPath().c_str(), MOVEFILE_REPLACE_EXISTING)) {
        line(i18n::tr("Impossible d'enregistrer le modèle.", "Could not save the model."));
        return false;
    }
    progress = 100;
    line(i18n::tr("Modèle de dictée installé et vérifié.", "Dictation model installed and verified."));
    return true;
}

void start() {
    if (g_recording) return;
    if (!modelInstalled()) {
        emitState("idle", i18n::tr("Le modèle de dictée n'est pas encore installé.", "The dictation model is not installed yet."));
        return;
    }
    if (g_capture.joinable()) g_capture.join();
    {
        std::lock_guard<std::mutex> g(g_m);
        if (g_finishing || g_pending > 0) {
            // La dictée précédente se termine encore : on la rattache à la nouvelle.
            g_finishing = false;
        } else {
            g_text.clear();
            ++g_session;
        }
    }
    g_cancel = false;
    g_recording = true;
    {
        // Le modèle se charge pendant que l'on commence à parler.
        std::lock_guard<std::mutex> g(g_m);
        g_wantLoad = true;
    }
    g_cv.notify_all();
    emitState(g_ctx ? "listening" : "loading");
    g_capture = std::thread(captureLoop);
}

bool transcribeFile(const std::wstring& wavPath) {
    std::string d;
    if (!util::readFile(wavPath, d) || d.size() < 44) return false;
    size_t pos = 12;
    const int16_t* pcm = nullptr;
    int n = 0;
    while (pos + 8 <= d.size()) {
        uint32_t sz = *(const uint32_t*)&d[pos + 4];
        if (memcmp(&d[pos], "data", 4) == 0) {
            pcm = (const int16_t*)&d[pos + 8];
            n = (int)((std::min)((size_t)sz, d.size() - pos - 8) / 2);
            break;
        }
        pos += 8 + sz;
    }
    if (!pcm) return false;
    {
        std::lock_guard<std::mutex> g(g_m);
        g_text.clear();
        ++g_session;
    }
    g_cancel = false;
    Segmenter seg;
    seg.feed(pcm, n);
    std::vector<int16_t> silence(kRate, 0);
    seg.feed(silence.data(), (int)silence.size());
    seg.finish(false);
    return true;
}

void stop() {
    if (!g_recording) return;
    g_recording = false;
    emitState("finishing");
    if (g_capture.joinable()) g_capture.join();
}

void cancel() {
    g_cancel = true;
    g_recording = false;
    if (g_capture.joinable()) g_capture.join();
    std::lock_guard<std::mutex> g(g_m);
    g_pending -= (int)g_queue.size();
    g_queue.clear();
    g_finishing = true;
    g_cv.notify_all();
}

}  // namespace voice
