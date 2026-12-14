// Utilitaires Windows : conversions UTF-8/UTF-16, chemins, PATH, fichiers.
#pragma once
#include <windows.h>

#include <string>
#include <vector>

namespace util {

std::wstring widen(const std::string& s);
std::string narrow(const std::wstring& s);

// Dossier de données de l'application : %APPDATA%\Clodex (créé si besoin).
std::wstring appDataDir();
std::wstring homeDir();

bool readFile(const std::wstring& path, std::string& out);
bool writeFileAtomic(const std::wstring& path, const std::string& data);
bool fileExists(const std::wstring& path);
bool dirExists(const std::wstring& path);
void ensureDir(const std::wstring& path);

// Recharge le PATH depuis le registre (machine + utilisateur) et ajoute les
// emplacements d'installation connus de Node, npm et Claude Code. Nécessaire
// après une installation : notre processus garde sinon l'ancien PATH.
void refreshPath();

// Cherche un exécutable dans le PATH (.exe, .cmd, .bat). Chaîne vide si absent.
std::wstring findExecutable(const std::wstring& name);

// Construit une ligne de commande Windows correctement échappée.
std::wstring quoteArg(const std::wstring& arg);
// Ligne de commande complète : les scripts .cmd/.bat passent par cmd.exe.
std::wstring buildCommandLine(const std::wstring& exe, const std::vector<std::wstring>& args);

std::string newId();  // identifiant aléatoire hexadécimal
int64_t nowMs();      // horodatage Unix en millisecondes

std::string trim(const std::string& s);
std::string toLower(std::string s);
// Tronque proprement une chaîne UTF-8 sans couper un caractère multi-octets.
std::string truncateUtf8(const std::string& s, size_t maxBytes);

}  // namespace util
