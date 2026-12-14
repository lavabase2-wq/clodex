cmake_minimum_required(VERSION 3.20)
project(Clodex LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Runtime C++ statique : un seul .exe, sans DLL à distribuer.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Dictée vocale : whisper.cpp (MIT), compilé en bibliothèque statique, CPU (AVX2).
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
set(GGML_AVX ON CACHE BOOL "" FORCE)
set(GGML_AVX2 ON CACHE BOOL "" FORCE)
set(GGML_FMA ON CACHE BOOL "" FORCE)
set(GGML_F16C ON CACHE BOOL "" FORCE)
set(GGML_OPENMP OFF CACHE BOOL "" FORCE)
set(GGML_CCACHE OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/whisper.cpp EXCLUDE_FROM_ALL)

set(WEBVIEW2_DIR ${CMAKE_SOURCE_DIR}/third_party/webview2)

add_executable(Clodex WIN32
  src/main.cpp
  src/util.cpp
  src/process.cpp
  src/checks.cpp
  src/agents.cpp
  src/store.cpp
  src/orchestrator.cpp
  src/voice.cpp
  src/usage.cpp
  res/app.rc
)

# Recompiler les ressources quand l'interface change.
set_source_files_properties(res/app.rc PROPERTIES OBJECT_DEPENDS
  "${CMAKE_SOURCE_DIR}/ui/index.html;${CMAKE_SOURCE_DIR}/ui/app.css;${CMAKE_SOURCE_DIR}/ui/app.js;${CMAKE_SOURCE_DIR}/res/app.ico;${CMAKE_SOURCE_DIR}/res/app.manifest")

target_include_directories(Clodex PRIVATE src ${WEBVIEW2_DIR}/include)
target_compile_definitions(Clodex PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
target_compile_options(Clodex PRIVATE /utf-8 /W4 /permissive- /EHsc /wd4100)
target_link_options(Clodex PRIVATE /MANIFEST:NO)
target_link_libraries(Clodex PRIVATE
  ${WEBVIEW2_DIR}/lib/WebView2LoaderStatic.lib
  whisper winmm bcrypt winhttp
  dwmapi shlwapi shell32 ole32 version advapi32 user32 gdi32)
set_target_properties(Clodex PROPERTIES OUTPUT_NAME Clodex)

# Banc d'essai console (non distribué) : collaboration réelle sans interface.
add_executable(clodex_smoke tests/smoke.cpp src/util.cpp src/process.cpp src/checks.cpp src/agents.cpp src/store.cpp src/orchestrator.cpp src/usage.cpp)
target_include_directories(clodex_smoke PRIVATE src)
target_compile_definitions(clodex_smoke PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
target_compile_options(clodex_smoke PRIVATE /utf-8 /W4 /permissive- /EHsc /wd4100)
target_link_libraries(clodex_smoke PRIVATE shlwapi shell32 ole32 advapi32)
set_target_properties(clodex_smoke PROPERTIES EXCLUDE_FROM_ALL TRUE)

# Mesure de vitesse de la dictée (non distribué).
add_executable(clodex_voicebench tests/voicebench.cpp)
target_compile_options(clodex_voicebench PRIVATE /utf-8 /EHsc)
target_link_libraries(clodex_voicebench PRIVATE whisper)
set_target_properties(clodex_voicebench PROPERTIES EXCLUDE_FROM_ALL TRUE)

# Test de la dictée sur un fichier audio (non distribué).
add_executable(clodex_voicetest tests/voicetest.cpp src/voice.cpp src/util.cpp)
target_include_directories(clodex_voicetest PRIVATE src)
target_compile_definitions(clodex_voicetest PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
target_compile_options(clodex_voicetest PRIVATE /utf-8 /EHsc)
target_link_libraries(clodex_voicetest PRIVATE whisper winmm bcrypt winhttp shlwapi shell32 ole32 advapi32)
set_target_properties(clodex_voicetest PROPERTIES EXCLUDE_FROM_ALL TRUE)
