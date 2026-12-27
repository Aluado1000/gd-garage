// Pecinhas que o spawn.cpp do Kerosene (MIT, github.com/ACDevkit/Kerosene) usa, na versao minima do GD Garage.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include "main.h"
#include "nativecaller.h"
#include "natives.h"
namespace util {
std::string fmt(const char* f, ...);
void log(const char* f, ...);
double now();
struct Ini { void load(const std::wstring&) {} int geti(const char*, int d) { return d; } };
inline std::wstring dataDir() { return L""; }
}
namespace i18n { inline std::string tr(const char* s) { return s; } }
namespace game { bool exists(const Entity& e); bool deleteEntity(Entity& e); }
namespace vspawn { bool vehicle(uint64_t key, Vector3 pos, float heading, Vehicle* out, std::string* why); void tickLate(double now); bool lastTimedOut(); bool statsAsk(const Vehicle& v, std::string* why); int statsPoll(float out[2][6]); bool shopHook(HMODULE mod, bool ultimate, const std::vector<uint32_t>& paid, std::string* why); int shopPatch(int most); void shopClose(); bool shopCame(); bool shopMenu();
bool giveItemRawTo(const Ped& p, const uint64_t parent[2], uint32_t item, uint64_t c3, uint64_t c4, uint64_t c5, std::string* why); }
