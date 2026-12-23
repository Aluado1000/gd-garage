// GDGarage.asi - menu da garagem para GTA VI (ViceHook 0.24 ou mais novo). GPL-3.0.
// Creditos: Save Garage (NotHGM, GPL-3.0), Kerosene (ACDevkit, MIT), ViceHook, gta6-ps5-to-victory (Noamb15, MIT), alfizari.
#include "saves.hpp"
#include "perf.hpp"
#include "spawn/kerosene.h"
#include "foto.hpp"
#include "pacote.hpp"
#include <atomic>
#include <functional>
#include <memory>

// ============================================================ utilidades
static HMODULE g_mod; static std::wstring g_dir, g_photos, g_new;  // g_photos: as antigas, por modelo; g_new: as do estudio, uma por opcao do catalogo
namespace util {
std::string fmt(const char* f, ...) { char b[2048]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
void log(const char* f, ...) { char b[1900]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); logLine((std::string("[GD Garage] ") + b).c_str()); }
double now() { return double(GetTickCount64()) / 1000.0; }
}
using util::fmt; using util::now;
namespace game {
bool exists(const Entity& e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e); }
bool deleteEntity(Entity& e) {
    if (!exists(e)) { e = Entity{}; return true; }
    if (e == PLAYER::PLAYER_PED_ID()) return false;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE); Entity r = e;
    if (ENTITY::IS_ENTITY_A_VEHICLE(r)) VEHICLE::DELETE_VEHICLE(reinterpret_cast<Any>(&r)); else ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&r));
    if (exists(e)) { r = e; ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&r)); }
    const bool gone = !exists(e); if (gone) e = Entity{}; return gone;
}
}
static Ped me() { return PLAYER::PLAYER_PED_ID(); }
static Vehicle myCar() { const Ped p = me(); if (!PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) return {}; const Vehicle v = PED::GET_VEHICLE_PED_IS_USING(p, FALSE); return game::exists(v) ? v : Vehicle{}; }
static bool has(uint64_t n) { return nativeExists(n) != FALSE; }

// a chave de 64 bits de um modelo: MurmurHash3 x64 128, semente 0, nome em minusculas (como no Kerosene)
static uint64_t modelKey(const std::string& n) {
    std::string s = n; for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32;
    auto rl = [](uint64_t x, int r) { return x << r | x >> (64 - r); }; auto mix = [](uint64_t k) { k ^= k >> 33; k *= 0xff51afd7ed558ccdull; k ^= k >> 33; k *= 0xc4ceb9fe1a85ec53ull; return k ^ k >> 33; };
    const uint64_t c1 = 0x87c37b91114253d5ull, c2 = 0x4cf5ad432745937full; uint64_t h1 = 0, h2 = 0; size_t i = 0;
    for (; i + 16 <= s.size(); i += 16) { uint64_t a, b; memcpy(&a, &s[i], 8); memcpy(&b, &s[i + 8], 8); h1 ^= rl(a * c1, 31) * c2; h1 = (rl(h1, 27) + h2) * 5 + 0x52dce729; h2 ^= rl(b * c2, 33) * c1; h2 = (rl(h2, 31) + h1) * 5 + 0x38495ab5; }
    uint64_t t[2] = {0, 0}; memcpy(t, s.data() + i, s.size() - i); if (s.size() - i > 8) h2 ^= rl(t[1] * c2, 33) * c1; if (s.size() > i) h1 ^= rl(t[0] * c1, 31) * c2;
    h1 ^= s.size(); h2 ^= s.size(); h1 += h2; h2 += h1; h1 = mix(h1); h2 = mix(h2); return h1 + h2;
}

// ============================================================ dados (lidos numa thread, para nao travar o jogo)
struct Data { gd::Catalog cat; std::vector<gd::Stored> mine; std::vector<gd::Place> places; std::string save, error; };
static std::shared_ptr<Data> g_data; static std::shared_ptr<gd::Catalog> g_cat; static std::shared_ptr<Data> g_fresh;
static std::atomic<int> g_load{0};  // 0 parado, 1 lendo, 2 pronto
static DWORD WINAPI loader(LPVOID) {
    auto d = std::make_shared<Data>();
    try {
        if (g_data && !g_data->cat.cars.empty()) d->cat = g_data->cat; else d->cat = gd::loadCatalog(gd::readFile(g_dir + L"catalogo.txt"));
        auto s = gd::findSaves(g_dir); gd::need(!s.empty(), "nao achei os saves deste emulador");
        const gd::Bytes jv = gd::decodeAsav(gd::readFile(s[0].dir + L"0")); d->mine = gd::listStored(jv, d->cat); d->places = gd::listPlaces(jv, d->mine); d->save = s[0].title;
    } catch (const std::exception& e) { d->error = e.what(); }
    g_fresh = d; g_load = 2; return 0;
}
static void reload() { int z = 0; if (g_load.compare_exchange_strong(z, 1)) { HANDLE h = CreateThread(nullptr, 1 << 20, loader, nullptr, 0, nullptr); if (h) CloseHandle(h); else g_load = 0; } }
static void takeLoaded() { if (g_load == 2) { g_data = g_fresh; g_fresh.reset(); g_load = 0; if (!g_data->error.empty()) util::log("leitura: %s", g_data->error.c_str()); else util::log("lidos %zu veiculos guardados e %zu do catalogo", g_data->mine.size(), g_data->cat.cars.size()); } }

static std::vector<gd::Pending> g_pend;
// O lancador do emulador fecha, junto com o jogo, tudo o que o jogo abriu. Por isso quem abre o Aplicar e o Windows (explorer), fora desse grupo:
// aberto daqui, ele morria antes de gravar a troca no save.
static bool startDirect() {
    wchar_t cmd[MAX_PATH * 2]; const std::wstring exe = g_dir + L"GDGarage-Aplicar.exe"; swprintf(cmd, MAX_PATH * 2, L"\"%ls\" %lu", exe.c_str(), GetCurrentProcessId());
    STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB, nullptr, g_dir.c_str(), &si, &pi) &&
        !CreateProcessW(exe.c_str(), cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, g_dir.c_str(), &si, &pi)) return false;
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true;  // se ja houver um esperando, este sai sozinho
}
static DWORD WINAPI helperThread(LPVOID) {
    static std::atomic<bool> busy{false}; if (busy.exchange(true)) return 0;
    if (!gd::helperAlive(g_dir)) {
        std::wstring d = g_dir; if (!d.compare(0, 4, L"\\\\?\\")) d.erase(0, 4); wchar_t win[MAX_PATH] = {}; GetWindowsDirectoryW(win, MAX_PATH);
        const std::wstring ex = std::wstring(win) + L"\\explorer.exe"; std::wstring cmd = L"\"" + ex + L"\" \"" + d + L"GDGarage-Aplicar.exe\""; STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
        if (CreateProcessW(ex.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, d.c_str(), &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
        bool ok = false; for (int i = 0; i < 80 && !ok; ++i) { Sleep(100); ok = gd::helperAlive(g_dir); }
        util::log(ok ? "Aplicar aberto pelo Windows: espera o jogo fechar" : "o Windows nao abriu o Aplicar; abrindo direto (pode fechar junto com o jogo)"); if (!ok && !startDirect()) util::log("o Aplicar nao abriu: erro %lu", GetLastError());
    }
    busy = false; return 0;
}
static bool startHelper() {
    if (GetFileAttributesW((g_dir + L"GDGarage-Aplicar.exe").c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    HANDLE h = CreateThread(nullptr, 0, helperThread, nullptr, 0, nullptr); if (!h) return startDirect(); CloseHandle(h); return true;
}

// ============================================================ opcoes do carro
struct Opt { bool fuel = false, god = false, repair = false, tyres = false, one = true, inside = false; int power = 0, top = 0; } g_o;
static const float kPow[] = {1, 1.5f, 2, 3, 5, 10}; static const char* const kPowN[] = {"Original", "1,5x", "2x", "3x", "5x", "10x"};
static const int kTop[] = {0, 10, 20, 40, 60, 100};
static void saveOpts() {
    auto w = [](const wchar_t* k, int v) { WritePrivateProfileStringW(L"opcoes", k, std::to_wstring(v).c_str(), (g_dir + L"GDGarage.ini").c_str()); };
    w(L"gasolina", g_o.fuel); w(L"blindado", g_o.god); w(L"conserto", g_o.repair); w(L"pneus", g_o.tyres); w(L"um_por_vez", g_o.one); w(L"entrar", g_o.inside); w(L"potencia", g_o.power); w(L"velocidade", g_o.top);
}
static int g_key = VK_DELETE; static std::string keyName() { return g_key == VK_DELETE ? "Delete" : g_key == VK_HOME ? "Home" : g_key == VK_END ? "End" : fmt("F%d", g_key - VK_F1 + 1); }
static void loadOpts() {
    const std::wstring f = g_dir + L"GDGarage.ini"; auto r = [&](const wchar_t* k, int d) { return int(GetPrivateProfileIntW(L"opcoes", k, d, f.c_str())); };
    g_o.fuel = r(L"gasolina", 0); g_o.god = r(L"blindado", 0); g_o.repair = r(L"conserto", 0); g_o.tyres = r(L"pneus", 0); g_o.one = r(L"um_por_vez", 1); g_o.inside = r(L"entrar", 0);
    g_o.power = std::clamp(r(L"potencia", 0), 0, 5); g_o.top = std::clamp(r(L"velocidade", 0), 0, 5);
    wchar_t b[MAX_PATH] = {}; GetPrivateProfileStringW(L"teclas", L"abrir", L"DELETE", b, 32, f.c_str());
    if (towupper(b[0]) == L'F') { int n = _wtoi(b + 1); if (n >= 1 && n <= 12) g_key = VK_F1 + n - 1; } if (!_wcsicmp(b, L"DELETE") || !_wcsicmp(b, L"DEL")) g_key = VK_DELETE; if (!_wcsicmp(b, L"HOME")) g_key = VK_HOME; if (!_wcsicmp(b, L"END")) g_key = VK_END;
    GetPrivateProfileStringW(L"pastas", L"fotos", L"", b, MAX_PATH, f.c_str()); g_photos = b;
    if (g_photos.empty()) { g_photos = g_dir + L"..\\..\\..\\Backup\\Fotos-carros"; }
    if (g_photos.back() != L'\\') g_photos += L'\\';
    g_new = g_dir + L"fotos\\"; CreateDirectoryW(g_new.c_str(), nullptr);
}
static void repair(const Vehicle& v) { VEHICLE::SET_VEHICLE_FIXED(v); VEHICLE::SET_VEHICLE_ENGINE_HEALTH(v, 1000.f); VEHICLE::SET_VEHICLE_BODY_HEALTH(v, 1000.f); VEHICLE::SET_VEHICLE_PETROL_TANK_HEALTH(v, 1000.f); }
static bool damaged(const Vehicle& v) {  // a vida vai de 0 a 1 no GTA VI
    for (int t = 0; t < 8; ++t) if (VEHICLE::IS_VEHICLE_TYRE_BURST(v, t, FALSE)) return true;
    const float w = std::min({VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v), VEHICLE::GET_VEHICLE_BODY_HEALTH(v), VEHICLE::GET_VEHICLE_PETROL_TANK_HEALTH(v)});
    return w < 0.975f || (w < 0.999f && ENTITY::GET_ENTITY_SPEED(v) > 1.f);
}
static void protect(const Vehicle& v, bool on) { ENTITY::SET_ENTITY_INVINCIBLE(v, on); VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, !on); VEHICLE::SET_VEHICLE_CAN_BREAK(v, !on); }
constexpr uint64_t kFuelSet = 0x27AF2B2CB362AC7Bull, kFuelMin = 0x6B5AE56CDDA2D72Aull;
static void fuelMin(const Vehicle& v, float f) { if (has(kFuelMin)) vh::invoke<void>(kFuelMin, v, f); }
static struct Applied { Vehicle v; bool fuel = false, god = false, tyres = false, power = false; int top = 0; } g_a;
static void undoOpts() {  // devolve o carro que ficou para tras
    if (game::exists(g_a.v)) { if (g_a.fuel) fuelMin(g_a.v, 0.f); if (g_a.god) protect(g_a.v, false); if (g_a.god || g_a.tyres) VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(g_a.v, TRUE); if (g_a.power) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(g_a.v, 0.f); if (g_a.top) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(g_a.v, 0.f); }
    g_a = {};
}
static void tickOpts() {
    static double next = 0, again = 0; const double t = now(); const Vehicle v = myCar();
    if (g_a.v.valid() && v.valid() && g_a.v != v) undoOpts();
    if (!v.valid()) return;
    g_a.v = v;
    if (g_o.power) { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, kPow[g_o.power] - 1.f); g_a.power = true; } else if (g_a.power) { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 0.f); g_a.power = false; }
    if (g_a.top != kTop[g_o.top]) { VEHICLE::MODIFY_VEHICLE_TOP_SPEED(v, float(kTop[g_o.top])); g_a.top = kTop[g_o.top]; }
    if (t < next) return;
    next = t + 0.5; const bool re = t >= again; if (re) again = t + 5;
    if (g_o.fuel ? (!g_a.fuel || re) : g_a.fuel) { fuelMin(v, g_o.fuel ? 1.f : 0.f); g_a.fuel = g_o.fuel; }
    const bool ty = g_o.tyres || g_o.god; if (ty ? (!g_a.tyres || re) : g_a.tyres) { VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, !ty); g_a.tyres = ty; }
    if (g_o.god ? (!g_a.god || re) : g_a.god) { protect(v, g_o.god); g_a.god = g_o.god; }
    if (g_o.repair && damaged(v)) repair(v);
}

