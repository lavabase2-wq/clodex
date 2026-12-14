// Vérification de l'environnement au démarrage : Node.js, Claude Code, Codex,
// connexion de chaque CLI à un compte et niveau d'abonnement.
#pragma once
#include <functional>
#include <string>

#include "json.hpp"

namespace checks {

using Emit = std::function<void(const json::Value&)>;

struct Tools {
    std::wstring node, npm, claude, codex;  // chemins complets ("" si absents)
};

// Localise les exécutables (après rafraîchissement du PATH).
Tools locate();

// Lance toutes les vérifications et renvoie l'état complet :
// { items:[{id,label,status:"ok|warn|error",detail,fix:{kind,label}}], ready:bool,
//   claude:{plan,email}, codex:{plan} }
json::Value runAll();

// Corrige un élément (installation ou connexion). Bloquant : à appeler depuis
// un thread de travail. Les lignes de journal sont envoyées via emit.
// Renvoie true si l'action s'est terminée sans erreur.
bool fix(const std::string& id, const Emit& emit);

// Catalogue des modèles proposés pour chaque agent.
json::Value models();

// Forfaits minimum acceptés (« Pro ou plus »).
bool claudePlanOk(const std::string& plan);
bool codexPlanOk(const std::string& plan);

}  // namespace checks
