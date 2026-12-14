// Limites d'utilisation des abonnements, contexte des sessions et commandes
// « / » de chaque agent. Les données viennent des CLI officielles :
//   Claude : « claude -p /usage » (commande locale, sans appel au modèle) ;
//   Codex  : « codex app-server » (account/rateLimits/read, skills/list) et
//            les journaux de session ~/.codex/sessions (contexte, limites).
#pragma once
#include <functional>
#include <string>

#include "json.hpp"

namespace usage {

using Emit = std::function<void(const json::Value&)>;

void init(Emit emit);

// Rafraîchit limites et commandes (bloquant, quelques secondes) puis émet
// {type:"limits", limits} et {type:"commands", commands}.
void refreshClaude(const std::wstring& cwd = L"");
void refreshCodex(const std::wstring& cwd = L"");
// Version asynchrone, limitée à un rafraîchissement par agent toutes les 20 s.
void refreshAsync(bool claude, bool codex, const std::wstring& cwd = L"");

json::Value limits();    // {claude:{windows:[...], updated}, codex:{...}}
json::Value commands();  // {claude:[{name,desc,kind}], codex:[...]}

// Contexte et limites d'un fil Codex, lus dans son journal de session.
// {used, window, limits?} ; objet vide si introuvable.
json::Value codexThreadInfo(const std::string& threadId);
// Met à jour les limites Codex à partir d'un objet rate_limits (journal).
void setCodexLimits(const json::Value& rateLimits);

}  // namespace usage