// ============================================================ chamar um carro na sua frente
// aviso no canto, desenhado pelo proprio GD Garage (o do ViceHook nao combinava com o menu)
struct Note { std::string msg, cap; double at = -1; };  // cap: tecla mostrada antes do texto; at < 0: ainda nao apareceu
static Note g_note;
static void toast(const std::string& s, const std::string& cap = "") { g_note = {s, cap, -1}; if (cap.empty() && !g_note.msg.empty() && g_note.msg[0] >= 'a' && g_note.msg[0] <= 'z') g_note.msg[0] = char(g_note.msg[0] - 32); util::log("%s", s.c_str()); }
static Vehicle g_last; static bool g_lastAny = false; static std::vector<Vehicle> g_copies;  // tudo o que o menu criou nesta sessao
static void pause(int frames) { while (frames--) { tickOpts(); scriptWait(0); } }
struct Dim { Vector3 a{-1.1f, -2.6f, -1.f, 0}, b{1.1f, 2.6f, .6f, 0}; float len() const { return b.y - a.y; } float wid() const { return b.x - a.x; } float hgt() const { return b.z - a.z; } };
static Dim dims(uint64_t key) {
    Dim d; constexpr uint64_t kDim = 0x2FAB58182347222Aull; if (!has(kDim)) return d; alignas(16) float a[8] = {}, b[8] = {}; vh::invoke<void>(kDim, key, reinterpret_cast<Any>(a), reinterpret_cast<Any>(b));
    const float w = b[0] - a[0], l = b[1] - a[1], h = b[2] - a[2]; if (std::isfinite(w + l + h) && w > .15f && w < 130 && l > .3f && l < 130 && h > .2f && h < 60) { d.a = {a[0], a[1], a[2], 0}; d.b = {b[0], b[1], b[2], 0}; } return d;
}
static bool loadModel(uint64_t key) {
    constexpr uint64_t kReq = 0x9DB903CF05D701C5ull, kLoaded = 0x622A2E49ED7C4747ull; auto on = [&] { return (vh::invoke<uint64_t>(kLoaded, key) & 0xFF) != 0; };
    for (double t0 = now(); !on() && now() - t0 < 8;) { vh::invoke<void>(kReq, key, FALSE); pause(2); } return on();
}
static void freeModel(uint64_t key) { vh::invoke<void>(0xD742B065B5269106ull, key); }
static bool makeCar(const std::string& name, uint64_t key, Vector3 at, float head, Vehicle* v) {
    std::string why; bool ok = vspawn::vehicle(key, at, head, v, &why);
    if (!ok && !vspawn::lastTimedOut()) { util::log("chamar %s: %s; tentando pelo ViceHook", name.c_str(), why.c_str()); ok = spawnVehicle(key, at, head, v) && v->valid(); }
    return ok && game::exists(*v);
}
// as pecas: poe as que faltam (cada uma troca a do proprio encaixe) e tira as que o carro de fabrica trouxe a mais
static void dress(const std::string& name, const Vehicle& v, const std::vector<uint32_t>& parts) {
    std::vector<uint32_t> cur(1024); auto read = [&] { int n = getVehicleParts(v, cur.data(), 1024); return std::set<uint32_t>(cur.begin(), cur.begin() + std::clamp(n, 0, 1024)); };
    int put = 0, off = 0; auto have = read(); if (have.empty()) return;
    for (uint32_t w : parts) if (!have.count(w)) { if (addVehiclePart(v, w)) ++put; if (put % 24 == 23) pause(1); }
    pause(4); have = read(); const std::set<uint32_t> want(parts.begin(), parts.end()); size_t match = 0; for (uint32_t w : have) match += want.count(w);
    if (want.size() >= 60 && match * 10 >= want.size() * 7) for (uint32_t w : have) if (!want.count(w) && removeVehiclePart(v, w)) ++off;
    pause(2); util::log("%s: %d pecas postas, %d tiradas, %zu de %zu conferem", name.c_str(), put, off, match, want.size());
}
static float floorAt(Vector3 at, float z0) { alignas(16) float g[4] = {}, n[4] = {}; Vector3 q = at; q.z = z0 + 3.f; return MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(q, reinterpret_cast<Any>(g), reinterpret_cast<Any>(n)) && std::isfinite(g[0]) && std::fabs(g[0] - z0) < 6 ? g[0] : z0 - 1.f; }
static void callCar(const std::string& name, const std::string& model, const std::vector<uint32_t>& parts, const std::string& plate, bool mine = false) {
    const uint64_t key = modelKey(model); const Ped p = me(); if (model.empty() || !game::exists(p)) return toast("n\u00E3o deu para chamar " + name);
    if (!loadModel(key)) return toast(name + " n\u00E3o carregou no jogo");
    const Dim d = dims(key); const float hl = std::max(std::fabs(d.a.y), std::fabs(d.b.y));
    const Vehicle in = myCar(); const Entity from = in.valid() ? Entity(in) : Entity(p);
    if (g_o.one && g_lastAny && game::exists(g_last) && g_last != in) { game::deleteEntity(g_last); pause(2); }
    Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(from, Vector3{0, (in.valid() ? 5.f : 2.5f) + hl, 0, 0}); at.z = floorAt(at, ENTITY::GET_ENTITY_COORDS(from, FALSE).z) - d.a.z + 0.25f;
    Vehicle v; const bool ok = makeCar(name, key, at, ENTITY::GET_ENTITY_HEADING(from) + (in.valid() ? 0.f : 1.5708f), &v); freeModel(key);
    if (!ok) return toast("o jogo n\u00E3o deixou chamar " + name + " aqui. Tente num lugar mais aberto");
    g_last = v; g_lastAny = true; g_copies.push_back(v);
    if (!plate.empty()) { std::string s = plate; s.resize(8, ' '); vehiclePlateSet(v, s.c_str()); }
    for (uint64_t n : {0xE0EF4FFB6A7C23C7ull, 0xEF7185CF3B34C7C6ull}) if (has(n)) vh::invoke<void>(n, v, FALSE);  // sem precisar de chave
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1); pause(5); dress(name, v, parts);
    repair(v); if (game::exists(v)) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);
    if (g_o.inside) PED::SET_PED_INTO_VEHICLE(me(), v, -1);
    toast(mine ? "C\u00F3pia do " + name + " criada" : name + " chegou");
}

// ============================================================ tela
namespace ui {
float asp = 16.f / 9.f;
const uint32_t kPink = 0xFF4D9DFF, kViolet = 0x9B5CFFFF, kSun = 0xFFB066FF, kText = 0xFFFFFFFF, kDim = 0xC9BFDDFF, kLow = 0x8F84A8FF, kCard = 0x2A1E3FFF;
enum { Bold = 2, Semi = 3, Light = 4 };
void txt(const std::string& s, float x, float y, float size, uint32_t c, int font = Semi, int al = 0) { drawTextFont(s.c_str(), x, y, size, c, al, font); }
// texto com o MEIO das letras em cy. A Bahnschrift do jogo desenha as maiusculas com o meio a 0,622 do tamanho (medido num print do jogo)
void mid(const std::string& s, float x, float cy, float size, uint32_t c, int font = Semi, int al = 0) { txt(s, x, cy - 0.622f * size, size, c, font, al); }
float tw(const std::string& s, float size, int font = Semi) {  // medir texto e caro: cada medida e feita uma vez so
    static std::map<std::string, float> memo; static float at = 0; if (at != asp || memo.size() > 3000) { memo.clear(); at = asp; }
    std::string k = std::to_string(font) + "|" + std::to_string(int(size * 100000)) + "|" + s; auto f = memo.find(k); if (f != memo.end()) return f->second; const float w = getTextWidthFont(s.c_str(), size, font); if (w > 0) memo[k] = w; return w;
}
std::string cut(std::string s, float w, float size, int font = Semi) {
    if (tw(s, size, font) <= w) return s;
    while (!s.empty()) { do s.pop_back(); while (!s.empty() && (uint8_t(s.back()) & 0xC0) == 0x80); if (!s.empty() && uint8_t(s.back()) >= 0xC0) s.pop_back(); if (tw(s + "\u2026", size, font) <= w) break; }
    return s + "\u2026";
}
void box(float x, float y, float w, float h, uint32_t a, uint32_t b, bool across = false, float r = 0.012f, float line = 0) { drawGradient(x, y, w, h, a, b, across, r, line); }
void box(float x, float y, float w, float h, uint32_t a, float r = 0.012f) { box(x, y, w, h, a, a, false, r); }
void hot(float x, float y, float w, float h, float r = 0.012f) { box(x, y, w, h, kPink, kViolet, true, r); }
std::map<std::string, int> tex;
int photo(const std::string& m) {  // m: "opcao/modelo"; a foto do estudio primeiro, senao a antiga do modelo
    if (m.empty()) return -1;
    auto f = tex.find(m); if (f != tex.end()) return f->second;
    const size_t k = m.find('/'); std::wstring p = g_new + gd::wide(m.substr(0, k)) + L".jpg"; if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) p = g_photos + gd::wide(m.substr(k + 1)) + L".bmp";
    int id = GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES ? -1 : createTexture(gd::utf8(p).c_str()); return tex[m] = id;
}
void forget(const std::string& id) { for (auto i = tex.begin(); i != tex.end();) if (i->first.compare(0, id.size() + 1, id + "/") == 0) { if (i->second >= 0) releaseTexture(i->second); i = tex.erase(i); } else ++i; }
std::string of(const gd::Car& c) { return c.id + "/" + c.model; }
std::string ofModel(uint32_t h, const std::string& m) { return m.empty() ? "" : "m" + gd::hex8(h) + "/" + m; }
std::string ofName(const std::string& m) { if (g_data) for (auto& q : g_data->cat.models) if (q.second.first == m) return ofModel(q.first, m); return "/" + m; }
std::string ofPend(const std::string& car, const std::string& m) { return car + "/" + m; }
void pic(const std::string& m, float x, float y, float w) {  // 16:9
    const float h = w * asp * 9 / 16; const int t = photo(m);
    if (t >= 0) drawImage(t, x, y, w, h, 1.f); else { box(x, y, w, h, 0x3A2A55FFu, 0x1E1530FFu, false, 0.010f); mid("sem foto", x + w / 2, y + h / 2, 0.018f, kLow, Semi, 1); }
}
struct Hit { float x, y, w, h; std::function<void(bool)> f; };  // f(true) = clique
std::vector<Hit> hits; void hit(float x, float y, float w, float h, std::function<void(bool)> f) { hits.push_back({x, y, w, h, std::move(f)}); }
}

