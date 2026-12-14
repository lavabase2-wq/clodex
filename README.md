# Clodex

Application Windows native (C++ / Win32 + WebView2) qui fait **travailler Claude Code et Codex ensemble** comme un binôme de développeurs, avec une interface de chat proche de claude.ai / chatgpt.com.

- **Architecte** (Claude ou Codex, au choix) : analyse la demande, rédige le plan, puis **relit le code** du développeur (bugs, cas limites, build, sécurité) et rend un verdict.
- **Développeur** (l'autre agent) : implémente le plan, lance builds et tests, applique les corrections.
- Boucle **plan → code → revue → corrections** jusqu'à l'approbation (nombre de cycles réglable).
- `@claude …` ou `@codex …` en début de message : parler directement à un seul agent.

## Installation

Téléchargez **`Clodex-1.0.0-x64.msi`** dans les [Releases](https://github.com/lavabase2-wq/clodex/releases) et lancez-le. Clodex s'installe dans *Program Files*, avec un raccourci dans le menu Démarrer et sur le bureau. Un `Clodex.exe` seul, sans installation, est aussi disponible.

L'installeur n'est pas signé : au premier lancement, Windows SmartScreen peut afficher « Windows a protégé votre ordinateur ». Cliquez sur *Informations complémentaires*, puis *Exécuter quand même*.

Clodex est gratuit et open source. Il utilise **vos propres abonnements** Claude et ChatGPT : il pilote les outils officiels `claude` et `codex` installés sur votre machine, sans jamais lire ni transmettre vos jetons.

L'application et l'installeur s'affichent dans la langue de Windows : en français si Windows est en français, en anglais sinon (*The app and the installer follow the Windows display language: French or English.*)

## Prérequis

| Élément | Exigence |
| --- | --- |
| Claude Code | connecté à un abonnement **Claude Pro, Max, Team ou Enterprise** |
| Codex CLI | connecté avec un compte **ChatGPT Plus, Pro, Business, Enterprise ou Edu** |
| Node.js | nécessaire pour installer Codex (npm) |
| Windows 10/11 | runtime WebView2 (présent par défaut sur Windows 11) |

**À chaque lancement**, Clodex vérifie tout cela :

- `claude auth status` : connexion et forfait.
- `codex login status` : connexion ChatGPT.
- Le forfait ChatGPT est lu dans `~/.codex/auth.json`. Aucun jeton n'est transmis.

S'il manque quelque chose, Clodex **l'installe automatiquement au lancement, sans clic**, une étape après l'autre, en revérifiant entre chaque :

1. **Node.js** : installé via `winget`.
2. **Claude Code** : installé via son installeur officiel.
3. **Codex** : installé via `npm i -g @openai/codex`.
4. **Connexions** : une console s'ouvre et lance `claude auth login` / `codex login`. Il ne reste qu'à valider la connexion dans le navigateur ; la console se ferme toute seule quand c'est réussi.

Chaque étape n'est tentée qu'une fois par lancement. En cas d'échec, l'écran de vérification affiche le journal et des boutons pour réessayer.

Pour que les abonnements soient bien utilisés, Clodex retire de l'environnement transmis aux agents les variables `ANTHROPIC_API_KEY`, `OPENAI_API_KEY` et `CODEX_API_KEY`.

## Interface

- **Barre de saisie** : `+` pour joindre des fichiers ou choisir le dossier du projet, micro pour dicter.
- **Sous la saisie, à gauche** : le modèle et l'effort de chaque agent (Claude, Codex). Un clic ouvre le menu : modèles (touches 1 à 9), sous-menu *Effort*, inversion des rôles.
- **Sous la saisie, à droite** : limites d'utilisation des abonnements (session de 5 h, semaine) et contexte occupé de chaque agent. Un clic ouvre le détail avec les heures de réinitialisation.
- **`/`** dans la saisie : les commandes des deux agents côte à côte, Claude à gauche et Codex à droite. Flèches pour naviguer, ←/→ pour changer de colonne, Entrée pour choisir. Codex n'interprète pas les commandes en mode non interactif : Clodex émule `/review`, `/init` et `/compact`, et ses skills s'insèrent sous la forme `$nom`.
- **Rond de particules** : il s'affiche quand la conversation est vide et réagit au survol. Un petit rond animé apparaît à côté de l'agent qui réfléchit (orange pour Claude, blanc pour Codex), et le rond réagit à la voix pendant la dictée.

Sources des données, toutes locales et sans appel au modèle :

- **Limites Claude** : `claude -p /usage`.
- **Commandes Claude** : événement `init` de Claude Code.
- **Limites, skills et modèle par défaut de Codex** : `codex app-server`.
- **Contexte** : rapporté par chaque CLI après chaque réponse.

## Dictée vocale

- **Hors ligne** : la transcription utilise [whisper.cpp](https://github.com/ggml-org/whisper.cpp) (licence MIT), compilé dans l'exe, avec le modèle *large-v3-turbo* quantifié.
- **Installation automatique** : au premier lancement, Clodex télécharge le modèle (environ 550 Mo, empreinte SHA-256 vérifiée) dans `%LOCALAPPDATA%\Clodex\models`.
- **Utilisation** : micro ou `Ctrl+M` pour commencer, puis parlez naturellement. Chaque phrase s'écrit dans la saisie à la pause suivante, sans attendre la fin de la dictée. Cliquez de nouveau pour terminer.
- **Vitesse** : sur le processeur, une phrase de 4 s s'écrit environ 2,5 s après la pause.

## Utilisation

1. Lancez `Clodex.exe`.
2. Choisissez le **dossier du projet** (en haut à droite).
3. Ouvrez la pastille **Architecte → Développeur** pour inverser les rôles, choisir les modèles et l'effort de raisonnement de chaque agent, et fixer le nombre maximum de revues.
4. Décrivez ce que vous voulez construire. Les deux agents travaillent en direct dans le fil, avec leurs actions (commandes, fichiers modifiés) dépliables.

Les conversations sont enregistrées dans `%APPDATA%\Clodex`. Chaque agent garde sa session d'un message à l'autre.

### Permissions des agents

| Rôle | Claude Code | Codex |
| --- | --- | --- |
| Architecte / relecteur | lecture, recherche, `git diff/status/log`, commandes de test et de build ; **aucune édition** | bac à sable `read-only` |
| Développeur | édition des fichiers + commandes (`acceptEdits`) | bac à sable `workspace-write` + réseau |

## Compiler

Prérequis : Visual Studio 2022 Build Tools (charge de travail « Développement Desktop en C++ »), CMake et Ninja.

```bat
build.bat
```

Produit `Clodex.exe`, un seul fichier : l'interface est intégrée en ressource et le runtime C++ est lié statiquement.

Installeur MSI (après `build.bat`), sans outil à installer :

```bat
py -3.12 installer\make_msi.py
```

Produit `dist\Clodex-<version>-x64.msi`.

Développement de l'interface :

- **Rechargement depuis le disque** : `set CLODEX_UI_DIR=%CD%\ui` avant de lancer `Clodex.exe` sert `ui/` depuis le disque (F5 pour recharger, DevTools activés).
- **Aperçu sans le moteur** : ouvrez `ui/index.html` dans un navigateur. Un backend de démonstration s'active, avec des jeux de données `?data=demo|worst|empty|one|many`, plus `&checks` pour l'écran de configuration en échec.

Banc d'essai d'une vraie collaboration, sans interface :

```bat
cmake --build build --target clodex_smoke
set CLODEX_DATA_DIR=%TEMP%\clodex-test
build\clodex_smoke.exe C:\chemin\projet claude "Ajoute un test" sonnet "" low
```

## Architecture

```
src/main.cpp          fenêtre Win32, hôte WebView2, pont de messages JSON
src/orchestrator.*    boucle plan → code → revue → corrections, prompts des rôles
src/agents.*          lancement de `claude -p --output-format stream-json` et `codex exec --json`,
                      traduction de leurs événements en flux commun (texte, outils, état)
src/checks.*          vérification et installation de l'environnement, catalogue des modèles
src/process.*         processus sans console, Job Object (arrêt de toute l'arborescence)
src/store.*           conversations et réglages persistés
src/voice.*           dictée : capture micro, découpage aux pauses, whisper.cpp
src/usage.*           limites d'abonnement, contexte, commandes « / »
src/json.hpp          parseur/sérialiseur JSON autonome
src/i18n.hpp          langue de l'interface (celle de Windows : français ou anglais)
ui/                   interface (HTML/CSS/JS sans dépendance)
third_party/webview2  en-têtes et chargeur statique du SDK WebView2 (Microsoft, licence BSD)
third_party/whisper.cpp  reconnaissance vocale (ggml-org, licence MIT), v1.9.6
res/logo.svg          logo de Clodex
installer/make_msi.py installeur MSI, écrit avec le moteur Windows Installer (Python 3.12, msilib)
```

## Limites connues

- La dictée tourne sur le processeur. L'accélération par la carte graphique (Vulkan) demande le SDK Vulkan au moment de la compilation.
- Le bac à sable Windows de Codex peut masquer certains outils de votre PATH (par exemple Python installé dans le profil utilisateur). Codex le signale et contourne le problème, mais l'installer pour tous les utilisateurs l'évite.
- Les limites d'utilisation restent celles de vos abonnements. Un cycle complet consomme du quota sur les deux comptes.

## Licence

[MIT](LICENSE). Les composants tiers gardent leur licence : whisper.cpp (MIT), SDK WebView2 (BSD, Microsoft).

**Marques.** Claude et le logo de Claude sont des marques d'Anthropic. OpenAI, Codex, ChatGPT et le logo d'OpenAI sont des marques d'OpenAI. Clodex est un projet indépendant, non affilié à Anthropic ni à OpenAI et non approuvé par eux ; leurs logos servent uniquement à indiquer quel agent parle.
