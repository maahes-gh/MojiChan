#pragma once

// texthook/defs.h
// 8/23/2013 jichi

// 32ビット版と64ビット版はデータの形が異なります。同時に開いても混ざらないように名前を分けます。
#ifdef _WIN64
#define MOJICHAN_CHANNEL(name) L"MOJICHAN_X64_" name
#else
#define MOJICHAN_CHANNEL(name) L"MOJICHAN_X86_" name
#endif

// Pipes

constexpr auto HOOK_PIPE = L"\\\\.\\pipe\\" MOJICHAN_CHANNEL(L"HOOK");
constexpr auto HOST_PIPE = L"\\\\.\\pipe\\" MOJICHAN_CHANNEL(L"HOST");

// Sections

constexpr auto ITH_SECTION_ = L"VNR_SECTION_"; // _%d

// Mutexes

constexpr auto ITH_HOOKMAN_MUTEX_ = L"VNR_HOOKMAN_"; // ITH_HOOKMAN_%d
constexpr auto CONNECTING_MUTEX = MOJICHAN_CHANNEL(L"CONNECTING_PIPES");

// Events

constexpr auto PIPE_AVAILABLE_EVENT = MOJICHAN_CHANNEL(L"PIPE_AVAILABLE");

// Files

constexpr auto ITH_DLL = L"texthook"; // .dll but LoadLibrary automatically adds that
constexpr auto& GAME_CONFIG_FILE = L"TextractorConfig.txt";

// EOF