// ============================================================ estudio de fotos
static const wchar_t* const kShot = L"captura.png"; constexpr float kPart = 0.62f;  // so o meio da tela: o mapa e os avisos ficam de fora
static std::map<std::string, bool> g_shot;  // guardado, para nao perguntar ao disco a cada quadro
static bool shotDone(const std::string& id) { auto f = g_shot.find(id); if (f != g_shot.end()) return f->second; return g_shot[id] = GetFileAttributesW((g_new + gd::wide(id) + L".jpg").c_str()) != INVALID_FILE_ATTRIBUTES; }
static std::vector<DWORD> g_keys;
struct Studio {
    bool airport = false; Vehicle star; Vector3 mine{}; double sweepAt = 0; std::vector<Entity> hidden;
    // aeroporto: some com carros, avioes e gente em volta. O que e da historia (ou seu) nao e apagado, so fica invisivel ate o fim
    void sweep() {
        if (!airport || now() < sweepAt) return; sweepAt = now() + 0.35; static Entity buf[1200]; int budget = 24;
        for (int kind : {VH_WORLD_VEHICLES, VH_WORLD_PEDS}) { const int n = std::min(worldGetAll(kind, buf, 1200), 1200); for (int i = 0; i < n && budget > 0; ++i) {
            Entity e = buf[i]; if (!game::exists(e) || e == star || e == me()) continue; const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE); if (std::hypot(q.x - mine.x, q.y - mine.y) > 420) continue;
            if (std::find(hidden.begin(), hidden.end(), e) != hidden.end()) continue;
            const bool keep = ENTITY::IS_ENTITY_A_MISSION_ENTITY(e) || (kind == VH_WORLD_PEDS && (PED::IS_PED_A_PLAYER(e) || (has(0xE14D40F7F7B2B95Dull) && vh::invoke<int>(0xE14D40F7F7B2B95Dull, e) != 0))); --budget;
            if (keep) { if (ENTITY::IS_ENTITY_VISIBLE(e)) { ENTITY::SET_ENTITY_VISIBLE(e, FALSE); hidden.push_back(e); } } else game::deleteEntity(e);
        } }
    }
    void unhide() { for (auto& e : hidden) if (game::exists(e)) ENTITY::SET_ENTITY_VISIBLE(e, TRUE); hidden.clear(); }
    std::string line; bool quiet = false, stop = false; int cam = -1; bool deg = false, sure = false; Vector3 cp{}, mid{}; float yaw = 0, pitch = 0; static constexpr float fov = 40.f;
    void hold() {  // tudo parado: sem transito, sem gente, sem camera do jogo
        blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE);
        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f); VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f); VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f); PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f); PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f); if (has(0x1DF591DA54F2AAC0ull)) vh::invoke<void>(0x1DF591DA54F2AAC0ull, 0.f); sweep();
        for (DWORD k : g_keys) if (k == VK_BACK || k == VK_ESCAPE || k == VK_GAMEPAD_B || int(k) == g_key) stop = true; g_keys.clear();
        if (!quiet) { ui::box(0.33f, 0.915f, 0.34f, 0.048f, 0x140D20E8, 0.012f); ui::mid(line, 0.5f, 0.939f, 0.0205f, ui::kText, ui::Semi, 1); }
        scriptWait(0);
    }
    void wait(double s) { for (const double t = now() + s; now() < t && !stop;) hold(); }
    void aim() { CAM::SET_CAM_COORD(cam, cp, FALSE); const float k = deg ? 57.2957795f : 1.f; CAM::SET_CAM_ROT(cam, Vector3{pitch * k, 0, yaw * k, 0}, 2, FALSE); CAM::SET_CAM_FOV(cam, fov); }
    bool there() { const Vector3 c = CAM::GET_FINAL_RENDERED_CAM_COORD(); return std::fabs(c.x - cp.x) + std::fabs(c.y - cp.y) + std::fabs(c.z - cp.z) < 0.6f; }
    bool centred() { alignas(16) float x[4] = {}, y[4] = {}; return GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(mid, reinterpret_cast<Any>(x), reinterpret_cast<Any>(y)) && std::fabs(x[0] - .5f) < .06f && std::fabs(y[0] - .5f) < .06f; }
    void drop() { if (cam >= 0) { CAM::SET_CAM_ACTIVE(cam, FALSE); CAM::DESTROY_CAM(cam, FALSE); cam = -1; } CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0); }
    // liga a nossa camera e so aceita se a imagem na tela for mesmo a dela, com o carro no meio
    bool look() {
        if (sure) { aim(); return true; }
        for (const char* n : {"DEFAULT_SCRIPTED_CAMERA", "DEFAULT_SCRIPTED_FLY_CAMERA"}) {
            cam = CAM::CREATE_CAMERA(gd::joaat(n), FALSE); if (cam < 0) continue;
            CAM::SET_CAM_ACTIVE(cam, TRUE); aim(); CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0); wait(0.7);
            if (there()) for (int u = 0; u < 2; ++u) { deg = u; aim(); wait(0.35); if (centred()) { sure = true; util::log("estudio: camera %s, angulos em %s", n, deg ? "graus" : "radianos"); return true; } }
            util::log("estudio: a camera %s nao serviu (na tela: %d)", n, there()); drop(); if (stop) return false;
        }
        return false;
    }
    bool snap(const std::string& id) {
        const std::wstring out = g_new + gd::wide(id) + L".jpg", png = g_new + kShot; static bool direct = true; quiet = true; wait(0.12); bool ok = false;
        if (direct && !stop) {
            const int q = captureScreen(gd::utf8(png).c_str(), FALSE); int st = q > 0 ? 0 : -1; for (const double t = now() + 6; q > 0 && !st && now() < t;) { hold(); st = captureScreenState(q); }
            ok = st == 1 && foto::fromPng(png, kPart, out); DeleteFileW(png.c_str()); if (st != 1) { direct = false; util::log("estudio: captura direta indisponivel, usando a tela"); }
        }
        if (!ok && !stop) ok = foto::fromScreen(kPart, out);
        quiet = false; return ok;
    }
};
// sol durante as fotos; na saida o jogo volta para o clima e a hora de antes (como o Kerosene devolve o clima)
struct Sky {
    static constexpr uint64_t kSet = 0x01F6A4A5A6E8B0E5ull, kIce = 0x247EEB5028B53208ull, kKept = 0x0A2C87B322A9F541ull; uint32_t was = 0; int h = 12, m = 0;
    static uint32_t kept() { alignas(16) uint32_t a[4] = {}, b[4] = {}; if (has(kKept)) vh::invoke<void>(kKept, a, b); return a[0]; }
    static void ice(bool on) { if (has(kIce)) vh::invoke<void>(kIce, on ? 1 : 0); }
    void sunny() {
        h = CLOCK::GET_CLOCK_HOURS(); m = CLOCK::GET_CLOCK_MINUTES(); was = MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME(); CLOCK::SET_CLOCK_TIME(11, 0, 0, FALSE); CLOCK::PAUSE_CLOCK(TRUE, FALSE); if (!has(kSet)) return;
        ice(false); const uint32_t before = was; uint32_t got = 0; for (const char* n : {"am_sunny_su", "am_sunny", "sunny", "am_sunny_sp", "am_sunny_au", "am_sunny_w", "am_clear"}) { vh::invoke<void>(kSet, gd::joaat(n), 1, 1, 0, 0.0f, 2, 0); got = MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME(); if (got == gd::joaat(n) || got != before) { util::log("estudio: clima %s", n); break; } }
        ice(true);
    }
    void back() {
        ice(false); if (has(kSet)) { MISC::CLEAR_OVERRIDE_WEATHER(); MISC::CLEAR_WEATHER_TYPE_PERSIST(); if (was) vh::invoke<void>(kSet, was, 1, 0, 0, 0.0f, 2, 0); if (kept()) { MISC::SET_RANDOM_WEATHER_TYPE(FALSE, FALSE); if (const uint32_t n = MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME()) vh::invoke<void>(kSet, n, 1, 0, 0, 0.0f, 0, 0); } }
        CLOCK::SET_CLOCK_TIME(h, m, 0, FALSE); CLOCK::PAUSE_CLOCK(FALSE, FALSE); util::log("estudio: clima devolvido (era %08X, agora %08X, preso %08X), hora %02d:%02d", was, MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME(), kept(), h, m);
    }
};
static void police(const Ped& p, bool off) {  // sem policia so durante as fotos
    if (off) { if (has(0xC6E004E4798B2EC7ull)) vh::invoke<void>(0xC6E004E4798B2EC7ull, p, TRUE); PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p); PLAYER::SET_POLICE_IGNORE_PLAYER(p, TRUE); PLAYER::SET_EVERYONE_IGNORE_PLAYER(p, TRUE); }
    else { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p); PLAYER::SET_POLICE_IGNORE_PLAYER(p, FALSE); PLAYER::SET_EVERYONE_IGNORE_PLAYER(p, FALSE); if (has(0xC6E004E4798B2EC7ull)) vh::invoke<void>(0xC6E004E4798B2EC7ull, p, FALSE); }
}
static void put(const Ped& p, Vector3 at) { ENTITY::SET_ENTITY_COORDS(p, at, FALSE, FALSE, FALSE, FALSE, -1.0f); }
static bool topAt(float x, float y, float from, float* z) { alignas(16) float g[4] = {}, n[4] = {}; if (!MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(Vector3{x, y, from, 0}, reinterpret_cast<Any>(g), reinterpret_cast<Any>(n)) || !std::isfinite(g[0])) return false; *z = g[0]; return true; }
// segura voce em cima do ponto ate o chao carregar
static bool land(Studio& s, const Ped& p, float x, float y, float* z) {
    const double t0 = now(); double since = 0; float g = 0; bool have = false;
    while (now() - t0 < 18 && !s.stop) {
        put(p, Vector3{x, y, have ? g + 1.f : 45.f, 0}); STREAMING::REQUEST_COLLISION_AT_COORD(Vector3{x, y, have ? g : 10.f, 0}); float q = 0;
        if (topAt(x, y, 90.f, &q)) { if (!have || std::fabs(q - g) > 0.3f) { have = true; g = q; since = now(); } if (now() - since > 1.2 && (ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(p) || now() - since > 3)) { *z = g; return true; } } else have = false;
        s.hold();
    }
    return false;
}
// ate onde o chao e liso nessa direcao (predio, aviao parado ou grama alta em degrau corta)
static float openTo(float x, float y, float z, float a, float most) { float last = z; for (float t = 6; t <= most; t += 6) { float q = 0; if (!topAt(x - std::sin(a) * t, y + std::cos(a) * t, z + 70, &q) || std::fabs(q - last) > 0.7f || std::fabs(q - z) > 4) return t - 6; last = q; } return most; }
static bool toRunway(Studio& s, const Ped& p) {
    constexpr float bx = -2860.3f, by = -273.3f;  // pista do Vice City International Airport (mapa do gtadb.org)
    struct Best { float x = 0, y = 0, z = 0, a = 0, score = -1; } best; const float tries[][2] = {{0, 0}, {0, -150}, {0, 150}, {-150, 0}, {150, 0}, {0, -320}, {-300, 0}}; int looked = 0;
    for (auto& t : tries) {
        s.line = looked ? "Procurando o trecho mais aberto da pista\u2026" : "Indo para a pista do aeroporto\u2026"; const float x = bx + t[0], y = by + t[1]; float z = 0; s.mine = Vector3{x, y, 0, 0}; if (!land(s, p, x, y, &z)) { if (s.stop) return false; continue; } ++looked; if (z < 0.5f) continue;
        for (int i = 0; i < 24; ++i) { const float a = float(i) * 0.2617994f, front = openTo(x, y, z, a, 90), cam = openTo(x, y, z, a + 3.14159265f + 0.70f, 130), sc = front + cam; if (sc > best.score) best = {x, y, z, a, sc}; if (i % 6 == 5) s.hold(); }
        util::log("estudio: pista %.0f, %.0f, chao %.1f, espaco livre %.0f m", x, y, z, best.score); if (best.score >= 200) break;
    }
    if (best.score < 60) return false;
    float z = 0; if (!land(s, p, best.x, best.y, &z)) return false; put(p, Vector3{best.x, best.y, z + 1.f, 0}); ENTITY::SET_ENTITY_HEADING(p, best.a); s.mine = Vector3{best.x, best.y, z, 0}; s.sweepAt = 0; s.line = "Esvaziando a pista\u2026"; s.wait(4); return !s.stop;
}
// tudo o que precisa ser devolvido. Serve para o fim normal e para o Insert no meio das fotos
struct Back {
    bool on = false; Ped p; Vector3 at{}; float head = 0; Studio* s = nullptr; Sky sky;
    void begin(Studio& st, const Ped& me_) { p = me_; at = ENTITY::GET_ENTITY_COORDS(p, FALSE); head = ENTITY::GET_ENTITY_HEADING(p); s = &st; on = true; sky.sunny(); police(p, true); ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); ENTITY::SET_ENTITY_VISIBLE(p, FALSE); ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE); }
    void end(bool calm) {
        if (!on) return; on = false; s->drop(); STREAMING::CLEAR_FOCUS(); if (game::exists(s->star)) game::deleteEntity(s->star); s->unhide();
        if (s->airport) {
            s->airport = false; put(p, at); ENTITY::SET_ENTITY_HEADING(p, head);
            if (calm) { s->stop = false; s->line = "Voltando para onde voc\u00EA estava\u2026"; const double t = now(); while (now() - t < 1.5 || (now() - t < 12 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(p))) { put(p, at); STREAMING::REQUEST_COLLISION_AT_COORD(at); s->hold(); } ENTITY::SET_ENTITY_HEADING(p, head); }
        }
        sky.back(); ENTITY::SET_ENTITY_VISIBLE(p, TRUE); ENTITY::FREEZE_ENTITY_POSITION(p, FALSE);
        if (calm) { const double t = now(); while (now() - t < 1.5) { if (ENTITY::GET_ENTITY_COORDS(p, FALSE).z < at.z - 3) { put(p, at); STREAMING::REQUEST_COLLISION_AT_COORD(at); } scriptWait(0); } }  // se o chao demorou, volta para cima dele
        ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE); police(p, false);
    }
} g_back;
// Se o jogo cair no meio de uma foto, o veiculo fica anotado. 1a queda: ele vai para o fim da fila. 2a: sem as pecas (so modelo comum). 3a: e pulado
static std::map<std::string, int> g_falls;
static void readFalls() {
    g_falls.clear(); try { for (auto& l : gd::split(gd::readFile(g_dir + L"quedas.txt"), '\n')) { auto f = gd::split(l, '|'); if (f.size() >= 2) g_falls[f[0]] = atoi(f[1].c_str()); } } catch (const std::exception&) {}
    std::string id; try { id = gd::readFile(g_dir + L"em-andamento.txt"); } catch (const std::exception&) { return; }
    DeleteFileW((g_dir + L"em-andamento.txt").c_str()); if (id.empty()) return; const int n = ++g_falls[id]; std::string t; for (auto& f : g_falls) t += f.first + "|" + std::to_string(f.second) + "|\n"; try { gd::writeFile(g_dir + L"quedas.txt", t); } catch (const std::exception&) {}
    util::log("estudio: o jogo fechou durante a foto de %s (%d vez)", id.c_str(), n);
}
static void mark(const std::string& id) { HANDLE h = CreateFileW((g_dir + L"em-andamento.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { DWORD n = 0; WriteFile(h, id.data(), DWORD(id.size()), &n, nullptr); CloseHandle(h); } }
static void studio(std::vector<gd::Car> todo, bool airport) {
    { std::vector<gd::Car> ok, late; for (auto& c : todo) { auto f = g_falls.find(c.id); const int n = f == g_falls.end() ? 0 : f->second; if (!n || todo.size() == 1) ok.push_back(c); else if (n == 1 ) late.push_back(c); } ok.insert(ok.end(), late.begin(), late.end()); todo.swap(ok); }
    const Ped p = me(); if (!game::exists(p)) return; if (myCar().valid()) return toast("saia do carro antes de tirar as fotos");
    if (todo.empty()) return toast("todas as fotos j\u00E1 foram tiradas");
    if (g_lastAny && game::exists(g_last)) game::deleteEntity(g_last);
    Studio s; s.airport = airport; g_back.begin(s, p); std::string fail;
    if (airport && !toRunway(s, p)) { const bool st = s.stop; g_back.end(true); g_keys.clear(); return toast(st ? "fotos canceladas" : "n\u00E3o achei um trecho livre na pista. Tente em Onde eu estou"); }
    const Vector3 my = ENTITY::GET_ENTITY_COORDS(p, FALSE); const float face = ENTITY::GET_ENTITY_HEADING(p), fx = -std::sin(face), fy = std::cos(face), ground = floorAt(my, my.z);
    int done = 0, bad = 0, row = 0; bool noCam = false; const double t0 = now(); util::log("estudio: %zu fotos", todo.size());
    for (size_t i = 0; i < todo.size() && !s.stop && !noCam; ++i) {
        const gd::Car& c = todo[i]; std::string left; if (i >= 5) { const int m = int((now() - t0) / double(i) * double(todo.size() - i) / 60 + .99); left = "  \u2022  falta uns " + std::to_string(m) + " min"; }
        s.line = "Foto " + std::to_string(i + 1) + " de " + std::to_string(todo.size()) + left + "  \u2022  Backspace para parar"; s.hold();
        bool ok = false; Vehicle v; const uint64_t key = modelKey(c.model); const auto fall = g_falls.find(c.id); const bool bare = fall != g_falls.end() && fall->second >= 2; mark(c.id); util::log("estudio: %zu de %zu: %s", i + 1, todo.size(), c.label.c_str()); if (i && i % 40 == 0) { s.line = "Respirando um pouco\u2026"; STREAMING::CLEAR_FOCUS(); s.wait(4); }
        try {
            if (loadModel(key)) {
                const Dim d = dims(key); const float rad = .5f * std::sqrt(d.len() * d.len() + d.wid() * d.wid() + d.hgt() * d.hgt()), ahead = rad + 3.f; Vector3 at{my.x + fx * ahead, my.y + fy * ahead, 0, 0}; at.z = floorAt(at, ground + 1.f) - d.a.z + 0.05f;
                if (makeCar(c.label, key, at, face + 3.14159265f, &v)) {
                    s.star = v;
                    const bool two = c.cat == 9 || c.cat == 10; if (two) ENTITY::FREEZE_ENTITY_POSITION(v, TRUE); else VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);  // moto nao pode cair
                    s.hold(); s.hold(); util::log("estudio: %s criado", c.label.c_str()); if (!bare) dress(c.label, v, gd::words(c.raw)); VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f); s.wait(0.2); ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
                    // o carro inteiro cabe na foto, seja qual for o tamanho: a distancia sai dos 8 cantos da caixa dele
                    const Vector3 o = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float h = ENTITY::GET_ENTITY_HEADING(v), ch = std::cos(h), sh = std::sin(h); auto world = [&](float x, float y, float z) { return Vector3{o.x + x * ch - y * sh, o.y + x * sh + y * ch, o.z + z, 0}; };
                    s.mid = world((d.a.x + d.b.x) / 2, (d.a.y + d.b.y) / 2, (d.a.z + d.b.z) / 2); const float a = h + 0.70f, el = 0.21f, dx = -std::sin(a) * std::cos(el), dy = std::cos(a) * std::cos(el), dz = std::sin(el);
                    s.yaw = std::atan2(dx, -dy); s.pitch = -el; const Vector3 f{-dx, -dy, -dz, 0}, r{std::cos(s.yaw), std::sin(s.yaw), 0, 0}, u{r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x, 0};
                    const float tv = std::tan(Studio::fov * .5f * 0.0174532925f) * kPart * 0.90f, th = tv * 16.f / 9.f; float dist = std::max(1.5f, rad / tv); Vector3 aimAt = s.mid;
                    for (int it = 0; it < 14; ++it) {  // projeta os 8 cantos, centraliza e chega o mais perto que cabe
                        s.cp = {aimAt.x + dx * dist, aimAt.y + dy * dist, aimAt.z + dz * dist, 0}; float x0 = 9, x1 = -9, y0 = 9, y1 = -9; bool behind = false;
                        for (int q = 0; q < 8; ++q) { const Vector3 w = world(q & 1 ? d.b.x : d.a.x, q & 2 ? d.b.y : d.a.y, q & 4 ? d.b.z : d.a.z); const float ex = w.x - s.cp.x, ey = w.y - s.cp.y, ez = w.z - s.cp.z, F = ex * f.x + ey * f.y + ez * f.z; if (F < 0.2f) { behind = true; break; } const float X = (ex * r.x + ey * r.y) / F, Y = (ex * u.x + ey * u.y + ez * u.z) / F; x0 = std::min(x0, X); x1 = std::max(x1, X); y0 = std::min(y0, Y); y1 = std::max(y1, Y); }
                        if (behind) { dist *= 1.5f; continue; } const float ox = (x0 + x1) / 2 * dist, oy = (y0 + y1) / 2 * dist; aimAt = {aimAt.x + r.x * ox + u.x * oy, aimAt.y + r.y * ox + u.y * oy, aimAt.z + u.z * oy, 0}; dist = std::max(1.0f, dist * std::max((x1 - x0) / 2 / th, (y1 - y0) / 2 / tv));
                    }
                    s.cp = {aimAt.x + dx * dist, aimAt.y + dy * dist, aimAt.z + dz * dist, 0}; s.mid = aimAt; const float low = floorAt(s.cp, ground + 1.f) + 0.35f; if (s.cp.z < low) { s.cp.z = low; s.pitch = std::atan2(s.mid.z - s.cp.z, std::hypot(s.mid.x - s.cp.x, s.mid.y - s.cp.y)); }
                    STREAMING::SET_FOCUS_POS_AND_VEL(s.mid, Vector3{});
                    if (!s.look()) noCam = !s.stop; else { s.wait(i ? 1.2 : 3.0); for (int k = 0; k < 4 && !s.there() && !s.stop; ++k) { s.aim(); s.wait(0.3); } if (s.there() && !s.stop) ok = s.snap(c.id); else if (!s.stop) util::log("estudio: %s: a camera saiu do lugar, foto descartada", c.label.c_str()); }
                } else util::log("estudio: o jogo nao criou %s", c.label.c_str());
                freeModel(key);
            } else util::log("estudio: %s nao carregou", c.label.c_str());
        } catch (const std::exception& e) { util::log("estudio: %s: %s", c.label.c_str(), e.what()); }
        const bool air = c.cat >= 12 && c.cat <= 14; auto beat = [&](double t) { const bool st = s.stop; s.stop = false; s.wait(t); s.stop = s.stop || st; };  // militares, avioes e helicopteros: o jogo caiu trocando um pelo outro rapido demais
        if (game::exists(v)) { ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); if (air) { VEHICLE::SET_VEHICLE_ENGINE_ON(v, FALSE, TRUE, FALSE); beat(0.3); } util::log("estudio: tirando %s", c.label.c_str()); game::deleteEntity(v); beat(air ? 1.0 : 0.1); } s.star = Vehicle{};
        if (ok) { ++done; row = 0; g_shot[c.id] = true; ui::forget(c.id); } else if (!s.stop) { ++bad; if (++row >= 12) break; }  // 12 seguidas falhando: algo esta errado, melhor parar
    }
    DeleteFileW((g_dir + L"em-andamento.txt").c_str()); const bool halt = s.stop; g_back.end(true); s.stop = halt;
    g_keys.clear(); if (noCam) return toast("a c\u00E2mera fixa n\u00E3o ligou, ent\u00E3o n\u00E3o tirei nenhuma foto. Me avise que eu vejo o registro");
    toast(std::to_string(done) + (done == 1 ? " foto nova" : " fotos novas") + (bad ? ", " + std::to_string(bad) + " n\u00E3o deram certo" : "") + (s.stop || row >= 12 ? ". Parei no meio: \u00E9 s\u00F3 mandar tirar as que faltam para continuar" : ". Terminei"));
}

