// Dictée vocale locale : capture micro (waveIn, 16 kHz mono), découpage aux
// pauses, transcription par whisper.cpp (modèle large-v3-turbo, hors ligne).
// Les événements partent vers l'interface via emit :
//   voiceState {state: idle|loading|listening|finishing, error?}
//   voiceLevel {level: 0..1}            ~20 fois par seconde pendant l'écoute
//   voiceText  {text, pending}          texte validé + nombre de phrases en cours
//   voiceFinal {text}                   fin de dictée
#pragma once
#include <functional>
#include <string>

#include "json.hpp"

namespace voice {

using Emit = std::function<void(const json::Value&)>;

void init(Emit emit);
void shutdown();

// Modèle : présence, nom, taille. Téléchargement bloquant (vérifié SHA-256).
bool modelInstalled();
json::Value status();
bool downloadModel(const Emit& log);

// Démarre / arrête / annule une dictée.
void start();
void stop();
void cancel();

// Test : transcrit un fichier WAV 16 kHz mono comme une dictée (voiceText/voiceFinal).
bool transcribeFile(const std::wstring& wavPath);

}  // namespace voice
