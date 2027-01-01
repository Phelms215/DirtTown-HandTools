// Just enough of Windows for the hotbar to run in test/screen/screen.cpp, without the game
#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#define __try try
#define __except(x) catch (...)
#define WINAPI
using HMODULE = void*; using FARPROC = void*;
inline int _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
struct MLApi;
inline HMODULE GetModuleHandleA(const char*) { return nullptr; }
inline FARPROC GetProcAddress(HMODULE, const char*) { return nullptr; }