enum Tab { TMine, TCall, TCat, TOpt, TPend, TCount };
static void drawNote(); static void screenShape();
// ============================================================ levar o carro ate a porta da garagem
// Quem guarda e o proprio jogo: aqui o carro (com voce dentro) so e posto na rua em frente, virado para a garagem. Nada do save e tocado.
static Vehicle g_held; static Ped g_heldPed;  // congelados durante a viagem
static bool nodeNear(Vector3 at, Vector3* o) {
    if (!has(0x34DBCCABDC3002B3ull)) return false; alignas(16) float p[8] = {}, h[4] = {};
    if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at, reinterpret_cast<Any>(p), reinterpret_cast<Any>(h), 1, 3.0f, FALSE) || !std::isfinite(p[0] + p[1] + p[2])) return false;
    *o = Vector3{p[0], p[1], p[2], 0}; return true;
}
static void putCar(const Vehicle& v, Vector3 at, float head) { ENTITY::SET_ENTITY_COORDS(v, at, FALSE, FALSE, FALSE, FALSE, -1.0f); ENTITY::SET_ENTITY_HEADING(v, head); STREAMING::REQUEST_COLLISION_AT_COORD(at); }
static bool groundBy(float x, float y, float z, float* o) { float g = 0; if (!topAt(x, y, z + 3.f, &g) || std::fabs(g - z) > 4.f) return false; *o = g; return true; }
// durante a viagem a tela fica coberta: o mapa carregando em volta e o carro parado no ar nao aparecem
static std::string g_going; static void cover() { using namespace ui; screenShape(); drawRect(0, 0, 1, 1, 0x0A0614FF); drawGradient(0, 0, 1, 1, 0x2A0F3AFF, 0x07040FFF, 0, 0, 0); const float gw = tw("GD ", 0.062f, Bold), w = gw + tw("GARAGE", 0.062f, Bold); mid("GD", 0.5f - w / 2, 0.47f, 0.062f, kPink, Bold); mid("GARAGE", 0.5f - w / 2 + gw, 0.47f, 0.062f, kText, Bold); mid(g_going, 0.5f, 0.535f, 0.024f, kDim, Semi, 1); }
// parado no ar em cima do ponto ate o chao de perto da altura z existir
static bool holdCar(const Vehicle& v, float x, float y, float z, float up, float head, double least, double most, float* g) {
    const double t0 = now(); double since = 0; float last = 0;
    while (now() - t0 < most) {
        if (!game::exists(v) || myCar() != v) return false;
        putCar(v, Vector3{x, y, z + up, 0}, head); float q = 0;
        if (groundBy(x, y, z, &q)) { if (since == 0 || std::fabs(q - last) > 0.3f) { since = now(); last = q; } if (now() - t0 >= least && now() - since > 0.6 && (ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(v) || now() - since > 3)) { *g = q; return true; } } else since = 0;
        cover(); scriptWait(0);
    }
    return false;
}
static bool isCopy(const Vehicle& v) { for (auto& c : g_copies) if (c == v) return true; return false; }
static std::vector<Vehicle> cars() { static Entity e[2048]; std::vector<Vehicle> o; const int n = worldGetAll(VH_WORLD_VEHICLES, e, 2048); for (int i = 0; i < std::min(n, 2048); ++i) if (game::exists(e[i])) o.push_back(Vehicle(e[i])); return o; }
static bool someoneAt(const Vehicle& v, float x, float y, float z) { for (auto& c : cars()) if (c != v) { const Vector3 p = ENTITY::GET_ENTITY_COORDS(c, FALSE); if (std::hypot(p.x - x, p.y - y) < 4.6f && std::fabs(p.z - z) < 4) return true; } return false; }
static void dropCar(const Vehicle& v) { if (game::exists(v)) { ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); ENTITY::SET_ENTITY_VELOCITY(v, Vector3{0, 0, 0, 0}); } g_held = Vehicle{}; }
static void landCar(const Vehicle& v, float x, float y, float g, float h) {
    const Dim dm = dims(vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v)); const Vector3 at{x, y, g + std::clamp(-dm.a.z, 0.3f, 3.f) + 0.12f, 0};
    putCar(v, at, h); dropCar(v); VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);
    for (const double t0 = now(); now() - t0 < 1.5 && game::exists(v);) { if (ENTITY::GET_ENTITY_COORDS(v, FALSE).z < g - 4) { putCar(v, at, h); ENTITY::SET_ENTITY_VELOCITY(v, Vector3{0, 0, 0, 0}); } if (now() - t0 < 0.7) cover(); scriptWait(0); }
}
static void toGarage(const gd::Door& d, const std::string& take) {  // take: o carro que sai da vaga e vem para voce (vazio: vaga livre)
    const Vehicle v = myCar(); if (!v.valid()) return toast("Entre no carro que voc\u00EA quer guardar");
    const Vector3 home = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float hh = ENTITY::GET_ENTITY_HEADING(v);
    g_going = std::string("Indo para ") + d.name + "\u2026"; util::log("garagem %s: saindo", d.name); g_held = v; ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
    float x = d.px, y = d.py, g = 0; auto face = [&] { return std::atan2(-(d.x - x), d.y - y); };
    bool ok = holdCar(v, x, y, d.pz, 3.f, face(), 1.5, 20, &g);
    if (!ok && myCar() == v) { Vector3 n{}; const bool r = nodeNear(Vector3{d.px, d.py, d.pz, 0}, &n); util::log("garagem %s: sem chao no ponto; rua mais perto %d em %.0f, %.0f, %.0f", d.name, int(r), n.x, n.y, n.z); if (r && std::hypot(n.x - d.x, n.y - d.y) < 90) { x = n.x; y = n.y; ok = holdCar(v, x, y, n.z, 3.f, face(), 0.5, 8, &g); } }
    if (!game::exists(v)) { g_held = Vehicle{}; return; }
    if (!ok) {  // nao achou chao: volta para onde estava
        util::log("garagem %s: sem lugar para parar", d.name); const double t0 = now(); while (now() - t0 < 1 || (now() - t0 < 12 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(v))) { if (!game::exists(v)) break; putCar(v, home, hh); cover(); scriptWait(0); }
        dropCar(v); return toast(std::string("N\u00E3o achei onde parar em ") + d.name + ". Voc\u00EA voltou para onde estava");
    }
    for (const double t0 = now(); now() - t0 < 5 && someoneAt(v, x, y, g);) { putCar(v, Vector3{x, y, g + 4.f, 0}, face()); cover(); scriptWait(0); }  // espera o carro que esta passando
    landCar(v, x, y, g, face());
    util::log("garagem %s: parado em %.1f, %.1f, %.1f, a %.0f m da porta", d.name, x, y, g, std::hypot(x - d.x, y - d.y));
    toast(std::string("Chegou em ") + d.name + ". Entre com o carro na garagem: ele fica guardado" + (take.empty() ? "" : " e o " + take + " vem para a sua m\u00E3o"));
}

// ============================================================ chamar o carro de verdade (o que aparece no mapa)
static float likeness(const Vehicle& v, const std::vector<uint32_t>& want) {
    std::vector<uint32_t> cur(1024); const int n = std::clamp(getVehicleParts(v, cur.data(), 1024), 0, 1024); const std::set<uint32_t> a(cur.begin(), cur.begin() + n), b(want.begin(), want.end()); if (a.empty() || b.empty()) return 0; size_t k = 0; for (uint32_t w : b) k += a.count(w); return float(k) / float(std::max(a.size(), b.size()));
}
static Vehicle findReal(const gd::Stored& s, bool tell) {
    const uint64_t key = modelKey(s.modelName); Vehicle best; float top = 0; int same = 0;
    for (auto& v : cars()) { if (isCopy(v) || vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v) != key) continue; ++same; const float l = likeness(v, s.parts); if (l > top) { top = l; best = v; } }
    if (tell || top >= 0.8f) util::log("%s de verdade: %d do mesmo modelo por perto, o mais parecido %.0f%%", s.name.c_str(), same, top * 100); return top >= 0.8f ? best : Vehicle{};
}
static void callReal(const gd::Stored& s) {
    const Ped p = me(); if (!game::exists(p)) return; const Vehicle in = myCar(); Vehicle v = findReal(s, true);
    if (v.valid() && v == in) return toast("Voc\u00EA j\u00E1 est\u00E1 nele");
    if (v.valid() && VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1).valid() && game::exists(VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1))) return toast("Tem algu\u00E9m dirigindo o " + s.name + " agora");
    if (v.valid()) {  // o jogo ja tem ele carregado: vem direto para a sua frente
        const Dim d = dims(modelKey(s.modelName)); const Entity from = in.valid() ? Entity(in) : Entity(p); const float hl = std::max(std::fabs(d.a.y), std::fabs(d.b.y));
        Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(from, Vector3{0, (in.valid() ? 5.f : 2.5f) + hl, 0, 0}); at.z = floorAt(at, ENTITY::GET_ENTITY_COORDS(from, FALSE).z) - d.a.z + 0.25f;
        ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); putCar(v, at, ENTITY::GET_ENTITY_HEADING(from) + (in.valid() ? 0.f : 1.5708f)); ENTITY::SET_ENTITY_VELOCITY(v, Vector3{0, 0, 0, 0}); pause(3); VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);
        if (g_o.inside && !in.valid()) PED::SET_PED_INTO_VEHICLE(p, v, -1); return toast(s.name + " chegou");
    }
    if (!s.hasPos) return toast("O jogo n\u00E3o marcou onde est\u00E1 o " + s.name + ". Salve o jogo e tente de novo");
    if (in.valid()) return toast("O " + s.name + " est\u00E1 longe. Saia deste carro e chame de novo");
    // longe: voce vai ate onde ele ficou, entra nele e volta com ele. A tela fica coberta
    const Vector3 home = ENTITY::GET_ENTITY_COORDS(p, FALSE); const float hh = ENTITY::GET_ENTITY_HEADING(p); g_going = "Buscando o seu " + s.name + "\u2026"; g_heldPed = p; ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE);
    for (const double t0 = now(); now() - t0 < 18 && !v.valid();) { static double look = 0; put(p, Vector3{s.x, s.y, s.z + 12.f, 0}); STREAMING::REQUEST_COLLISION_AT_COORD(Vector3{s.x, s.y, s.z, 0}); if (now() - look > 0.5) { look = now(); v = findReal(s, false); } cover(); scriptWait(0); }
    if (v.valid()) {
        ENTITY::FREEZE_ENTITY_POSITION(p, FALSE); PED::SET_PED_INTO_VEHICLE(p, v, -1); for (const double t0 = now(); now() - t0 < 3 && myCar() != v;) { cover(); scriptWait(0); }
        if (myCar() == v) { float g = 0; g_held = v; ENTITY::FREEZE_ENTITY_POSITION(v, TRUE); const bool ok = holdCar(v, home.x, home.y, home.z - 1.f, 3.f, hh, 1.0, 15, &g); landCar(v, home.x, home.y, ok ? g : home.z - 1.f, hh); ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE); g_heldPed = Ped{}; util::log("%s de verdade: trazido de %.0f, %.0f", s.name.c_str(), s.x, s.y); return toast(s.name + " chegou, com voc\u00EA dentro"); }
        util::log("%s de verdade: achei, mas nao consegui entrar", s.name.c_str());
    }
    findReal(s, true); ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); for (const double t0 = now(); now() - t0 < 1.5 || (now() - t0 < 12 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(p));) { put(p, home); STREAMING::REQUEST_COLLISION_AT_COORD(home); cover(); scriptWait(0); }
    ENTITY::SET_ENTITY_HEADING(p, hh); ENTITY::FREEZE_ENTITY_POSITION(p, FALSE); ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE); g_heldPed = Ped{};
    toast("O " + s.name + " n\u00E3o estava onde o \u00FAltimo save marcou. Salve o jogo e tente de novo, ou aperte C para uma c\u00F3pia");
}

