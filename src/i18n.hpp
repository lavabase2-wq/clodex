#pragma once
// Langue de l'interface : celle de Windows. Français si Windows est en français, anglais sinon.
// La variable d'environnement CLODEX_LANG=fr|en la force (tests).
#include <windows.h>

#include <cstring>
#include <string>

namespace i18n {

inline bool en() {
    static const bool v = [] {
        char buf[8] = {};
        if (GetEnvironmentVariableA("CLODEX_LANG", buf, sizeof buf) > 0) return _strnicmp(buf, "fr", 2) != 0;
        return PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_FRENCH;
    }();
    return v;
}
inline const char* code() { return en() ? "en" : "fr"; }
inline const char* tr(const char* fr, const char* en_) { return en() ? en_ : fr; }
inline const wchar_t* tr(const wchar_t* fr, const wchar_t* en_) { return en() ? en_ : fr; }
inline std::string tr(const std::string& fr, const std::string& en_) { return en() ? en_ : fr; }

}  // namespace i18n
