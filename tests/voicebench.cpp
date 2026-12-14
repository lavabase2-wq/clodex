// Mesure la vitesse et la qualité de la dictée : clodex_voicebench <modele.bin> <audio16k.wav>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <thread>
#include <vector>

#include "whisper.h"

static std::vector<float> readWav(const char* path) {
    std::ifstream f(path, std::ios::binary);
    std::vector<char> d((std::istreambuf_iterator<char>(f)), {});
    size_t pos = 12;
    while (pos + 8 <= d.size()) {
        uint32_t sz;
        memcpy(&sz, &d[pos + 4], 4);
        if (memcmp(&d[pos], "data", 4) == 0) {
            std::vector<float> out(sz / 2);
            for (size_t i = 0; i < out.size(); ++i) {
                int16_t s;
                memcpy(&s, &d[pos + 8 + i * 2], 2);
                out[i] = s / 32768.0f;
            }
            return out;
        }
        pos += 8 + sz;
    }
    return {};
}

int main(int argc, char** argv) {
    if (argc < 3) return 1;
    auto pcm = readWav(argv[2]);
    printf("audio %.1fs\n", pcm.size() / 16000.0);
    auto t0 = std::chrono::steady_clock::now();
    whisper_context_params cp = whisper_context_default_params();
    cp.use_gpu = false;
    cp.flash_attn = argc > 4 && argv[4][0] == '1';
    whisper_context* ctx = whisper_init_from_file_with_params(argv[1], cp);
    auto ms = [&](auto a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); };
    printf("load %.0f ms\n", ms(t0));
    int threads = (int)std::thread::hardware_concurrency();
    if (threads > 8) threads = 8;
    if (argc > 3) threads = atoi(argv[3]);
    printf("threads %d flash %d\n", threads, (int)cp.flash_attn);
    for (int pass = 0; pass < 3; ++pass) {
        whisper_full_params p = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
        p.language = "fr";
        p.n_threads = threads;
        p.no_context = true;
        p.single_segment = false;
        p.print_progress = p.print_realtime = p.print_timestamps = p.print_special = false;
        size_t n = pcm.size();
        if (pass == 1) n = (std::min)(n, (size_t)16000 * 4);
        if (pass >= 1) p.audio_ctx = (int)(n / 16000.0 * 50) + 64;
        auto t = std::chrono::steady_clock::now();
        whisper_full(ctx, p, pcm.data(), (int)n);
        printf("pass %d (%.1fs, audio_ctx %d): %.0f ms\n  ", pass, n / 16000.0, p.audio_ctx, ms(t));
        for (int i = 0; i < whisper_full_n_segments(ctx); ++i) printf("%s", whisper_full_get_segment_text(ctx, i));
        printf("\n");
    }
    whisper_free(ctx);
}