// ============================================================ performance no talo: so motor, cambio, turbo e nitro
static void maxPerf() {
    const Vehicle v = myCar(); if (!v.valid()) return toast("Entre num carro primeiro"); const uint64_t k = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); const gd::Perf* f = nullptr;
    if (g_data) for (auto& q : g_data->cat.models) if (modelKey(q.second.first) == k) for (auto& e : gd::kPerf) if (e.model == q.first) f = &e;
    if (!f) return toast("O jogo n\u00E3o tem pe\u00E7as de performance para este ve\u00EDculo");
    auto have = [&] { std::vector<uint32_t> c(1024); const int n = std::clamp(getVehicleParts(v, c.data(), 1024), 0, 1024); return std::set<uint32_t>(c.begin(), c.begin() + n); }; const auto before = have();
    // disco de freio: padrao, esportivo 1 e esportivo 2. So troca em quem ja usa um destes, para nao por disco de carro em moto ou caminhao
    constexpr uint32_t kDisc[3] = {0xabafccff, 0x615dd057, 0x752077dc}; const bool disc = before.count(kDisc[0]) || before.count(kDisc[1]) || before.count(kDisc[2]);
    const uint32_t want[5] = {f->engine, f->gearbox, f->turbo, f->boost, disc ? kDisc[2] : 0}; static const char* const n[5] = {"motor", "c\u00E2mbio", "turbo", "nitro", "freio esportivo"}; for (uint32_t w : want) if (w && !before.count(w)) { addVehiclePart(v, w); pause(2); }
    for (auto& q : gd::kPerfParts) if (want[q.kind] && q.word != want[q.kind] && before.count(q.word) && have().count(want[q.kind])) removeVehiclePart(v, q.word);  // o nivel antigo, se sobrou
    if (disc && have().count(kDisc[2])) for (int i = 0; i < 2; ++i) if (have().count(kDisc[i])) removeVehiclePart(v, kDisc[i]);
    pause(3); const auto after = have(); std::string ok, no; for (int i = 0; i < 5; ++i) if (want[i]) { std::string& t = after.count(want[i]) ? ok : no; t += (t.empty() ? "" : ", ") + std::string(n[i]); }
    size_t other = 0; for (uint32_t w : before) { bool perf = w == kDisc[0] || w == kDisc[1]; for (auto& q : gd::kPerfParts) perf = perf || q.word == w; other += !perf && !after.count(w); }
    util::log("performance: no maximo [%s], recusou [%s], outras pecas que sumiram %zu", ok.c_str(), no.c_str(), other);
    toast(ok.empty() ? "O jogo n\u00E3o aceitou as pe\u00E7as neste carro" : "No m\u00E1ximo: " + ok + (no.empty() ? "" : ". N\u00E3o aceitou: " + no));
}

static const char* const kTabs[] = {"MINHA GARAGEM", "CHAMAR MEU CARRO", "CAT\u00C1LOGO", "OP\u00C7\u00D5ES DO CARRO", "MUDAN\u00C7AS MARCADAS"};
static bool g_open = false, g_typing = false, g_inCats = true, g_confirm = false, g_yes = true; static int g_tab = 0, g_sel = 0, g_catSel = 0; static float g_scroll = 0; static double g_opened = 0;
static std::string g_find, g_status; static double g_statusAt = 0; static int64_t g_swap = 0;  // guid do carro que vai ser trocado (0: catalogo livre)
static std::function<void()> g_later;  // o que chama o jogo com espera roda fora do desenho
static std::vector<const gd::Car*> g_list; static std::string g_listFor = "?"; static const Data* g_listData = nullptr;
static void say(const std::string& s) { g_status = s; g_statusAt = now(); }
static std::string fold(const std::string& s) {  // minusculas e sem acento
    std::string o; for (size_t i = 0; i < s.size(); ++i) { uint8_t c = uint8_t(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) { uint8_t d = uint8_t(s[++i]) | 0x20; o += d >= 0xA0 && d <= 0xA5 ? 'a' : d == 0xA7 ? 'c' : d >= 0xA8 && d <= 0xAB ? 'e' : d >= 0xAC && d <= 0xAF ? 'i' : d == 0xB1 ? 'n' : d >= 0xB2 && d <= 0xB6 ? 'o' : d >= 0xB9 && d <= 0xBC ? 'u' : '?'; }
        else if (c < 0x80) { if (c == '\'' || c == '-') continue; o += char(tolower(c)); } }
    return o;
}
static const std::vector<const gd::Car*>& list() {
    const std::string k = g_find.empty() ? "c" + std::to_string(g_catSel) : "f" + g_find;
    if (g_listData != g_data.get() || k != g_listFor) {
        g_list.clear(); g_listFor = k; g_listData = g_data.get(); std::vector<std::string> ws; for (auto& w : gd::split(fold(g_find), ' ')) if (!w.empty()) ws.push_back(w);
        for (auto& c : g_data->cat.cars) {
            if (ws.empty()) { if (c.cat == g_catSel) g_list.push_back(&c); continue; }
            auto m = g_data->cat.models.find(c.hash); const std::string t = fold(c.label + " " + c.model + " " + (m == g_data->cat.models.end() ? "" : m->second.second)); bool all = true; for (auto& w : ws) all = all && t.find(w) != std::string::npos;
            if (all) g_list.push_back(&c);
        }
    }
    return g_list;
}
static const gd::Stored* stored(int64_t g) { if (g_data) for (auto& s : g_data->mine) if (s.guid == g) return &s; return nullptr; }
static const gd::Pending* pending(int64_t g) { for (auto& p : g_pend) if (p.guid == g) return &p; return nullptr; }
static void go(int tab) { g_tab = tab; g_sel = 0; g_scroll = 0; g_confirm = g_typing = false; g_inCats = true; if (tab != TCat) g_swap = 0; }
static void callStored(const gd::Stored& s) { gd::Stored c = s; if (const gd::Pending* p = pending(s.guid)) if (!p->plate.empty()) c.plate = p->plate; g_open = false; g_later = [c] { callCar(c.name, c.modelName, c.parts, c.plate, true); }; }

struct Row { const char* name; const char* help; int kind; void* p; };  // 0 liga/desliga, 1 potencia, 2 velocidade, 3 acao
static const Row kRows[] = {
    {"Colocar na garagem", "Voc\u00EA escolhe qual carro quer pegar. O menu leva voc\u00EA at\u00E9 a garagem dele: \u00E9 s\u00F3 entrar que este carro fica guardado e o outro vem para a sua m\u00E3o.", 3, (void*)10},
    {"Performance no talo", "Troca as pe\u00E7as do carro pelas melhores que o jogo tem para ele: motor, c\u00E2mbio, turbo, nitro e disco de freio esportivo. Pintura, rodas e lataria n\u00E3o mudam.", 3, (void*)11},
    {"Gasolina infinita", "O tanque fica sempre cheio.", 0, &g_o.fuel}, {"Carro blindado", "Batida, tiro e explos\u00E3o n\u00E3o amassam nem quebram o carro.", 0, &g_o.god},
    {"Conserto autom\u00E1tico", "Se estragar, conserta sozinho na hora.", 0, &g_o.repair}, {"Pneus que n\u00E3o furam", "Nem com tiro nem com prego.", 0, &g_o.tyres},
    {"Pot\u00EAncia do motor", "For\u00E7a do motor. Setas para os lados mudam.", 1, &g_o.power}, {"Velocidade final", "Quanto a mais o carro corre. Setas para os lados mudam.", 2, &g_o.top},
    {"Consertar agora", "Deixa o carro novo.", 3, (void*)1}, {"Encher o tanque", "Completa a gasolina.", 3, (void*)2}, {"Lavar o carro", "Tira a sujeira.", 3, (void*)3}, {"Desvirar o carro", "P\u00F5e as rodas no ch\u00E3o.", 3, (void*)4},
    {"Abrir as portas", "Abre portas, cap\u00F4 e porta-malas.", 3, (void*)5}, {"Fechar as portas", "Fecha tudo.", 3, (void*)6},
    {"Entrar direto no carro chamado", "Ao chamar um carro voc\u00EA j\u00E1 aparece dentro dele.", 0, &g_o.inside}, {"S\u00F3 um carro chamado por vez", "Chamar outro tira o anterior da rua.", 0, &g_o.one}, {"Tirar o carro chamado", "Some com o \u00FAltimo carro que voc\u00EA chamou.", 3, (void*)7},
    {"Tirar as fotos que faltam", "Fotografa todos os ve\u00EDculos do cat\u00E1logo, com os extras. Voc\u00EA escolhe entre a pista do aeroporto e o lugar onde est\u00E1. Backspace para, e depois continua de onde parou.", 3, (void*)8}, {"Refazer todas as fotos", "Tira tudo de novo, por cima das fotos que j\u00E1 existem.", 3, (void*)9}};
constexpr int kRowN = int(sizeof kRows / sizeof kRows[0]);
static bool g_plateOn = false; static std::string g_plateTxt; static gd::Stored g_plateCar;  // janelinha da placa
static bool g_ask = false, g_air = true; static std::vector<gd::Car> g_askCars;
static void shoot(std::vector<gd::Car> v) { if (myCar().valid()) return say("Saia do carro antes de tirar as fotos"); g_askCars = std::move(v); g_ask = true; }
static void shootNow() { g_ask = false; g_open = false; const bool air = g_air; std::vector<gd::Car> v; v.swap(g_askCars); g_later = [v, air] { studio(v, air); }; }
// janelinha: o jogo troca o seu carro pelo que esta na vaga. Por isso a escolha e pelo carro que voce quer pegar
struct Pick { const gd::Door* door = nullptr; std::string name, photo; int64_t guid = 0; };  // guid 0: vaga livre
static bool g_gar = false; static int g_garSel = 0; static std::vector<Pick> g_garList; static std::string g_garMine; constexpr int kGarCols = 4, kGarRows = 3;
static void askGarage(int64_t want = 0) {
    if (!g_data || !g_data->error.empty()) return say("A sua garagem ainda n\u00E3o abriu"); const Vehicle v = myCar(); if (!v.valid()) return say("Entre no carro que voc\u00EA quer guardar");
    if (g_lastAny && v == g_last) return say("Este \u00E9 um carro chamado pelo menu. S\u00F3 d\u00E1 para guardar um carro seu");
    const uint64_t mk = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); auto isMine = [&](uint32_t m) { auto f = g_data->cat.models.find(m); return f != g_data->cat.models.end() && modelKey(f->second.first) == mk; };
    g_garList.clear(); g_garMine = "O seu carro"; for (auto& q : g_data->cat.models) if (isMine(q.first)) g_garMine = q.second.second;
    for (auto& p : g_data->places) for (int i = 0; i < p.free(); ++i) g_garList.push_back({p.door, "Vaga livre", "", 0});
    for (auto& s : g_data->mine) if (s.spot >= 0 && s.where != "Estacionado na rua") for (auto& p : g_data->places) if (p.door->id == s.property) {
        if (s.out && isMine(s.model)) g_garList.insert(g_garList.begin(), Pick{p.door, "Vaga deste carro", "", 0});  // a vaga ja e dele
        else if (!s.out) g_garList.push_back({p.door, s.name, ui::ofModel(s.model, s.modelName), s.guid});
        break;
    }
    if (g_garList.empty()) return say("Nenhuma garagem sua neste save");
    g_garSel = 0; for (size_t i = 0; want && i < g_garList.size(); ++i) if (g_garList[i].guid == want) g_garSel = int(i);
    g_gar = true;
}
static void goGarage() { if (g_garSel >= int(g_garList.size())) return; const Pick p = g_garList[size_t(g_garSel)]; g_gar = false; g_open = false; g_later = [p] { toGarage(*p.door, p.guid ? p.name : ""); }; }
static void act(intptr_t a) {
    if (a == 10) return askGarage();
    if (a == 11) { if (!myCar().valid()) return say("Entre num carro primeiro"); g_open = false; g_later = [] { maxPerf(); }; return; }
    if (a == 8 || a == 9) { if (!g_data || !g_data->error.empty()) return say("O cat\u00E1logo ainda n\u00E3o abriu"); std::vector<gd::Car> v; for (auto& c : g_data->cat.cars) if (a == 9 || !shotDone(c.id)) v.push_back(c); if (v.empty()) return say("Todas as fotos j\u00E1 foram tiradas"); return shoot(v); }
    if (a == 7) { if (g_lastAny && game::exists(g_last) && g_last != myCar()) { game::deleteEntity(g_last); say("Carro tirado da rua"); } else say("Nenhum carro para tirar (saia de dentro dele antes)"); return; }
    const Vehicle v = myCar(); if (!v.valid()) return say("Entre num carro primeiro");
    if (a == 1) { repair(v); say("Carro consertado"); } if (a == 2) { if (has(kFuelSet)) vh::invoke<void>(kFuelSet, v, 1.0f); say("Tanque cheio"); } if (a == 3) { VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f); say("Carro lavado"); }
    if (a == 4) { Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float h = ENTITY::GET_ENTITY_HEADING(v); c.z += 0.8f; ENTITY::SET_ENTITY_COORDS(v, c, FALSE, FALSE, FALSE, FALSE, -1.0f); ENTITY::SET_ENTITY_HEADING(v, h); VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE); say("Carro desvirado"); }
    if (a == 5) { for (int d = 0; d < 6; ++d) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, d, FALSE, FALSE); say("Portas abertas"); } if (a == 6) { VEHICLE::SET_VEHICLE_DOORS_SHUT(v, FALSE); say("Portas fechadas"); }
}
static void change(int dir) {
    const Row& r = kRows[g_sel]; if (r.kind == 0) { bool& b = *static_cast<bool*>(r.p); b = !b; } else if (r.kind < 3) { int& i = *static_cast<int*>(r.p); i = (i + dir + 6) % 6; } else return;
    saveOpts();
}
static void confirmSwap() {
    const gd::Stored* s = stored(g_swap); auto& l = list(); if (!s || g_sel >= int(l.size())) return; const gd::Car& c = *l[size_t(g_sel)];
    std::string plate; if (const gd::Pending* old = pending(s->guid)) plate = old->plate; std::vector<gd::Pending> n = g_pend; n.erase(std::remove_if(n.begin(), n.end(), [&](const gd::Pending& p) { return p.guid == s->guid; }), n.end()); n.push_back({s->guid, s->key, c.id, s->name, c.label, s->modelName, c.model, plate});
    try { gd::writePending(g_dir, n); } catch (const std::exception& e) { return say(std::string("N\u00E3o deu para marcar: ") + e.what()); }
    g_pend = n; if (!startHelper()) { say("O GDGarage-Aplicar.exe n\u00E3o abriu. Rode ele na pasta GD Garage com o jogo fechado"); g_confirm = false; return; }
    toast(s->name + " vai virar " + c.label + ". Salve e feche o jogo para aplicar"); go(TPend);
}
static void queue(std::vector<gd::Pending> n, const std::string& msg) {
    try { gd::writePending(g_dir, n); } catch (const std::exception& e) { return say(std::string("N\u00E3o deu para marcar: ") + e.what()); }
    g_pend = n; if (!n.empty() && !startHelper()) return say("O GDGarage-Aplicar.exe n\u00E3o abriu. Rode ele na pasta GD Garage com o jogo fechado"); say(msg);
}
static void askPlate() {
    if (!g_data || g_sel >= int(g_data->mine.size())) return; const gd::Stored& s = g_data->mine[size_t(g_sel)]; if (!s.parked) return say(s.name + ": guarde ele numa garagem e salve o jogo antes de mudar a placa");
    g_plateCar = s; const gd::Pending* p = pending(s.guid); g_plateTxt = p && !p->plate.empty() ? p->plate : ""; g_plateOn = true;
}
static void savePlate() {
    std::string b8; try { b8 = gd::plateLayout(g_plateTxt); } catch (const std::exception&) { return; }  // o motivo ja esta na tela
    auto n = g_pend; bool hit = false; for (auto& p : n) if (p.guid == g_plateCar.guid) { p.plate = b8; hit = true; }
    if (!hit) n.push_back({g_plateCar.guid, g_plateCar.key, "", g_plateCar.name, "", g_plateCar.modelName, g_plateCar.modelName, b8});
    g_plateOn = false; queue(n, "Placa marcada. Salve e feche o jogo para ela ficar no carro");
}
// veiculo que ja derrubou o jogo 2 vezes: avisa e so segue se apertar de novo em 10 s
static bool risky(const gd::Car& c, const char* what) {
    static std::string id; static double at = -99; const auto f = g_falls.find(c.id); if (f == g_falls.end() || f->second < 2) return false;
    const std::string k = c.id + what; if (id == k && now() - at < 10) { id.clear(); return false; }
    id = k; at = now(); say("CUIDADO: ele j\u00E1 derrubou o jogo. Salve antes e aperte de novo para " + std::string(what)); return true;
}
static void enter() {
    if (g_plateOn) return savePlate();
    if (g_ask) return shootNow();
    if (g_gar) return goGarage();
    if (g_tab == TOpt) { if (kRows[g_sel].kind == 3) act(intptr_t(kRows[g_sel].p)); else change(1); return; }
    if (!g_data || !g_data->error.empty()) return reload();
    if (g_tab == TMine || g_tab == TCall) {
        if (g_sel >= int(g_data->mine.size())) return; const gd::Stored s = g_data->mine[size_t(g_sel)];
        if (g_tab == TCall) { if (s.where != "Fora da garagem") return say(s.where == "Apreendido" ? s.name + " est\u00E1 apreendido" : s.name + " est\u00E1 na garagem. Dentro do seu carro, aperte G para trocar por ele"); g_open = false; g_later = [s] { callReal(s); }; return; }
        if (!s.parked) return say(s.name + ": s\u00F3 d\u00E1 para trocar quem est\u00E1 dentro de uma garagem");
        const int64_t g = s.guid; go(TCat); g_swap = g; return;
    }
    if (g_tab == TPend) { if (g_sel < int(g_pend.size())) { auto n = g_pend; n.erase(n.begin() + g_sel); try { gd::writePending(g_dir, n); g_pend = n; say("Cancelado"); } catch (const std::exception&) { say("N\u00E3o deu para cancelar"); } g_sel = std::max(0, std::min(g_sel, int(n.size()) - 1)); } return; }
    if (g_inCats) { if (!list().empty()) { g_inCats = false; g_sel = 0; g_scroll = 0; } return; }
    if (g_sel >= int(list().size())) return;
    if (g_confirm) { if (g_yes) confirmSwap(); else g_confirm = false; return; }
    if (g_swap) { if (risky(*list()[size_t(g_sel)], "trocar")) return; g_confirm = g_yes = true; return; }
    if (risky(*list()[size_t(g_sel)], "chamar")) return;
    const gd::Car c = *list()[size_t(g_sel)]; g_open = false; g_later = [c] { callCar(c.label, c.model, gd::words(c.raw), ""); };
}
static void back() {
    if (g_plateOn) g_plateOn = false; else if (g_ask) g_ask = false; else if (g_gar) g_gar = false; else if (g_confirm) g_confirm = false; else if (g_tab == TCat && !g_inCats) { g_inCats = true; g_sel = 0; g_scroll = 0; } else if (g_tab == TCat && !g_find.empty()) { g_find.clear(); } else if (g_tab == TCat && g_swap) go(TMine); else g_open = false;
}
static int columns() { return g_tab == TCat ? 3 : 4; }
static int count() { return g_tab == TOpt ? kRowN : g_tab == TPend ? int(g_pend.size()) : !g_data ? 0 : g_tab == TCat ? int(list().size()) : int(g_data->mine.size()); }
static void move(int dx, int dy) {
    if (g_plateOn) return;
    if (g_ask) { if (dx) g_air = !g_air; return; }
    if (g_gar) { const int n = int(g_garList.size()); int q = g_garSel + dx + dy * kGarCols; if (dy > 0 && q >= n) q = g_garSel / kGarCols < (n - 1) / kGarCols ? n - 1 : g_garSel; if (q >= 0 && q < n) g_garSel = q; return; }
    if (g_confirm) { if (dx) g_yes = !g_yes; return; }
    if (g_tab == TOpt) { if (dy) g_sel = (g_sel + dy + kRowN) % kRowN; else change(dx); return; }
    if (g_tab == TPend) { const int n = count(); if (n && dy) g_sel = (g_sel + dy + n) % n; return; }
    if (!g_data) return;
    if (g_tab == TCat && g_inCats) { const int n = int(g_data->cat.cats.size()); if (dy && g_find.empty()) g_catSel = (g_catSel + dy + n) % n; else if (dx > 0) enter(); return; }
    const int n = count(), c = columns(); if (!n) return;
    if (dx < 0 && g_tab == TCat && g_sel % c == 0) { g_inCats = true; return; }
    int s = g_sel + dx + dy * c; if (dy > 0 && s >= n) s = g_sel / c < (n - 1) / c ? n - 1 : g_sel; if (s >= 0 && s < n) g_sel = s;
}

// ------------------------------------------------------------ desenho
static void grid(float x, float y, float w, float h, int n, const std::function<void(int, std::string&, std::string&, std::string&, uint32_t&)>& get) {
    using namespace ui; const int c = columns(); const float gx = 0.010f, cw = (w - gx * (c - 1)) / c, ph = cw * asp * 9 / 16, ch = ph + 0.060f, gy = 0.016f; const int rows = (n + c - 1) / c, vis = std::max(1, int((h + gy) / (ch + gy)));
    const int row = g_sel / c; static int top = 0; if (row < top) top = row; if (row >= top + vis) top = row - vis + 1; top = std::clamp(top, 0, std::max(0, rows - vis));
    if (std::fabs(g_scroll - float(top)) > 3) g_scroll = float(top); g_scroll += (float(top) - g_scroll) * 0.28f; if (std::fabs(g_scroll - float(top)) < 0.004f) g_scroll = float(top);
    clipBegin(x - 0.006f, y - 0.006f, w + 0.012f, h + 0.008f);
    for (int i = std::max(0, int(g_scroll) * c); i < n; ++i) {
        const float cy = y + (float(i / c) - g_scroll) * (ch + gy), cx = x + float(i % c) * (cw + gx); if (cy > y + h) break;
        std::string m, a, b; uint32_t mark = 0; get(i, m, a, b, mark); const bool on = i == g_sel && !(g_tab == TCat && g_inCats);
        if (on) hot(cx - 0.0028f, cy - 0.005f, cw + 0.0056f, ch + 0.010f, 0.014f);
        box(cx, cy, cw, ch, on ? 0x351F52FF : kCard, on ? 0x25143DFF : 0x1C132CFF, false, 0.010f); pic(m, cx, cy, cw);
        if (mark) { box(cx + 0.005f, cy + 0.008f, 0.0085f, 0.0085f * asp, mark, 0.01f); }
        txt(cut(a, cw - 0.012f, 0.0215f, Bold), cx + 0.006f, cy + ph + 0.007f, 0.0215f, kText, Bold); txt(cut(b, cw - 0.012f, 0.0165f), cx + 0.006f, cy + ph + 0.032f, 0.0165f, on ? 0xFFC4DEFF : kLow);
        if (cy >= y - 0.02f && cy + ch * 0.5f < y + h) hit(cx, std::max(cy, y), cw, ch, [i](bool k) { if (g_confirm) return; const bool same = g_sel == i && !g_inCats; g_sel = i; g_inCats = false; if (k && same) enter(); });
    }
    clipEnd();
    if (rows > vis) { const float bx = x + w + 0.006f; box(bx, y, 0.0025f, h, 0xFFFFFF18, 0.003f); box(bx, y + h * g_scroll / float(rows), 0.0025f, h * float(vis) / float(rows), kPink, 0.003f); }
}
static void side(const std::string& model, const std::string& title, const std::string& sub, const std::vector<std::pair<std::string, std::string>>& facts, const std::string& note, const std::string& button) {
    using namespace ui; const float x = 0.705f, y = 0.215f, w = 0.245f; box(x, y, w, 0.655f, 0x1F1530F2, 0x140D20F2, false, 0.014f);
    pic(model, x + 0.008f, y + 0.014f, w - 0.016f); float yy = y + 0.014f + (w - 0.016f) * asp * 9 / 16 + 0.014f; txt(cut(title, w - 0.024f, 0.034f, Bold), x + 0.012f, yy, 0.034f, kText, Bold); yy += 0.040f; txt(cut(sub, w - 0.024f, 0.020f), x + 0.012f, yy, 0.020f, kSun); yy += 0.034f;
    for (auto& f : facts) { txt(f.first, x + 0.012f, yy, 0.0185f, kLow); txt(cut(f.second, w * 0.62f, 0.0185f), x + w - 0.012f, yy, 0.0185f, kText, Semi, 2); yy += 0.027f; }
    yy += 0.006f; std::string line; for (auto& q : gd::split(note, ' ')) { if (!line.empty() && tw(line + " " + q, 0.0175f) > w - 0.024f) { txt(line, x + 0.012f, yy, 0.0175f, 0xFFD27AFF); yy += 0.023f; line = q; } else line += (line.empty() ? "" : " ") + q; } if (!line.empty()) txt(line, x + 0.012f, yy, 0.0175f, 0xFFD27AFF);
    if (!button.empty()) { const float by = y + 0.655f - 0.062f; hot(x + 0.012f, by, w - 0.024f, 0.046f); mid(button, x + w / 2, by + 0.023f, 0.0225f, kText, Bold, 1); hit(x + 0.012f, by, w - 0.024f, 0.046f, [](bool k) { if (k) enter(); }); }
}
static void screenShape() { RECT r; HWND h = GetForegroundWindow(); if (h && GetClientRect(h, &r) && r.right > 0 && r.bottom > 0) ui::asp = std::clamp(float(r.right) / float(r.bottom), 1.2f, 3.6f); }
static void drawNote() {
    using namespace ui; if (g_note.msg.empty()) return; if (g_note.at < 0) { if (!game::exists(me())) return; g_note.at = now(); }
    const double t = now() - g_note.at, life = 5.5 + 0.03 * double(g_note.msg.size()); if (t > life) { g_note.msg.clear(); return; }
    screenShape(); const float in = std::clamp(float(t / 0.32), 0.f, 1.f), e = 1 - (1 - in) * (1 - in) * (1 - in), a = std::min(e, std::clamp(float((life - t) / 0.45), 0.f, 1.f));
    auto k = [a](uint32_t c) { return (c & 0xFFFFFF00u) | uint32_t(float(c & 0xFF) * a); };
    const float fs = 0.0215f, u = 1 / asp, pad = 0.014f, badge = 0.056f, tx0 = pad * u + badge * u + 0.013f * u, maxw = 0.40f * u;  // medidas em altura de tela: igual em qualquer monitor
    std::vector<std::string> ls; std::string line; const float capw = g_note.cap.empty() ? 0 : tw(g_note.cap, 0.0185f, Bold) + 0.016f * u;
    for (auto& q : gd::split(g_note.msg, ' ')) { const std::string n = line.empty() ? q : line + " " + q; if (!line.empty() && tw(n, fs) > maxw) { ls.push_back(line); line = q; } else line = n; } if (!line.empty()) ls.push_back(line);
    float wide = tw("GD GARAGE", 0.0175f, Bold); for (auto& l : ls) wide = std::max(wide, tw(l, fs) + (capw > 0 ? capw + 0.008f * u : 0));
    const float w = tx0 + wide + 0.020f * u, h = std::max(badge + 2 * pad, 0.038f + 0.026f * float(ls.size()) + pad), x = 0.026f * u - (1 - e) * 0.06f, y = 0.735f - h;  // logo acima do mapa
    box(x, y, w, h, k(0x2B1C45F0u), k(0x120B20F0u), false, 0.012f); box(x, y, w, h, k(0xFF4D9D90u), k(0x9B5CFF90u), true, 0.012f, 0.0018f);
    const float by = y + (h - badge) / 2; box(x + pad * u, by, badge * u, badge, k(kPink), k(kViolet), true, 0.010f); mid("GD", x + (pad + badge / 2) * u, by + badge / 2, 0.033f, k(kText), Bold, 1);
    const float cap = 0.0123f, gap = 0.011f, first = capw > 0 ? 0.028f : 0.0155f, rest = 0.026f * float(ls.size() - 1), tx = x + tx0, top = y + (h - cap - gap - first - rest) / 2;  // titulo + espaco + linhas, medidos pela letra e nao pela caixa da fonte
    mid("GD GARAGE", tx, top + cap / 2, 0.0175f, k(kPink), Bold); float cy = top + cap + gap + first / 2, lx = tx;
    if (capw > 0) { box(tx, cy - 0.014f, capw, 0.028f, k(0xFFFFFF2Eu), 0.006f); mid(g_note.cap, tx + capw / 2, cy, 0.0185f, k(kText), Bold, 1); lx += capw + 0.008f * u; }
    for (auto& l : ls) { mid(l, lx, cy, fs, k(kText)); cy += 0.026f; }
}
static void draw() {
    using namespace ui; hits.clear(); screenShape();
    drawBlur(0, 0, 1, 1, 0.012f, 0x0A0614B8); drawGradient(0, 0, 1, 1, 0x2A0F3AB0, 0x07040FE8, 0, 0, 0); drawGradient(0, 0.80f, 1, 0.20f, 0xFF4D9D00, 0xFF4D9D26, 0, 0, 0);
    // topo
    txt("GD", 0.05f, 0.052f, 0.062f, kPink, Bold); const float gw = tw("GD ", 0.062f, Bold); txt("GARAGE", 0.05f + gw, 0.052f, 0.062f, kText, Bold);
    const std::string sv = g_data && g_data->error.empty() ? "Save: " + g_data->save : ""; txt(cut(sv, 0.36f, 0.018f), 0.95f, 0.078f, 0.018f, kLow, Semi, 2);
    float tx = 0.05f; for (int i = 0; i < TCount; ++i) {
        std::string t = kTabs[i]; if (i == TPend && !g_pend.empty()) t += "  " + std::to_string(g_pend.size()); const float w = tw(t, 0.0225f, Bold) + 0.024f;
        if (i == g_tab) hot(tx, 0.136f, w, 0.040f, 0.008f); else box(tx, 0.136f, w, 0.040f, 0xFFFFFF12, 0.008f); mid(t, tx + w / 2, 0.156f, 0.0225f, i == g_tab ? kText : kDim, Bold, 1); hit(tx, 0.136f, w, 0.040f, [i](bool k) { if (k) go(i); }); tx += w + 0.007f;
    }
    const float y = 0.215f, h = 0.655f;
    if (g_tab == TOpt) {
        const float rh = h / kRowN; for (int i = 0; i < kRowN; ++i) {
            const Row& r = kRows[i]; const bool on = i == g_sel; const float ry = y + rh * i; if (on) hot(0.05f, ry, 0.635f, rh - 0.005f, 0.009f); else box(0.05f, ry, 0.635f, rh - 0.005f, 0x231839E8, 0.009f);
            mid(r.name, 0.064f, ry + (rh - 0.005f) / 2, 0.0225f, kText, on ? Bold : Semi); std::string v; bool lit = false; if (r.kind == 0) { lit = *static_cast<bool*>(r.p); v = lit ? "LIGADO" : "DESLIGADO"; } if (r.kind == 1) { v = kPowN[g_o.power]; lit = g_o.power; } if (r.kind == 2) { v = g_o.top ? "+" + std::to_string(kTop[g_o.top]) + "%" : "Original"; lit = g_o.top; } if (r.kind == 3) v = "Enter";
            if (r.kind == 1 || r.kind == 2) v = "\u2039  " + v + "  \u203A"; mid(v, 0.674f, ry + (rh - 0.005f) / 2, 0.0205f, on ? kText : lit ? 0x7DF0A8FF : kLow, Bold, 2);
            hit(0.05f, ry, 0.635f, rh - 0.005f, [i](bool k) { g_sel = i; if (k) enter(); });
        }
        std::string m, nm = "Voc\u00EA est\u00E1 a p\u00E9"; const Vehicle v = myCar(); std::vector<std::pair<std::string, std::string>> f;
        if (v.valid()) { static Vehicle lv; static std::string lm, ln; if (lv != v) { lv = v; lm.clear(); ln = "Carro atual"; const uint64_t k = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); if (g_data) for (auto& q : g_data->cat.models) if (modelKey(q.second.first) == k) { lm = ofModel(q.first, q.second.first); ln = q.second.second; } } m = lm; nm = ln; auto pc = [](float a) { return std::to_string(int((a <= 1.001f ? a * 100 : a / 10) + .5f)) + "%"; }; f = {{"Lataria", pc(VEHICLE::GET_VEHICLE_BODY_HEALTH(v))}, {"Motor", pc(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v))}}; }
        side(m, nm, "Op\u00E7\u00F5es do carro em que voc\u00EA est\u00E1", f, kRows[g_sel].help, "");
    } else if (!g_data) { txt("Abrindo a sua garagem\u2026", 0.5f, 0.48f, 0.030f, kDim, Bold, 1); }
    else if (!g_data->error.empty()) { txt("N\u00E3o consegui ler: " + g_data->error, 0.5f, 0.46f, 0.026f, kText, Bold, 1); txt("Salve o jogo uma vez e aperte Enter para tentar de novo", 0.5f, 0.50f, 0.020f, kDim, Semi, 1); }
    else if (g_tab == TPend) {
        if (g_pend.empty()) { txt("Nenhuma mudan\u00E7a marcada", 0.5f, 0.44f, 0.034f, kText, Bold, 1); txt("V\u00E1 em Minha garagem, escolha um ve\u00EDculo e depois o carro novo", 0.5f, 0.49f, 0.021f, kDim, Semi, 1); }
        else { for (int i = 0; i < int(g_pend.size()) && i < 6; ++i) { auto& p = g_pend[size_t(i)]; const float ry = y + 0.112f * i, pw = 0.085f; const bool on = i == g_sel; if (on) hot(0.0472f, ry - 0.005f, 0.6456f, 0.110f, 0.013f); box(0.05f, ry, 0.64f, 0.100f, 0x2A1C42FF, 0.010f); pic(ofName(p.oldModel), 0.056f, ry + (0.100f - pw * asp * 9 / 16) / 2, pw); mid(cut(p.from, 0.17f, 0.024f, Bold), 0.150f, ry + 0.050f, 0.024f, kText, Bold); if (p.car.empty()) { mid("placa nova", 0.352f, ry + 0.050f, 0.020f, kSun, Bold, 1); mid(p.plate, 0.479f, ry + 0.050f, 0.028f, kText, Bold); } else { mid("vira", 0.352f, ry + 0.050f, 0.020f, kSun, Bold, 1); pic((p.car.empty() ? ofName(p.newModel) : ofPend(p.car, p.newModel)), 0.385f, ry + (0.100f - pw * asp * 9 / 16) / 2, pw); mid(cut(p.to, 0.20f, 0.024f, Bold), 0.479f, ry + (p.plate.empty() ? 0.050f : 0.037f), 0.024f, kText, Bold); if (!p.plate.empty()) mid("placa " + p.plate, 0.479f, ry + 0.065f, 0.0185f, kSun); } hit(0.05f, ry, 0.64f, 0.1f, [i](bool) { g_sel = i; }); }
            auto& p = g_pend[size_t(std::min(g_sel, int(g_pend.size()) - 1))]; side((p.car.empty() ? ofName(p.newModel) : ofPend(p.car, p.newModel)), p.car.empty() ? p.from : p.to, p.car.empty() ? "placa " + p.plate : "no lugar de " + p.from, {}, "Agora salve o jogo e feche. A mudan\u00E7a \u00E9 feita sozinha, com backup antes, e uma janelinha avisa quando terminar.", "Cancelar"); }
    } else if (g_tab == TCat) {
        const float cw = 0.150f; box(0.05f, y, cw, 0.044f, g_typing ? 0x4A2A6EFF : 0x2B1E40FF, 0.010f); if (g_typing) box(0.05f, y, cw, 0.044f, kPink, kViolet, true, 0.010f, 0.0025f);
        std::string q = g_find.empty() && !g_typing ? "Pesquisar (F)" : g_find; if (g_typing && fmod(now(), 1.0) < 0.55) q += "|"; txt(q, 0.060f, y + 0.0115f, 0.0205f, g_find.empty() && !g_typing ? kLow : kText); hit(0.05f, y, cw, 0.044f, [](bool k) { if (k) g_typing = true; });
        const auto& cs = g_data->cat.cats; const float cy0 = y + 0.054f, rh = (h - 0.054f) / float(cs.size()); std::vector<int> num(cs.size()); for (auto& c : g_data->cat.cars) ++num[size_t(c.cat)];
        for (int i = 0; i < int(cs.size()); ++i) { const float ry = cy0 + rh * i; const bool on = g_find.empty() && i == g_catSel; if (on && g_inCats) hot(0.05f, ry, cw, rh - 0.003f, 0.007f); else if (on) box(0.05f, ry, cw, rh - 0.003f, 0x5A2F80FF, 0.007f); mid(cs[size_t(i)], 0.058f, ry + (rh - 0.003f) / 2, 0.0190f, on ? kText : i + 1 == int(cs.size()) ? kSun : kDim, on ? Bold : Semi); mid(std::to_string(num[size_t(i)]), 0.05f + cw - 0.007f, ry + (rh - 0.003f) / 2, 0.0165f, on ? kText : kLow, Semi, 2); hit(0.05f, ry, cw, rh - 0.003f, [i](bool k) { if (k && !g_confirm) { g_find.clear(); g_catSel = i; g_inCats = true; g_sel = 0; g_scroll = 0; } }); }
        const auto& l = list(); const float gx = 0.215f, gwid = 0.470f; if (l.empty()) txt("Nenhum carro com \"" + g_find + "\"", gx + gwid / 2, 0.48f, 0.026f, kDim, Bold, 1); if (g_sel >= int(l.size())) g_sel = 0;
        grid(gx, y, gwid, h, int(l.size()), [&](int i, std::string& m, std::string& a, std::string& b, uint32_t& k) { const gd::Car& c = *l[size_t(i)]; m = of(c); a = c.label; auto f = g_data->cat.models.find(c.hash); b = c.cat + 1 == int(cs.size()) && f != g_data->cat.models.end() ? f->second.second : cs[size_t(c.cat)]; if (c.flags & gd::F_CRASH) k = 0xFFC24DFF; });
        if (!l.empty()) { const gd::Car& c = *l[size_t(g_sel)]; const gd::Stored* s = stored(g_swap); auto f = g_data->cat.models.find(c.hash); std::vector<std::pair<std::string, std::string>> facts{{"Categoria", cs[size_t(c.cat)]}}; if (f != g_data->cat.models.end()) facts.push_back({"Modelo", f->second.second}); if (s) facts.push_back({"No lugar de", s->name});
            std::string note; if (c.cat + 1 == int(cs.size())) note = shotDone(c.id) ? "Vers\u00E3o especial. " : "Vers\u00E3o especial. A foto ainda \u00E9 a do modelo comum. "; if (c.flags & gd::F_CRASH) note += "Aten\u00E7\u00E3o: j\u00E1 houve relato de o jogo fechar com este ve\u00EDculo. "; if (s && (c.flags & gd::F_UNUSUAL)) note += "O jogo n\u00E3o guarda este tipo em garagem. Pode n\u00E3o caber ou n\u00E3o sair.";
            side(of(c), c.label, s ? "Trocar " + s->name + " por este" : "Chamar na rua para experimentar", facts, note, g_inCats ? "" : s ? "Trocar" : "Chamar aqui"); }
    } else {
        auto& v = g_data->mine; if (g_sel >= int(v.size())) g_sel = std::max(0, int(v.size()) - 1);
        if (v.empty()) txt("Nenhum ve\u00EDculo guardado neste save", 0.5f, 0.46f, 0.030f, kText, Bold, 1);
        else { grid(0.05f, y, 0.635f, h, int(v.size()), [&](int i, std::string& m, std::string& a, std::string& b, uint32_t& k) { auto& s = v[size_t(i)]; m = ofModel(s.model, s.modelName); a = s.name; b = s.where; if (pending(s.guid)) k = kPink; });
            auto& s = v[size_t(g_sel)]; std::vector<std::pair<std::string, std::string>> f{{"Lugar", s.where}}; const gd::Pending* p = pending(s.guid); if (p && !p->plate.empty()) f.push_back({"Placa nova", p->plate}); else if (!s.plate.empty()) f.push_back({"Placa", s.plate});
            if (g_tab == TCall) { const bool rua = s.where == "Fora da garagem"; side(ofModel(s.model, s.modelName), s.name, rua ? "Traz o carro de verdade" : "Est\u00E1 guardado", f, rua ? "\u00C9 o seu carro, o que aparece no mapa. Se estiver longe, o menu busca e voc\u00EA aparece dentro dele. C cria s\u00F3 uma c\u00F3pia." : "Carro guardado s\u00F3 sai trocando: dentro do seu carro, aperte G. Ou aperte C para criar uma c\u00F3pia dele aqui.", rua ? "Chamar" : ""); }
            else side(ofModel(s.model, s.modelName), s.name, p && !p->car.empty() ? "Vai virar " + p->to : p ? "Placa nova marcada" : s.parked ? "Pode virar qualquer carro" : "N\u00E3o est\u00E1 em garagem", f, s.parked ? "Aperte P para escolher a placa. Na troca, o carro novo fica nesta mesma vaga e com a mesma placa. As pe\u00E7as e o que estiver no porta-malas do carro antigo se perdem." : "Para trocar, ele precisa estar numa garagem. Entre nele, aperte G e escolha o carro que voc\u00EA quer pegar no lugar.", s.parked ? "Escolher carro novo" : ""); }
    }
    if (g_confirm) { const gd::Stored* s = stored(g_swap); const auto& l = list(); if (s && g_sel < int(l.size())) {
        const gd::Car c = *l[size_t(g_sel)]; hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const float x = 0.22f, yy = 0.235f, w = 0.56f; box(x, yy, w, 0.50f, 0x2B1C45FF, 0x160E25FF, false, 0.018f); box(x, yy, w, 0.50f, kPink, kViolet, true, 0.018f, 0.0025f);
        txt("CONFIRMAR TROCA", 0.5f, yy + 0.022f, 0.034f, kText, Bold, 1); pic(ofModel(s->model, s->modelName), x + 0.025f, yy + 0.080f, 0.215f); pic(of(c), x + w - 0.240f, yy + 0.080f, 0.215f); txt("\u203A", 0.5f, yy + 0.120f, 0.090f, kPink, Bold, 1); const float ty = yy + 0.080f + 0.215f * asp * 9 / 16 + 0.010f;
        txt(cut(s->name, 0.215f, 0.026f, Bold), x + 0.1325f, ty, 0.026f, kText, Bold, 1); txt(cut(c.label, 0.215f, 0.026f, Bold), x + w - 0.1325f, ty, 0.026f, kText, Bold, 1); txt(cut(s->where, 0.215f, 0.018f), x + 0.1325f, ty + 0.031f, 0.018f, kLow, Semi, 1); txt("na mesma vaga", x + w - 0.1325f, ty + 0.031f, 0.018f, kLow, Semi, 1);
        txt("A troca acontece quando voc\u00EA salvar e fechar o jogo. Antes dela \u00E9 feito um backup.", 0.5f, yy + 0.378f, 0.0195f, kDim, Semi, 1);
        for (int i = 0; i < 2; ++i) { const float bx = i ? 0.505f : 0.325f; const bool on = g_yes == !i; if (on) hot(bx, yy + 0.420f, 0.17f, 0.050f); else box(bx, yy + 0.420f, 0.17f, 0.050f, 0xFFFFFF1C); mid(i ? "Voltar" : "Trocar", bx + 0.085f, yy + 0.445f, 0.024f, kText, Bold, 1); hit(bx, yy + 0.420f, 0.17f, 0.050f, [i](bool k) { g_yes = !i; if (k) enter(); }); } } }
    if (g_plateOn) {
        hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const float x = 0.28f, yy = 0.24f, w = 0.44f; box(x, yy, w, 0.47f, 0x2B1C45FFu, 0x160E25FFu, false, 0.018f); box(x, yy, w, 0.47f, kPink, kViolet, true, 0.018f, 0.0025f);
        txt("ESCREVA A PLACA", 0.5f, yy + 0.024f, 0.034f, kText, Bold, 1); txt(g_plateCar.name + (g_plateCar.plate.empty() ? "" : "  \u2022  placa atual " + g_plateCar.plate), 0.5f, yy + 0.066f, 0.020f, kSun, Semi, 1);
        std::string b8, why; try { if (!g_plateTxt.empty()) b8 = gd::plateLayout(g_plateTxt); } catch (const std::exception& e) { why = e.what(); }
        const float px = 0.385f, py = yy + 0.110f, pw2 = 0.23f, ph = 0.135f; box(px, py, pw2, ph, 0xF7F3EAFFu, 0xE4DED0FFu, false, 0.012f); box(px + 0.003f, py + 0.005f, pw2 - 0.006f, ph - 0.010f, 0x2B1C45FFu, 0x2B1C45FFu, false, 0.010f, 0.002f); txt("GD GARAGE", 0.5f, py + 0.011f, 0.017f, 0x8A3A66FF, Bold, 1);
        for (int i = 0; i < 8; ++i) { const float cx = px + 0.0215f + 0.0267f * float(i); const char c = b8.empty() ? '-' : b8[size_t(i)]; if (c != ' ') mid(std::string(1, c), cx, py + 0.077f, 0.066f, b8.empty() ? 0xB9B2A6FF : 0x1E2A5AFF, Bold, 1); }
        std::string t = g_plateTxt; if (fmod(now(), 1.0) < 0.55) t += "|"; else t += " "; box(0.385f, yy + 0.268f, 0.23f, 0.046f, 0x4A2A6EFFu, 0.010f); mid(t, 0.5f, yy + 0.291f, 0.025f, kText, Bold, 1);
        if (!why.empty()) txt(why, 0.5f, yy + 0.328f, 0.0185f, 0xFFD27AFF, Semi, 1); else { txt("At\u00E9 6 com o emblema no meio, ou 7 e 8 letras seguidas. S\u00F3 letras e n\u00FAmeros.", 0.5f, yy + 0.328f, 0.0175f, kDim, Semi, 1); }
        txt("Fica gravada no carro quando voc\u00EA salvar e fechar o jogo.", 0.5f, yy + 0.353f, 0.0175f, kDim, Semi, 1);
        for (int i = 0; i < 2; ++i) { const float bx = i ? 0.505f : 0.345f; if (!i) hot(bx, yy + 0.392f, 0.15f, 0.048f); else box(bx, yy + 0.392f, 0.15f, 0.048f, 0xFFFFFF1C); mid(i ? "Voltar" : "Gravar", bx + 0.075f, yy + 0.416f, 0.023f, kText, Bold, 1); hit(bx, yy + 0.392f, 0.15f, 0.048f, [i](bool k) { if (!k) return; if (i) g_plateOn = false; else savePlate(); }); }
    }
    if (g_ask) {
        hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const float x = 0.22f, yy = 0.27f, w = 0.56f; box(x, yy, w, 0.42f, 0x2B1C45FFu, 0x160E25FFu, false, 0.018f); box(x, yy, w, 0.42f, kPink, kViolet, true, 0.018f, 0.0025f);
        txt("ONDE TIRAR AS FOTOS?", 0.5f, yy + 0.024f, 0.034f, kText, Bold, 1); const size_t n = g_askCars.size(); txt(n == 1 ? g_askCars[0].label : std::to_string(n) + " fotos", 0.5f, yy + 0.066f, 0.020f, kSun, Semi, 1);
        const char* const t[2][4] = {{"AEROPORTO", "Leva voc\u00EA para a pista, tira os carros,", "avi\u00F5es e pessoas, e segura a pol\u00EDcia.", "No fim volta para onde voc\u00EA estava."}, {"ONDE EU ESTOU", "Usa o lugar em que voc\u00EA est\u00E1 agora.", "Escolha um ponto aberto e plano,", "olhando para o espa\u00E7o livre."}};
        for (int i = 0; i < 2; ++i) { const float bx = i ? 0.505f : 0.245f; const bool on = g_air == !i; if (on) hot(bx - 0.003f, yy + 0.110f, 0.256f, 0.215f, 0.014f); box(bx, yy + 0.1155f, 0.25f, 0.204f, on ? 0x3A2359FFu : 0x231839FFu, on ? 0x28163FFFu : 0x1C132CFFu, false, 0.012f); txt(t[i][0], bx + 0.125f, yy + 0.140f, 0.030f, on ? kText : kDim, Bold, 1); for (int k = 1; k < 4; ++k) txt(t[i][k], bx + 0.125f, yy + 0.168f + 0.029f * float(k), 0.0185f, on ? kText : kLow, Semi, 1); hit(bx, yy + 0.115f, 0.25f, 0.21f, [i](bool k) { g_air = !i; if (k) enter(); }); }
        txt("Sol e hora s\u00E3o arrumados sozinhos e devolvidos no fim. Backspace cancela.", 0.5f, yy + 0.360f, 0.0185f, kDim, Semi, 1);
    }
    if (g_gar) {
        hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const int n = int(g_garList.size()), rows = (n + kGarCols - 1) / kGarCols, vis = std::min(rows, kGarRows), top = std::clamp(g_garSel / kGarCols - 1, 0, rows - vis);
        const float cw = 0.140f, gx = 0.012f, ph = cw * asp * 9 / 16, ch = ph + 0.056f, gy = 0.014f, w = cw * kGarCols + gx * (kGarCols - 1) + 0.044f, x = 0.5f - w / 2, bh = 0.104f + (ch + gy) * float(vis) + 0.034f, yy = 0.492f - bh / 2;
        box(x, yy, w, bh, 0x2B1C45FFu, 0x160E25FFu, false, 0.018f); box(x, yy, w, bh, kPink, kViolet, true, 0.018f, 0.0025f); mid("QUAL CARRO VOC\u00CA QUER PEGAR?", 0.5f, yy + 0.038f, 0.034f, kText, Bold, 1);
        mid(g_garMine + " fica guardado na vaga do carro que voc\u00EA escolher, e ele vem para a sua m\u00E3o", 0.5f, yy + 0.073f, 0.0190f, kSun, Semi, 1);
        for (int k = 0; k < vis * kGarCols; ++k) {
            const int i = top * kGarCols + k; if (i >= n) break; const Pick& p = g_garList[size_t(i)]; const float cx = x + 0.022f + float(k % kGarCols) * (cw + gx), cy = yy + 0.100f + float(k / kGarCols) * (ch + gy); const bool on = i == g_garSel;
            if (on) hot(cx - 0.0028f, cy - 0.005f, cw + 0.0056f, ch + 0.010f, 0.014f);
            box(cx, cy, cw, ch, on ? 0x351F52FF : kCard, on ? 0x25143DFF : 0x1C132CFF, false, 0.010f); if (p.guid) pic(p.photo, cx, cy, cw); else mid(p.name, cx + cw / 2, cy + ph / 2, 0.0230f, 0x7DF0A8FF, Bold, 1);
            mid(cut(p.guid ? p.name : "Guardar aqui", cw - 0.012f, 0.0215f, Bold), cx + 0.006f, cy + ph + 0.018f, 0.0215f, kText, Bold); mid(cut(p.door->name, cw - 0.012f, 0.0165f), cx + 0.006f, cy + ph + 0.040f, 0.0165f, on ? 0xFFC4DEFF : kLow);
            hit(cx, cy, cw, ch, [i](bool k2) { const bool same = g_garSel == i; g_garSel = i; if (k2 && same) enter(); });
        }
        mid(rows > vis ? "Tem mais carros abaixo: use as setas. Backspace cancela." : "Voc\u00EA vai junto, dentro do carro, at\u00E9 a porta. Use fora de miss\u00E3o. Backspace cancela.", 0.5f, yy + bh - 0.021f, 0.0175f, kDim, Semi, 1);
    }
    // rodape
    float kx = 0.05f; auto hint = [&](const std::string& k, const std::string& t) { const float w = tw(k, 0.0175f, Bold) + 0.012f; box(kx, 0.899f, w, 0.030f, 0xFFFFFF26, 0.006f); mid(k, kx + w / 2, 0.914f, 0.0175f, kText, Bold, 1); kx += w + 0.005f; mid(t, kx, 0.914f, 0.0175f, kDim); kx += tw(t, 0.0175f) + 0.016f; };
    hint("Setas", "mover"); hint("Enter", g_typing ? "ver resultado" : "escolher"); hint("Q  E", "mudar aba"); if (g_tab == TMine) { hint("P", "mudar placa"); hint("G", "guardar e pegar outro"); } if (g_tab == TCall) { hint("C", "criar uma c\u00F3pia"); hint("G", "guardar e pegar outro"); } if (g_tab == TCat) hint("F", "pesquisar"); if (g_tab == TCat && !g_inCats) hint("R", "refazer foto"); hint("Backspace", g_typing ? "apagar" : "voltar"); hint(keyName(), "fechar");
    if (!g_status.empty() && now() - g_statusAt < 5) { const std::string s = cut(g_status, 0.42f, 0.021f, Bold); const float w = tw(s, 0.021f, Bold) + 0.026f; hot(0.95f - w, 0.942f, w, 0.038f); mid(s, 0.95f - w / 2, 0.961f, 0.021f, kText, Bold, 1); }
    // ponteiro
    static float mx = -1, my = -1; static uint32_t was = 0; static int32_t wheel = 0; VhMouse m{}; m.size = sizeof m;
    if (getMouseState(&m) && m.inside) {
        const bool moved = std::fabs(m.x - mx) + std::fabs(m.y - my) > 0.0015f, click = (m.buttons & 1) && !(was & 1); static double shown = 0; if (moved || click) shown = now();
        if (click) for (size_t i = hits.size(); i--;) { auto h2 = hits[i]; if (m.x >= h2.x && m.x < h2.x + h2.w && m.y >= h2.y && m.y < h2.y + h2.h) { g_typing = false; h2.f(true); break; } }
        if ((m.buttons & 2) && !(was & 2)) back(); if (m.wheel != wheel && mx >= 0) { if (!(g_tab == TCat && g_inCats && !g_find.empty())) move(0, m.wheel > wheel ? -1 : 1); } wheel = m.wheel; mx = m.x; my = m.y; was = m.buttons;
        if (now() - shown < 3) { const float s = 0.016f; const float p[] = {m.x, m.y, m.x + s * 0.62f / asp * 1.2f, m.y + s * 1.05f, m.x + s * 0.28f / asp, m.y + s * 1.12f, m.x, m.y + s * 1.5f}; drawPoly(p, 4, 0xFFFFFFFF); }
    }
}

// ============================================================ teclas e laco
static void onKey(DWORD k, WORD, BYTE, BOOL, BOOL, BOOL was, BOOL up) { if (up || g_keys.size() > 40) return; const bool rep = k == VK_BACK || (k >= VK_LEFT && k <= VK_DOWN) || (k >= VK_GAMEPAD_DPAD_UP && k <= VK_GAMEPAD_DPAD_RIGHT); if (!was || (rep && g_open)) g_keys.push_back(k); }
static void key(DWORD k) {
    if (int(k) == g_key && !(g_open && g_plateOn && g_key >= 0x20 && g_key < 0x5B && g_key != VK_DELETE)) { g_open = !g_open; g_typing = g_confirm = g_ask = g_gar = g_plateOn = false; if (g_open) { g_opened = now(); g_pend = gd::readPending(g_dir); reload(); } return; }
    if (!g_open) return;
    if (g_plateOn) {
        if (k == VK_ESCAPE) g_plateOn = false; else if (k == VK_RETURN) savePlate(); else if (k == VK_BACK) { if (g_plateTxt.empty()) g_plateOn = false; else g_plateTxt.pop_back(); }
        else { char b[16] = {}; const int n = keyToText(k, b, sizeof b); if (n == 1 && g_plateTxt.size() < 8) { char c = b[0]; if (c >= 'a' && c <= 'z') c = char(c - 32); if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ') g_plateTxt += c; } } return;
    }
    if (g_typing) {
        if (k == VK_ESCAPE) { g_find.clear(); g_typing = false; } else if (k == VK_RETURN || k == VK_DOWN) { g_typing = false; if (!g_find.empty() && !list().empty()) { g_inCats = false; g_sel = 0; } }
        else if (k == VK_BACK) { while (!g_find.empty() && (uint8_t(g_find.back()) & 0xC0) == 0x80) g_find.pop_back(); if (!g_find.empty()) g_find.pop_back(); g_sel = 0; g_scroll = 0; }
        else { char b[16] = {}; const int n = keyToText(k, b, sizeof b); if (n > 0 && uint8_t(b[0]) >= 32 && g_find.size() < 24) { g_find += b; g_sel = 0; g_scroll = 0; } } return;
    }
    switch (k) {
    case VK_LEFT: case VK_GAMEPAD_DPAD_LEFT: move(-1, 0); break; case VK_RIGHT: case VK_GAMEPAD_DPAD_RIGHT: move(1, 0); break; case VK_UP: case VK_GAMEPAD_DPAD_UP: move(0, -1); break; case VK_DOWN: case VK_GAMEPAD_DPAD_DOWN: move(0, 1); break;
    case VK_RETURN: case VK_GAMEPAD_A: enter(); break; case VK_BACK: case VK_ESCAPE: case VK_GAMEPAD_B: back(); break;
    case 'Q': case VK_GAMEPAD_LEFT_SHOULDER: if (!g_ask && !g_gar) go((g_tab + TCount - 1) % TCount); break; case 'E': case VK_GAMEPAD_RIGHT_SHOULDER: if (!g_ask && !g_gar) go((g_tab + 1) % TCount); break;
    case 'F': if (g_tab == TCat && !g_confirm && !g_ask) { g_typing = true; g_inCats = true; } break;
    case 'P': if (g_tab == TMine && !g_ask && !g_gar) askPlate(); break;
    case 'C': if (g_tab == TCall && !g_ask && !g_gar && g_data && g_sel < int(g_data->mine.size())) callStored(g_data->mine[size_t(g_sel)]); break;
    case 'G': if ((g_tab == TMine || g_tab == TCall) && !g_ask && !g_gar) askGarage(g_data && g_sel < int(g_data->mine.size()) ? g_data->mine[size_t(g_sel)].guid : 0); break;
    case 'R': if (g_tab == TCat && !g_ask && !g_inCats && !g_confirm && g_data && g_sel < int(list().size())) shoot({*list()[size_t(g_sel)]}); break;
    default: break;
    }
}
static void scriptMain() {
    gd::Unpacker pack; bool packing = true; pack.start(g_dir);
    loadOpts(); readFalls(); g_pend = gd::readPending(g_dir); reload(); if (!g_pend.empty()) startHelper();
    { const std::wstring r = g_dir + L"resultado.txt"; if (GetFileAttributesW(r.c_str()) != INVALID_FILE_ATTRIBUTES) { try { util::log("ultima troca: %s", gd::readFile(r).c_str()); } catch (const std::exception&) {} DeleteFileW(r.c_str()); } }
    util::log("pronto (ViceHook %06X)", getHookVersion()); toast("abre o menu", keyName());
    if (GetFileAttributesW((g_dir + L"exportar-fotos.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {  // junta as fotos em pacotes, para mandar com o mod
        DeleteFileW((g_dir + L"exportar-fotos.txt").c_str()); try { toast(std::to_string(gd::packPhotos(g_dir)) + " fotos empacotadas"); } catch (const std::exception& e) { util::log("empacotar: %s", e.what()); }
    } else for (auto& f : gd::listFiles(g_dir + L"exportar-*.pak")) DeleteFileW((g_dir + f).c_str());  // sobras da ultima exportacao
    for (;;) {
        try {
        takeLoaded(); std::vector<DWORD> ks; ks.swap(g_keys); for (DWORD k : ks) key(k);
        { static bool dito = false; if (dito != g_open) { dito = g_open; SetEnvironmentVariableW(L"GD_MENU_ABERTO", dito ? L"1" : nullptr); } }  // o GD Teclas fica quieto com o menu aberto
        if (g_open) { blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE); draw(); }
        else drawNote();
        if (g_later) { auto f = std::move(g_later); g_later = nullptr; f(); }
        tickOpts(); vspawn::tickLate(now());
        if (packing && !(packing = pack.step(6)) && pack.made) { g_shot.clear(); for (auto i = ui::tex.begin(); i != ui::tex.end();) i = i->second < 0 ? ui::tex.erase(i) : std::next(i); util::log("%d fotos que vieram com o mod", pack.made); }
        } catch (const std::exception& e) { util::log("erro: %s", e.what()); g_open = false; }
        scriptWait(0);
    }
}
BOOL APIENTRY DllMain(HMODULE m, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) { g_mod = m; DisableThreadLibraryCalls(m); wchar_t p[MAX_PATH] = {}; GetModuleFileNameW(m, p, MAX_PATH); g_dir = p; g_dir.resize(g_dir.find_last_of(L"\\/") + 1); g_dir += L"GD Garage\\"; CreateDirectoryW(g_dir.c_str(), nullptr); scriptRegister(m, scriptMain); keyboardHandlerRegister(onKey); unloadHandlerRegister(m, [] { if (g_back.on) DeleteFileW((g_dir + L"em-andamento.txt").c_str()); g_back.end(false); if (g_held.valid()) dropCar(g_held); if (g_heldPed.valid()) { ENTITY::FREEZE_ENTITY_POSITION(g_heldPed, FALSE); ENTITY::SET_ENTITY_INVINCIBLE(g_heldPed, FALSE); } undoOpts(); }); }
    else if (why == DLL_PROCESS_DETACH) { keyboardHandlerUnregister(onKey); scriptUnregister(m); }
    return TRUE;
}
