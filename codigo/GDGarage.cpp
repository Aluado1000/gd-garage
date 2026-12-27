// GDGarage.asi - menu da garagem para GTA VI (ViceHook 0.24 ou mais novo). GPL-3.0.
// Creditos: Save Garage (NotHGM, GPL-3.0), Kerosene (ACDevkit, MIT), ViceHook, gta6-ps5-to-victory (Noamb15, MIT), alfizari.
#include "saves.hpp"
#include "perf.hpp"
#include "spawn/kerosene.h"
#include "foto.hpp"
#include "pacote.hpp"
#include "registro.hpp"
#include "idioma.hpp"
#include "tunagem.hpp"
#include <deque>
#include <xinput.h>
#include <atomic>
#include <functional>
#include <memory>

// ============================================================ utilidades
constexpr const char* kVersao = "1.9.0";
static HMODULE g_mod; static std::wstring g_dir, g_photos, g_new;  // g_photos: as antigas, por modelo; g_new: as do estudio, uma por opcao do catalogo
namespace util {
std::string fmt(const char* f, ...) { char b[2048]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
// a area sai do comeco da frase ("estudio: ..."); o que nao tem comeco conhecido e "mod"
const char* area(const std::string& s) { static const char* const k[][2] = {{"estudio", "fotos"}, {"garagem", "garagem"}, {"leitura", "save"}, {"lidos", "save"}, {"chamar", "chamar"}, {"performance", "desempenho"}, {"ultima troca", "troca"}, {"Aplicar", "troca"}, {"controle", "controle"}, {"tunagem", "tunagem"}}; for (auto& q : k) if (!s.compare(0, strlen(q[0]), q[0])) return q[1]; return "mod"; }
void log(const char* f, ...) { char b[1900]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); reg::linha(reg::Info, area(b), "", b); }
double now() { return double(GetTickCount64()) / 1000.0; }
}
using util::fmt; using util::now;
// ---- codigos das falhas (iguais em todos os idiomas; aparecem na tela e no log)
// MENU-01 erro inesperado no menu         MENU-02 nao consegui sair da pausa do jogo   MENU-04 a pausa ficou em 1%   MENU-03 nao gravei as opcoes ou os registros
// SAVE-01 nao li o save                   TROCA-20 nao marquei a mudanca               TROCA-21 o Aplicar nao abriu
// TROCA-22 ficha do carro original ilegivel  (TROCA-01 a 19 e SAVE-10 em diante sao do Aplicar)
// CHAMAR-01 modelo nao carregou           CHAMAR-02 o jogo nao criou o carro           CHAMAR-03 o carro de verdade nao estava la
// CHAMAR-04 achei o carro mas nao entrei  CHAMAR-05 garagem sem porta conhecida        CHAMAR-06 o carro sumiu do save
// CHAMAR-07 fora da vaga, e o save nao diz onde
// GARAGEM-01 nao achei onde parar
// FOTO-01 sem trecho livre na pista       FOTO-02 a camera nao ligou                   FOTO-03 algumas fotos falharam   DESEMPENHO-01 pecas recusadas
// TUNAR-01 peca recusada                  TUNAR-02 a tunagem nao apareceu no save      TUNAR-03 falta o tunagem.txt      TUNAR-04 a camera nao ligou
// TUNAR-07 a oficina do jogo nao abriu
static std::string cod(const char* c, const std::string& s) { const char* k = strchr(c, '-'); std::string a(c, k ? size_t(k - c) : strlen(c)); for (char& q : a) q = char(tolower(q)); reg::linha(reg::Erro, a.c_str(), c, idioma::original(s)); return s + " (" + c + ")"; }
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
struct Data { gd::Catalog cat; std::vector<gd::Stored> mine; std::vector<gd::Place> places; std::string save, error; uint64_t time = 0; };
static std::shared_ptr<Data> g_data; static std::shared_ptr<gd::Catalog> g_cat; static std::shared_ptr<Data> g_fresh;
static std::atomic<int> g_load{0};  // 0 parado, 1 lendo, 2 pronto
static DWORD WINAPI loader(LPVOID) {
    auto d = std::make_shared<Data>();
    try {
        if (g_data && !g_data->cat.cars.empty()) d->cat = g_data->cat; else d->cat = gd::loadCatalog(gd::readFile(g_dir + L"catalogo.txt"));
        auto s = gd::findSaves(g_dir); gd::need(!s.empty(), "nao achei os saves deste emulador");
        const gd::Bytes jv = gd::decodeAsav(gd::readFile(s[0].dir + L"0")); d->mine = gd::listStored(jv, d->cat); d->places = gd::listPlaces(jv, d->mine); d->save = s[0].title; d->time = s[0].time;
    } catch (const std::exception& e) { d->error = e.what(); }
    g_fresh = d; g_load = 2; return 0;
}
static void reload() { int z = 0; if (g_load.compare_exchange_strong(z, 1)) { HANDLE h = CreateThread(nullptr, 1 << 20, loader, nullptr, 0, nullptr); if (h) CloseHandle(h); else g_load = 0; } }
static void onLoaded();
static void takeLoaded() { if (g_load == 2) { g_data = g_fresh; g_fresh.reset(); g_load = 0; if (!g_data->error.empty()) reg::linha(reg::Erro, "save", "SAVE-01", g_data->error); else util::log("lidos %zu veiculos guardados e %zu do catalogo", g_data->mine.size(), g_data->cat.cars.size()); onLoaded(); } }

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
        util::log(ok ? "Aplicar aberto pelo Windows: espera o jogo fechar" : "o Windows nao abriu o Aplicar; abrindo direto (pode fechar junto com o jogo)"); if (!ok && !startDirect()) reg::escreve(reg::Erro, "troca", "TROCA-21", "o Aplicar nao abriu: erro %lu", GetLastError());
    }
    busy = false; return 0;
}
static bool startHelper() {
    if (GetFileAttributesW((g_dir + L"GDGarage-Aplicar.exe").c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    HANDLE h = CreateThread(nullptr, 0, helperThread, nullptr, 0, nullptr); if (!h) return startDirect(); CloseHandle(h); return true;
}

// ============================================================ opcoes do carro
struct Opt { bool fuel = false, god = false, repair = false, tyres = false, one = true, inside = false, detail = false, portraits = true; int power = 0, top = 0, lang = 0, combo = 0; } g_o;  // lang: 0 o do jogo, senao 1 + posicao em kLinguas
static const float kPow[] = {1, 1.5f, 2, 3, 5, 10}; static const char* const kPowN[] = {"Original", "1,5x", "2x", "3x", "5x", "10x"};
static const int kTop[] = {0, 10, 20, 40, 60, 100};
static void saveOpts() {
    auto w = [](const wchar_t* k, int v) { WritePrivateProfileStringW(L"opcoes", k, std::to_wstring(v).c_str(), (g_dir + L"GDGarage.ini").c_str()); };
    w(L"gasolina", g_o.fuel); w(L"blindado", g_o.god); w(L"conserto", g_o.repair); w(L"pneus", g_o.tyres); w(L"um_por_vez", g_o.one); w(L"entrar", g_o.inside); w(L"potencia", g_o.power); w(L"velocidade", g_o.top); w(L"registro_detalhado", g_o.detail); w(L"foto_ao_modificar", g_o.portraits); w(L"abrir_controle", g_o.combo);
    WritePrivateProfileStringW(L"idioma", L"lingua", g_o.lang ? gd::wide(idioma::kLinguas[g_o.lang - 1].codigo).c_str() : L"auto", (g_dir + L"GDGarage.ini").c_str());
}
// as combinacoes do controle para abrir o menu: a primeira parte fica apertada, a segunda abre (e nao chega ao jogo)
struct Combo { const char* name; WORD hold, press; };
static const Combo kCombos[] = {{"RB + \u2193", XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_DPAD_DOWN}, {"LB + \u2193", XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_DPAD_DOWN}, {"L3 + R3", XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB}, {"LB + RB", XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER}, {"", 0, 0}};
constexpr int kComboN = int(sizeof kCombos / sizeof kCombos[0]);
static int g_gameLang = -1;  // o idioma do jogo, em kLinguas
static int langNow() { return g_o.lang ? g_o.lang - 1 : g_gameLang >= 0 ? g_gameLang : idioma::porCodigo("en"); }
static void setFonts(const std::string& code);
static void loadLang() {
    auto read = [](const char* c) { try { return idioma::ler(gd::readFile(g_dir + L"idiomas\\" + gd::wide(c) + L".txt")); } catch (const std::exception&) { reg::escreve(reg::Aviso, "menu", "", "sem o arquivo do idioma %s", c); return idioma::Textos{}; } };
    const std::string c = idioma::kLinguas[langNow()].codigo; idioma::atual() = read(c.c_str()); if (c == "pt") idioma::reserva().clear(); else idioma::reserva() = read("en");
    WritePrivateProfileStringW(L"idioma", L"atual", gd::wide(c).c_str(), (g_dir + L"GDGarage.ini").c_str()); setFonts(c); util::log("idioma do menu: %s", c.c_str());  // o Aplicar le "atual"
}
static int g_key = VK_DELETE; static std::string keyName() { return g_key == VK_DELETE ? "Delete" : g_key == VK_HOME ? "Home" : g_key == VK_END ? "End" : fmt("F%d", g_key - VK_F1 + 1); }
static void loadOpts() {
    const std::wstring f = g_dir + L"GDGarage.ini"; auto r = [&](const wchar_t* k, int d) { return int(GetPrivateProfileIntW(L"opcoes", k, d, f.c_str())); };
    g_o.fuel = r(L"gasolina", 0); g_o.god = r(L"blindado", 0); g_o.repair = r(L"conserto", 0); g_o.tyres = r(L"pneus", 0); g_o.one = r(L"um_por_vez", 1); g_o.inside = r(L"entrar", 0);
    g_o.power = std::clamp(r(L"potencia", 0), 0, 5); g_o.top = std::clamp(r(L"velocidade", 0), 0, 5); g_o.detail = r(L"registro_detalhado", 0); g_o.portraits = r(L"foto_ao_modificar", 1); g_o.combo = std::clamp(r(L"abrir_controle", 0), 0, kComboN - 1); reg::detalhe(g_o.detail);
    wchar_t b[MAX_PATH] = {}; GetPrivateProfileStringW(L"idioma", L"lingua", L"auto", b, 32, f.c_str()); g_o.lang = idioma::porCodigo(gd::utf8(b)) + 1; GetPrivateProfileStringW(L"teclas", L"abrir", L"DELETE", b, 32, f.c_str());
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
static Note g_note; static std::deque<Note> g_notes;  // um depois do outro: um aviso novo nao apaga o anterior
static void toast(const std::string& s, const std::string& cap = "") {
    Note n{s, cap, -1}; if (cap.empty() && !n.msg.empty() && n.msg[0] >= 'a' && n.msg[0] <= 'z') n.msg[0] = char(n.msg[0] - 32);
    if (g_notes.size() < 12) g_notes.push_back(n); reg::linha(reg::Info, "aviso", "", idioma::original(s));
}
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
    const uint64_t key = modelKey(model); const Ped p = me(); if (model.empty() || !game::exists(p)) return toast(T("N\u00E3o deu para chamar {0}", name));
    if (!loadModel(key)) return toast(cod("CHAMAR-01", T("{0} n\u00E3o carregou no jogo", name)));
    const Dim d = dims(key); const float hl = std::max(std::fabs(d.a.y), std::fabs(d.b.y));
    const Vehicle in = myCar(); const Entity from = in.valid() ? Entity(in) : Entity(p);
    if (g_o.one && g_lastAny && game::exists(g_last) && g_last != in) { game::deleteEntity(g_last); pause(2); }
    Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(from, Vector3{0, (in.valid() ? 5.f : 2.5f) + hl, 0, 0}); at.z = floorAt(at, ENTITY::GET_ENTITY_COORDS(from, FALSE).z) - d.a.z + 0.25f;
    Vehicle v; const bool ok = makeCar(name, key, at, ENTITY::GET_ENTITY_HEADING(from) + (in.valid() ? 0.f : 1.5708f), &v); freeModel(key);
    if (!ok) return toast(cod("CHAMAR-02", T("O jogo n\u00E3o deixou chamar {0} aqui. Tente num lugar mais aberto", name)));
    g_last = v; g_lastAny = true; g_copies.push_back(v);
    if (!plate.empty()) { std::string s = plate; s.resize(8, ' '); vehiclePlateSet(v, s.c_str()); }
    for (uint64_t n : {0xE0EF4FFB6A7C23C7ull, 0xEF7185CF3B34C7C6ull}) if (has(n)) vh::invoke<void>(n, v, FALSE);  // sem precisar de chave
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1); pause(5); dress(name, v, parts);
    repair(v); if (game::exists(v)) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);
    if (g_o.inside) PED::SET_PED_INTO_VEHICLE(me(), v, -1);
    toast(mine ? T("C\u00F3pia de {0} criada", name) : T("{0} chegou", name));
}

// ============================================================ tela
namespace ui {
float asp = 16.f / 9.f;
const uint32_t kPink = 0xFF4D9DFF, kViolet = 0x9B5CFFFF, kSun = 0xFFB066FF, kText = 0xFFFFFFFF, kDim = 0xC9BFDDFF, kLow = 0x8F84A8FF, kCard = 0x2A1E3FFF;
enum { Bold = 2, Semi = 3, Light = 4 };
int fonts[5] = {0, 1, 2, 3, 4}; float centre = 0.622f;  // chines, japones e coreano usam as fontes do Windows de cada um
void txt(const std::string& s, float x, float y, float size, uint32_t c, int font = Semi, int al = 0) { drawTextFont(s.c_str(), x, y, size, c, al, fonts[font]); }
// texto com o MEIO das letras em cy. A Bahnschrift do jogo desenha as maiusculas com o meio a 0,622 do tamanho (medido num print do jogo)
void mid(const std::string& s, float x, float cy, float size, uint32_t c, int font = Semi, int al = 0) { txt(s, x, cy - centre * size, size, c, font, al); }
bool memoOld = false;
float tw(const std::string& s, float size, int font = Semi) {  // medir texto e caro: cada medida e feita uma vez so
    static std::map<std::string, float> memo; static float at = 0; if (at != asp || memo.size() > 3000 || memoOld) { memoOld = false; memo.clear(); at = asp; }
    std::string k = std::to_string(font) + "|" + std::to_string(int(size * 100000)) + "|" + s; auto f = memo.find(k); if (f != memo.end()) return f->second; const float w = getTextWidthFont(s.c_str(), size, fonts[font]); if (w > 0) memo[k] = w; return w;
}
std::string cut(std::string s, float w, float size, int font = Semi) {
    if (tw(s, size, font) <= w) return s;
    while (!s.empty()) { do s.pop_back(); while (!s.empty() && (uint8_t(s.back()) & 0xC0) == 0x80); if (!s.empty() && uint8_t(s.back()) >= 0xC0) s.pop_back(); if (tw(s + "\u2026", size, font) <= w) break; }
    return s + "\u2026";
}
// em linhas que cabem em w: quebra nos espacos e, em chines e japones, entre quaisquer letras
std::vector<std::string> wrap(const std::string& s, float w, float size, int font = Semi) {
    std::vector<std::string> bits, o; std::string cur; bool gap = false; std::vector<bool> sp;
    auto push = [&] { if (!cur.empty()) { bits.push_back(cur); sp.push_back(gap); cur.clear(); gap = false; } };
    for (size_t i = 0; i < s.size();) { const uint8_t c = uint8_t(s[i]); const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; const std::string q = s.substr(i, n); i += n; if (q == " ") { push(); gap = true; continue; }
        const bool wide = n == 3 && ((c >= 0xE4 && c <= 0xE9) || q.compare(0, 2, "\xE3\x81") == 0 || q.compare(0, 2, "\xE3\x82") == 0 || q.compare(0, 2, "\xE3\x83") == 0); if (wide) push(); cur += q; if (wide && !(s.compare(i, 3, "\xE3\x80\x82") == 0 || s.compare(i, 3, "\xE3\x80\x81") == 0 || s.compare(i, 3, "\xEF\xBC\x8C") == 0)) push(); }
    push(); std::string line; for (size_t i = 0; i < bits.size(); ++i) { const std::string n = line.empty() ? bits[i] : line + (sp[i] ? " " : "") + bits[i]; if (!line.empty() && tw(n, size, font) > w) { o.push_back(line); line = bits[i]; } else line = n; }
    if (!line.empty()) o.push_back(line); return o;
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
    if (t >= 0) drawImage(t, x, y, w, h, 1.f); else { box(x, y, w, h, 0x3A2A55FFu, 0x1E1530FFu, false, 0.010f); mid(T("sem foto"), x + w / 2, y + h / 2, 0.018f, kLow, Semi, 1); }
}
std::string ofOriginal(const std::string& id, const std::string& model);  // a do carro original guardado: a dele, se foi tirada
std::string ofStored(const gd::Stored& s);  // a foto do proprio carro, senao a do modelo
struct Hit { float x, y, w, h; std::function<void(bool)> f; };  // f(true) = clique
std::vector<Hit> hits; void hit(float x, float y, float w, float h, std::function<void(bool)> f) { hits.push_back({x, y, w, h, std::move(f)}); }
}
static void setFonts(const std::string& c) {
    const char* f = c == "ja" ? "Yu Gothic UI" : c == "ko" ? "Malgun Gothic" : c == "zh-hans" ? "Microsoft YaHei UI" : c == "zh-hant" ? "Microsoft JhengHei UI" : nullptr; const int own[5] = {0, 1, 2, 3, 4}; std::copy(own, own + 5, ui::fonts); ui::centre = 0.622f; ui::memoOld = true; if (!f) return;
    const int b = createFont(f, 700, FALSE), s = createFont(f, 600, FALSE), l = createFont(f, 400, FALSE); if (b < 0 || s < 0) return util::log("sem a fonte %s", f); ui::fonts[ui::Bold] = b; ui::fonts[ui::Semi] = s; ui::fonts[ui::Light] = l < 0 ? s : l; ui::centre = 0.665f;
}

// ============================================================ controle: qual aparelho esta em uso e o desenho dos botoes
static bool g_pad = false; static int g_padKind = 1;  // g_pad: o ultimo comando veio do controle. Tipo: 2 e PlayStation
template <class Fn> static Fn hook(const char* n) { return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), n))); }  // funcoes que um ViceHook mais velho pode nao ter
static void useDevice(bool pad) { if (pad) { static const auto kind = hook<decltype(&getPadKind)>("getPadKind"); g_padKind = kind ? kind() : 1; } if (pad != g_pad) { g_pad = pad; reg::linha(reg::Detalhe, "controle", "", pad ? "passou para o controle, tipo " + std::to_string(g_padKind) : "passou para o teclado"); } }
static bool holdPad(uint32_t mask) { static const auto f = hook<decltype(&holdGamePad)>("holdGamePad"); return f && f(g_mod, "GD Garage", mask); }
static std::string btn(const std::string& b) {  // o nome do botao no controle em uso
    if (g_padKind != 2) return b == "VIEW" ? "View" : b; static const char* const k[][2] = {{"A", "\u2715"}, {"B", "\u25CB"}, {"X", "\u25A1"}, {"Y", "\u25B3"}, {"LB", "L1"}, {"RB", "R1"}, {"LT", "L2"}, {"RT", "R2"}, {"VIEW", "Create"}}; for (auto& q : k) if (b == q[0]) return q[1]; return b;
}
static std::string comboName() { std::string s = kCombos[g_o.combo].name; if (g_padKind == 2) for (size_t a; (a = s.find("RB")) != std::string::npos || (a = s.find("LB")) != std::string::npos;) s.replace(a, 2, s[a] == 'R' ? "R1" : "L1"); return s; }
// desenha a tecla ou o botao com o meio em cy; devolve a largura
static float keycap(const std::string& k, const std::string& pad, float x, float cy, float h = 0.030f) {
    using namespace ui; const float fs = h * 0.58f; if (!g_pad || pad.empty()) { const float w = tw(k, fs, Bold) + 0.012f; box(x, cy - h / 2, w, h, 0xFFFFFF26, 0.006f); mid(k, x + w / 2, cy, fs, kText, Bold, 1); return w; }
    const std::string b = btn(pad); const bool face = pad == "A" || pad == "B" || pad == "X" || pad == "Y"; const float w = face ? h / asp : tw(b, fs, Bold) + 0.012f;
    const uint32_t c = g_padKind == 2 ? (pad == "A" ? 0x9FB8FFFF : pad == "B" ? 0xFF8A8AFF : pad == "X" ? 0xF0A0E0FF : 0x7DE8C0FF) : (pad == "A" ? 0x7DE08AFF : pad == "B" ? 0xFF7D7DFF : pad == "X" ? 0x7DB4FFFF : 0xFFD866FF);
    box(x, cy - h / 2, w, h, face ? 0x120B20FFu : 0xFFFFFF26u, face ? h / 2 : 0.006f); if (face) box(x, cy - h / 2, w, h, c, c, false, h / 2, 0.0022f); mid(b, x + w / 2, cy, fs, face ? c : kText, Bold, 1); return w;
}

// ============================================================ estudio de fotos
static const wchar_t* const kShot = L"captura.png"; constexpr float kPart = 0.62f;  // so o meio da tela: o mapa e os avisos ficam de fora
static std::map<std::string, bool> g_shot;  // guardado, para nao perguntar ao disco a cada quadro
static bool shotDone(const std::string& id) { auto f = g_shot.find(id); if (f != g_shot.end()) return f->second; return g_shot[id] = GetFileAttributesW((g_new + gd::wide(id) + L".jpg").c_str()) != INVALID_FILE_ATTRIBUTES; }
static std::vector<DWORD> g_keys;
// ---- as fotos dos carros da pessoa: uma por carro (c + guid), com as pecas e a pintura dele. fotos-meus.txt guarda de que versao do carro e cada uma
struct Mine { uint32_t hash = 0; bool adopt = false, asked = false; uint32_t model = 0; };  // adopt: a foto foi tirada do carro ja modificado, antes de o jogo salvar
static std::map<int64_t, Mine> g_mine; static std::map<std::string, std::string> g_shotPlate;
static std::string mineId(int64_t guid) { char b[24]; snprintf(b, sizeof b, "c%016llx", (unsigned long long)guid); return b; }
static uint32_t partsHash(std::vector<uint32_t> p) { std::sort(p.begin(), p.end()); uint32_t h = 2166136261u; for (uint32_t w : p) for (int i = 0; i < 4; ++i) h = (h ^ (w >> (8 * i) & 0xFF)) * 16777619u; return h ? h : 1; }
static void readMine() { g_mine.clear(); try { for (auto& l : gd::split(gd::readFile(g_dir + L"fotos-meus.txt"), '\n')) { auto f = gd::split(l, '|'); if (f.size() >= 4) g_mine[strtoll(f[0].c_str(), nullptr, 10)] = {gd::hx(f[1]), f[2] == "1", f[3] == "1", f.size() > 4 ? gd::hx(f[4]) : 0}; } } catch (const std::exception&) {} }  // sem o arquivo: nenhuma ainda
static void writeMine() { std::string s; for (auto& m : g_mine) s += std::to_string(m.first) + "|" + gd::hex8(m.second.hash) + "|" + (m.second.adopt ? "1" : "0") + "|" + (m.second.asked ? "1" : "0") + "|" + gd::hex8(m.second.model) + "|\n"; try { gd::writeFile(g_dir + L"fotos-meus.txt", s); } catch (const std::exception& e) { reg::linha(reg::Aviso, "fotos", "", std::string("fotos-meus.txt: ") + e.what()); } }
// o jogo pode dar o numero de um carro a outro, por exemplo ao carregar um save antigo: a foto so vale se for do mesmo modelo
static bool mineShot(const gd::Stored& s) { if (!shotDone(mineId(s.guid))) return false; auto f = g_mine.find(s.guid); return f == g_mine.end() || !f->second.model || f->second.model == s.model; }
static bool inPound(const gd::Stored& s) { return s.where == "Apreendido" || s.where.find("mpound") != std::string::npos; }  // os patios da policia vem no catalogo como garagens ("... Police Impound", "property_impound_...")
static bool mineFresh(const gd::Stored& s) { if (!mineShot(s)) return false; auto f = g_mine.find(s.guid); return f != g_mine.end() && (f->second.adopt || f->second.hash == partsHash(s.parts)); }
std::string ui::ofStored(const gd::Stored& s) { return mineShot(s) ? mineId(s.guid) + "/" + s.modelName : ofModel(s.model, s.modelName); }
static gd::Car asCar(const gd::Stored& s) {  // o carro guardado do jeito que o estudio pede: so importam o modelo e as pecas
    gd::Car c; c.id = mineId(s.guid); c.label = s.name; c.model = s.modelName; c.hash = s.model; if (g_data) for (auto& q : g_data->cat.cars) if (q.hash == s.model) { c.cat = q.cat; break; }
    c.raw.assign(54 + 4 * s.parts.size(), 0); c.raw[38] = char(s.parts.size()); c.raw[39] = char(s.parts.size() >> 8); if (!s.parts.empty()) memcpy(&c.raw[42], s.parts.data(), 4 * s.parts.size()); g_shotPlate[c.id] = s.plate; return c;
}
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
    // foto rapida na rua: o que esta perto fica invisivel ate a foto sair, para nada tapar o carro. Nao apaga ninguem
    void clearView(const Vehicle& v, float r) {
        static Entity buf[1200]; const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE);
        for (int kind : {VH_WORLD_VEHICLES, VH_WORLD_PEDS}) { const int n = std::min(worldGetAll(kind, buf, 1200), 1200); for (int i = 0; i < n; ++i) { Entity e = buf[i]; if (!game::exists(e) || e == v || e == me() || !ENTITY::IS_ENTITY_VISIBLE(e)) continue; const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE); if (std::hypot(q.x - c.x, q.y - c.y) < r) { ENTITY::SET_ENTITY_VISIBLE(e, FALSE); hidden.push_back(e); } } }
    }
    void unhide() { for (auto& e : hidden) if (game::exists(e)) ENTITY::SET_ENTITY_VISIBLE(e, TRUE); hidden.clear(); }
    std::string line; bool quiet = false, stop = false; int cam = -1; bool deg = false, sure = false; Vector3 cp{}, mid{}; float yaw = 0, pitch = 0; static constexpr float fov = 40.f; float lens = fov;
    void hold() {  // tudo parado: sem transito, sem gente, sem camera do jogo
        blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE);
        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f); VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f); VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f); PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f); PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f); if (has(0x1DF591DA54F2AAC0ull)) vh::invoke<void>(0x1DF591DA54F2AAC0ull, 0.f); sweep();
        for (DWORD k : g_keys) if (k == VK_BACK || k == VK_ESCAPE || k == VK_GAMEPAD_B || int(k) == g_key) stop = true; g_keys.clear();
        if (!quiet) { ui::box(0.33f, 0.915f, 0.34f, 0.048f, 0x140D20E8, 0.012f); ui::mid(line, 0.5f, 0.939f, 0.0205f, ui::kText, ui::Semi, 1); }
        scriptWait(0);
    }
    void wait(double s) { for (const double t = now() + s; now() < t && !stop;) hold(); }
    void aim() { CAM::SET_CAM_COORD(cam, cp, FALSE); const float k = deg ? 57.2957795f : 1.f; CAM::SET_CAM_ROT(cam, Vector3{pitch * k, 0, yaw * k, 0}, 2, FALSE); CAM::SET_CAM_FOV(cam, lens); }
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
    // o carro inteiro cabe na foto, seja qual for o tamanho: a distancia sai dos 8 cantos da caixa dele. turn: de que lado dele fica a camera
    void frame(const Vehicle& v, const Dim& d, float ground, float turn, float el = 0.21f) {
        const float rad = .5f * std::sqrt(d.len() * d.len() + d.wid() * d.wid() + d.hgt() * d.hgt());
        const Vector3 o = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float h = ENTITY::GET_ENTITY_HEADING(v), ch = std::cos(h), sh = std::sin(h); auto world = [&](float x, float y, float z) { return Vector3{o.x + x * ch - y * sh, o.y + x * sh + y * ch, o.z + z, 0}; };
        mid = world((d.a.x + d.b.x) / 2, (d.a.y + d.b.y) / 2, (d.a.z + d.b.z) / 2); const float a = h + turn, dx = -std::sin(a) * std::cos(el), dy = std::cos(a) * std::cos(el), dz = std::sin(el);
        yaw = std::atan2(dx, -dy); pitch = -el; const Vector3 f{-dx, -dy, -dz, 0}, r{std::cos(yaw), std::sin(yaw), 0, 0}, u{r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x, 0};
        const float tv = std::tan(fov * .5f * 0.0174532925f) * kPart * 0.90f, th = tv * 16.f / 9.f; float dist = std::max(1.5f, rad / tv); Vector3 aimAt = mid;
        for (int it = 0; it < 14; ++it) {  // projeta os 8 cantos, centraliza e chega o mais perto que cabe
            cp = {aimAt.x + dx * dist, aimAt.y + dy * dist, aimAt.z + dz * dist, 0}; float x0 = 9, x1 = -9, y0 = 9, y1 = -9; bool behind = false;
            for (int q = 0; q < 8; ++q) { const Vector3 w = world(q & 1 ? d.b.x : d.a.x, q & 2 ? d.b.y : d.a.y, q & 4 ? d.b.z : d.a.z); const float ex = w.x - cp.x, ey = w.y - cp.y, ez = w.z - cp.z, F = ex * f.x + ey * f.y + ez * f.z; if (F < 0.2f) { behind = true; break; } const float X = (ex * r.x + ey * r.y) / F, Y = (ex * u.x + ey * u.y + ez * u.z) / F; x0 = std::min(x0, X); x1 = std::max(x1, X); y0 = std::min(y0, Y); y1 = std::max(y1, Y); }
            if (behind) { dist *= 1.5f; continue; } const float ox = (x0 + x1) / 2 * dist, oy = (y0 + y1) / 2 * dist; aimAt = {aimAt.x + r.x * ox + u.x * oy, aimAt.y + r.y * ox + u.y * oy, aimAt.z + u.z * oy, 0}; dist = std::max(1.0f, dist * std::max((x1 - x0) / 2 / th, (y1 - y0) / 2 / tv));
        }
        cp = {aimAt.x + dx * dist, aimAt.y + dy * dist, aimAt.z + dz * dist, 0}; mid = aimAt; const float low = floorAt(cp, ground + 1.f) + 0.35f; if (cp.z < low) { cp.z = low; pitch = std::atan2(mid.z - cp.z, std::hypot(mid.x - cp.x, mid.y - cp.y)); }
    }
    bool snap(const std::string& id) {
        const std::wstring out = g_new + gd::wide(id) + L".jpg", png = g_new + kShot; static bool direct = true; quiet = true; ui::forget(id); wait(0.25);  // o menu mantem a foto antiga aberta: solta, senao a nova nao entra no lugar
        bool ok = false;
        if (direct && !stop) {
            const int q = captureScreen(gd::utf8(png).c_str(), FALSE); int st = q > 0 ? 0 : -1; for (const double t = now() + 6; q > 0 && !st && now() < t;) { hold(); st = captureScreenState(q); }
            ok = st == 1 && foto::fromPng(png, kPart, out); DeleteFileW(png.c_str()); if (st != 1 && !stop) { direct = false; util::log("estudio: captura direta indisponivel, usando a tela"); }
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
        s.line = looked ? T("Procurando o trecho mais aberto da pista\u2026") : T("Indo para a pista do aeroporto\u2026"); const float x = bx + t[0], y = by + t[1]; float z = 0; s.mine = Vector3{x, y, 0, 0}; if (!land(s, p, x, y, &z)) { if (s.stop) return false; continue; } ++looked; if (z < 0.5f) continue;
        for (int i = 0; i < 24; ++i) { const float a = float(i) * 0.2617994f, front = openTo(x, y, z, a, 90), cam = openTo(x, y, z, a + 3.14159265f + 0.70f, 130), sc = front + cam; if (sc > best.score) best = {x, y, z, a, sc}; if (i % 6 == 5) s.hold(); }
        util::log("estudio: pista %.0f, %.0f, chao %.1f, espaco livre %.0f m", x, y, z, best.score); if (best.score >= 200) break;
    }
    if (best.score < 60) return false;
    float z = 0; if (!land(s, p, best.x, best.y, &z)) return false; put(p, Vector3{best.x, best.y, z + 1.f, 0}); ENTITY::SET_ENTITY_HEADING(p, best.a); s.mine = Vector3{best.x, best.y, z, 0}; s.sweepAt = 0; s.line = T("Esvaziando a pista\u2026"); s.wait(4); return !s.stop;
}
// tudo o que precisa ser devolvido. Serve para o fim normal e para o Insert no meio das fotos
struct Back {
    bool on = false; Ped p; Vector3 at{}; float head = 0; Studio* s = nullptr; Sky sky;
    void begin(Studio& st, const Ped& me_) { p = me_; at = ENTITY::GET_ENTITY_COORDS(p, FALSE); head = ENTITY::GET_ENTITY_HEADING(p); s = &st; on = true; sky.sunny(); police(p, true); ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); ENTITY::SET_ENTITY_VISIBLE(p, FALSE); ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE); }
    void end(bool calm) {
        if (!on) return; on = false; s->drop(); STREAMING::CLEAR_FOCUS(); if (game::exists(s->star)) game::deleteEntity(s->star); s->unhide();
        if (s->airport) {
            s->airport = false; put(p, at); ENTITY::SET_ENTITY_HEADING(p, head);
            if (calm) { s->stop = false; s->line = T("Voltando para onde voc\u00EA estava\u2026"); const double t = now(); while (now() - t < 1.5 || (now() - t < 12 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(p))) { put(p, at); STREAMING::REQUEST_COLLISION_AT_COORD(at); s->hold(); } ENTITY::SET_ENTITY_HEADING(p, head); }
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
    const Ped p = me(); if (!game::exists(p)) return; if (myCar().valid()) return toast(T("Saia do carro antes de tirar as fotos"));
    if (todo.empty()) return toast(T("Todas as fotos j\u00E1 foram tiradas"));
    if (g_lastAny && game::exists(g_last)) game::deleteEntity(g_last);
    Studio s; s.airport = airport; g_back.begin(s, p); std::string fail;
    if (airport && !toRunway(s, p)) { const bool st = s.stop; g_back.end(true); g_keys.clear(); return toast(st ? T("Fotos canceladas") : cod("FOTO-01", T("N\u00E3o achei um trecho livre na pista. Escolha tirar onde voc\u00EA est\u00E1"))); }
    const Vector3 my = ENTITY::GET_ENTITY_COORDS(p, FALSE); const float face = ENTITY::GET_ENTITY_HEADING(p), fx = -std::sin(face), fy = std::cos(face), ground = floorAt(my, my.z);
    int done = 0, bad = 0, row = 0; bool noCam = false; const double t0 = now(); util::log("estudio: %zu fotos", todo.size());
    for (size_t i = 0; i < todo.size() && !s.stop && !noCam; ++i) {
        const gd::Car& c = todo[i]; std::string left; if (i >= 5) left = "  \u2022  " + T("faltam uns {0} min", int((now() - t0) / double(i) * double(todo.size() - i) / 60 + .99));
        s.line = T("Foto {0} de {1}", i + 1, todo.size()) + left + "  \u2022  " + T("{0} para parar", g_pad ? btn("B") : std::string("Backspace")); s.hold();
        bool ok = false; Vehicle v; const uint64_t key = modelKey(c.model); const auto fall = g_falls.find(c.id); const bool bare = fall != g_falls.end() && fall->second >= 2; mark(c.id); util::log("estudio: %zu de %zu: %s", i + 1, todo.size(), c.label.c_str()); if (i && i % 40 == 0) { s.line = T("Respirando um pouco\u2026"); STREAMING::CLEAR_FOCUS(); s.wait(4); }
        try {
            if (loadModel(key)) {
                const Dim d = dims(key); const float rad = .5f * std::sqrt(d.len() * d.len() + d.wid() * d.wid() + d.hgt() * d.hgt()), ahead = rad + 3.f; Vector3 at{my.x + fx * ahead, my.y + fy * ahead, 0, 0}; at.z = floorAt(at, ground + 1.f) - d.a.z + 0.05f;
                if (makeCar(c.label, key, at, face + 3.14159265f, &v)) {
                    s.star = v;
                    const bool two = c.cat == 9 || c.cat == 10; if (two) ENTITY::FREEZE_ENTITY_POSITION(v, TRUE); else VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);  // moto nao pode cair
                    s.hold(); s.hold(); util::log("estudio: %s criado", c.label.c_str()); if (!bare) dress(c.label, v, gd::words(c.raw)); if (const auto pl = g_shotPlate.find(c.id); pl != g_shotPlate.end() && !pl->second.empty()) { std::string q = pl->second; q.resize(8, ' '); vehiclePlateSet(v, q.c_str()); } VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f); s.wait(0.2); ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
                    s.frame(v, d, ground, 0.70f);
                    STREAMING::SET_FOCUS_POS_AND_VEL(s.mid, Vector3{});
                    if (!s.look()) noCam = !s.stop; else { s.wait(i ? 1.2 : 3.0); for (int k = 0; k < 4 && !s.there() && !s.stop; ++k) { s.aim(); s.wait(0.3); } if (s.there() && !s.stop) ok = s.snap(c.id); else if (!s.stop) util::log("estudio: %s: a camera saiu do lugar, foto descartada", c.label.c_str()); }
                } else util::log("estudio: o jogo nao criou %s", c.label.c_str());
                freeModel(key);
            } else util::log("estudio: %s nao carregou", c.label.c_str());
        } catch (const std::exception& e) { util::log("estudio: %s: %s", c.label.c_str(), e.what()); }
        const bool air = c.cat >= 12 && c.cat <= 14; auto beat = [&](double t) { const bool st = s.stop; s.stop = false; s.wait(t); s.stop = s.stop || st; };  // militares, avioes e helicopteros: o jogo caiu trocando um pelo outro rapido demais
        if (game::exists(v)) { ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); if (air) { VEHICLE::SET_VEHICLE_ENGINE_ON(v, FALSE, TRUE, FALSE); beat(0.3); } util::log("estudio: tirando %s", c.label.c_str()); game::deleteEntity(v); beat(air ? 1.0 : 0.1); } s.star = Vehicle{};
        if (ok) { ++done; row = 0; g_shot[c.id] = true; ui::forget(c.id); if (c.id[0] == 'c') { auto& m = g_mine[int64_t(strtoull(c.id.c_str() + 1, nullptr, 16))]; m.hash = partsHash(gd::words(c.raw)); m.model = c.hash; m.adopt = false; m.asked = true; writeMine(); } } else if (!s.stop) { ++bad; if (++row >= 12) break; }  // 12 seguidas falhando: algo esta errado, melhor parar
    }
    DeleteFileW((g_dir + L"em-andamento.txt").c_str()); const bool halt = s.stop; g_back.end(true); s.stop = halt;
    g_keys.clear(); if (noCam) return toast(cod("FOTO-02", T("A c\u00E2mera n\u00E3o ligou, ent\u00E3o nenhuma foto foi tirada")));
    std::string m = done == 1 ? T("1 foto nova") : T("{0} fotos novas", done); if (bad) m += ". " + cod("FOTO-03", T("{0} n\u00E3o deram certo", bad)); if (s.stop || row >= 12) m += ". " + T("Parei no meio: mande tirar as que faltam para continuar"); toast(m);
}
// ---- a foto nova quando o carro muda: o carro de verdade, onde ele estiver, assim que ele para depois de sair da oficina ou do Pay 'n' Spray.
// So le as pecas do carro que voce dirige, a cada 2 s. Nao cria outro carro nem leva voce para outro lugar
static bool isCopy(const Vehicle& v); static float likeness(const Vehicle& v, const std::vector<uint32_t>& want);
static struct Watch { Vehicle v; gd::Stored car; bool mine = false, dirty = false; uint32_t hash = 0; double next = 0, since = 0, out = 0, tries = 0; } g_w;
static uint32_t liveHash(const Vehicle& v) { std::vector<uint32_t> c(1024); const int n = std::clamp(getVehicleParts(v, c.data(), 1024), 0, 1024); c.resize(size_t(n)); return n < 20 ? 0 : partsHash(c); }
static void portrait(const Vehicle& v, const gd::Stored& car) {
    const Ped p = me(); const Dim d = dims(modelKey(car.modelName)); const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float g = floorAt(c, c.z), h = ENTITY::GET_ENTITY_HEADING(v); Studio s; g_back.begin(s, p); ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
    float turn = 0.70f, best = -1; for (float q : {0.70f, -0.70f, 2.44f, -2.44f}) { const float o = openTo(c.x, c.y, g, h + q, 18); if (o > best + 3) { best = o; turn = q; } }  // o lado mais aberto, de preferencia a frente
    s.line = T("Tirando a foto nova do seu {0}\u2026", car.name); s.frame(v, d, g, turn); s.clearView(v, 25); bool ok = false; const char* why = "sem camera"; if (s.look()) { s.wait(0.9); why = s.there() ? "captura" : "camera fora do lugar"; if (s.there() && !s.stop) ok = s.snap(mineId(car.guid)); }
    const bool halt = s.stop; s.unhide(); if (game::exists(v)) ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); g_back.end(true); g_keys.clear(); util::log("estudio: foto do carro modificado %s: %s", car.name.c_str(), ok ? "pronta" : halt ? "cancelada" : why);
    if (ok) { const std::string id = mineId(car.guid); g_shot[id] = true; ui::forget(id); auto& m = g_mine[car.guid]; m.hash = partsHash(car.parts); m.model = car.model; m.adopt = true; m.asked = true; writeMine(); toast(T("Foto nova do seu {0}", car.name)); }
}
static void tickPortrait() {
    const double t = now(); if (t < g_w.next || !g_o.portraits || !g_data) return; g_w.next = t + 2; const Vehicle v = myCar();
    if (v.valid() && v != g_w.v) {  // entrou num carro: e um dos guardados?
        g_w = {}; g_w.next = t + 2; g_w.v = v; if (isCopy(v)) return; const uint64_t k = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); float top = 0.75f; for (auto& s : g_data->mine) if (modelKey(s.modelName) == k) { const float l = likeness(v, s.parts); if (l > top) { top = l; g_w.car = s; g_w.mine = true; } } if (g_w.mine) g_w.hash = liveHash(v); return;
    }
    if (!g_w.mine || !game::exists(g_w.v)) return;
    { const uint32_t h = liveHash(g_w.v); if (h && g_w.hash && h != g_w.hash) { g_w.dirty = true; g_w.since = t; util::log("estudio: %s foi modificado", g_w.car.name.c_str()); } if (h) g_w.hash = h; }
    if (!g_w.dirty) return; if (INTERIOR::GET_INTERIOR_FROM_ENTITY(g_w.v)) { g_w.out = 0; return; } if (g_w.out == 0) g_w.out = t;
    const Ped p = me(); const Vector3 a = ENTITY::GET_ENTITY_COORDS(p, FALSE), b = ENTITY::GET_ENTITY_COORDS(g_w.v, FALSE); if (std::hypot(a.x - b.x, a.y - b.y) > 60) { g_w.dirty = false; return; }  // foi embora sem parar: o menu oferece a foto depois
    if (t - g_w.since < 4 || t - g_w.out < 3 || ENTITY::GET_ENTITY_SPEED(g_w.v) > 0.6f || PLAYER::GET_PLAYER_WANTED_LEVEL(p) > 0) return;
    g_w.dirty = false; portrait(g_w.v, g_w.car);
}

enum Tab { TMine, TCat, TOpt, TPend, TCount };
static void drawNote(); static void screenShape();
static bool g_tuning = false; static void tune(); static void tuneStored(const gd::Stored& s); static void tuneMove(int dx, int dy); static void checkTunes();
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
    const Vehicle v = myCar(); if (!v.valid()) return toast(T("Entre no carro que voc\u00EA quer guardar"));
    const Vector3 home = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float hh = ENTITY::GET_ENTITY_HEADING(v);
    g_going = T("Indo para {0}\u2026", d.name); util::log("garagem %s: saindo", d.name); g_held = v; ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
    float x = d.px, y = d.py, g = 0; auto face = [&] { return std::atan2(-(d.x - x), d.y - y); };
    bool ok = holdCar(v, x, y, d.pz, 3.f, face(), 1.5, 20, &g);
    if (!ok && myCar() == v) { Vector3 n{}; const bool r = nodeNear(Vector3{d.px, d.py, d.pz, 0}, &n); util::log("garagem %s: sem chao no ponto; rua mais perto %d em %.0f, %.0f, %.0f", d.name, int(r), n.x, n.y, n.z); if (r && std::hypot(n.x - d.x, n.y - d.y) < 90) { x = n.x; y = n.y; ok = holdCar(v, x, y, n.z, 3.f, face(), 0.5, 8, &g); } }
    if (!game::exists(v)) { g_held = Vehicle{}; return; }
    if (!ok) {  // nao achou chao: volta para onde estava
        util::log("garagem %s: sem lugar para parar", d.name); const double t0 = now(); while (now() - t0 < 1 || (now() - t0 < 12 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(v))) { if (!game::exists(v)) break; putCar(v, home, hh); cover(); scriptWait(0); }
        dropCar(v); return toast(cod("GARAGEM-01", T("N\u00E3o achei onde parar em {0}. Voc\u00EA voltou para onde estava", d.name)));
    }
    for (const double t0 = now(); now() - t0 < 5 && someoneAt(v, x, y, g);) { putCar(v, Vector3{x, y, g + 4.f, 0}, face()); cover(); scriptWait(0); }  // espera o carro que esta passando
    landCar(v, x, y, g, face());
    util::log("garagem %s: parado em %.1f, %.1f, %.1f, a %.0f m da porta", d.name, x, y, g, std::hypot(x - d.x, y - d.y));
    toast(take.empty() ? T("Chegou em {0}. Entre com o carro na garagem: ele fica guardado", d.name) : T("Chegou em {0}. Entre com o carro na garagem: ele fica guardado e {1} vem para a sua m\u00E3o", d.name, take));
}

// ============================================================ chamar o carro de verdade (o que aparece no mapa)
static float likeness(const Vehicle& v, const std::vector<uint32_t>& want) {
    std::vector<uint32_t> cur(1024); const int n = std::clamp(getVehicleParts(v, cur.data(), 1024), 0, 1024); const std::set<uint32_t> a(cur.begin(), cur.begin() + n), b(want.begin(), want.end()); if (a.empty() || b.empty()) return 0; size_t k = 0; for (uint32_t w : b) k += a.count(w); return float(k) / float(std::max(a.size(), b.size()));
}
static Vehicle findReal(const gd::Stored& s, bool tell) {
    const uint64_t key = modelKey(s.modelName); Vehicle best; float top = 0; int same = 0;
    for (auto& v : cars()) { if (isCopy(v) || vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v) != key) continue; ++same; const float l = likeness(v, s.parts); if (tell) { const Vector3 q = ENTITY::GET_ENTITY_COORDS(v, FALSE); util::log("%s: um igual em %.0f, %.0f, %.0f, %s, %.0f%% parecido", s.name.c_str(), q.x, q.y, q.z, INTERIOR::GET_INTERIOR_FROM_ENTITY(v) ? "num interior" : "na rua", l * 100); } if (l > top) { top = l; best = v; } }
    if (tell || top >= 0.8f) util::log("%s de verdade: %d do mesmo modelo por perto, o mais parecido %.0f%%", s.name.c_str(), same, top * 100); return top >= 0.8f ? best : Vehicle{};
}
// Traz o carro de verdade, nunca uma copia. Na rua: o que o mapa mostra. Guardado: o carro parado la dentro existe quando voce chega perto da porta;
// o menu entra nele e volta, e e o proprio jogo que marca a vaga como livre (conferido no save: continua um carro so, com as mesmas pecas)
static int64_t g_pulled = 0; static std::string g_pulledName; static uint64_t g_pulledAt = 0;  // tirado da garagem agora ha pouco: conferido no save seguinte
static void callReal(const gd::Stored& s) {
    // carro que ainda nao e da pessoa (roubado, do jogo): se sair da vaga pelo menu, o jogo o tira do save. Visto na pratica com um '32 Hustler
    if (!s.owned) return toast(T("{0} ainda n\u00E3o \u00E9 seu de vez. Se sair da garagem pelo menu, o jogo para de guardar ele", s.name));
    const Ped p = me(); if (!game::exists(p)) return; const Vehicle in = myCar(); Vehicle v = findReal(s, true);
    if (v.valid() && v == in) return toast(T("Voc\u00EA j\u00E1 est\u00E1 nele"));
    if (v.valid() && VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1).valid() && game::exists(VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1))) return toast(T("Tem algu\u00E9m dirigindo {0} agora", s.name));
    if (v.valid() && !INTERIOR::GET_INTERIOR_FROM_ENTITY(v)) {  // o jogo ja tem ele carregado: vem direto para a sua frente
        const Dim d = dims(modelKey(s.modelName)); const Entity from = in.valid() ? Entity(in) : Entity(p); const float hl = std::max(std::fabs(d.a.y), std::fabs(d.b.y));
        Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(from, Vector3{0, (in.valid() ? 5.f : 2.5f) + hl, 0, 0}); at.z = floorAt(at, ENTITY::GET_ENTITY_COORDS(from, FALSE).z) - d.a.z + 0.25f;
        ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); putCar(v, at, ENTITY::GET_ENTITY_HEADING(from) + (in.valid() ? 0.f : 1.5708f)); ENTITY::SET_ENTITY_VELOCITY(v, Vector3{0, 0, 0, 0}); pause(3); VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);
        if (g_o.inside && !in.valid()) PED::SET_PED_INTO_VEHICLE(p, v, -1); return toast(T("{0} chegou", s.name));
    }
    struct Where { float x, y, z; const char* what; }; std::vector<Where> spots; const gd::Door* door = nullptr; if (s.spot >= 0) for (auto& d : gd::kDoors) if (d.id == s.property) door = &d;
    if (door && !s.out) spots.push_back({door->x, door->y, door->z + 1.f, "garagem"}); if (s.hasPos) spots.push_back({s.x, s.y, s.z + 12.f, "rua"}); if (door && s.out) spots.push_back({door->x, door->y, door->z + 1.f, "garagem"});
    if (spots.empty()) return toast(s.spot >= 0 && !door ? cod("CHAMAR-05", T("Ainda n\u00E3o sei onde fica a porta da garagem de {0}", s.name)) : T("O jogo n\u00E3o marcou onde est\u00E1 {0}. Salve o jogo e tente de novo", s.name));
    if (in.valid()) return toast(T("{0} est\u00E1 longe. Saia deste carro e chame de novo", s.name));
    // longe: voce vai ate onde ele esta, entra nele e volta com ele. A tela fica coberta
    const bool hush = PLAYER::GET_PLAYER_WANTED_LEVEL(p) == 0; if (hush) police(p, true);  // aparecer dentro da garagem nao pode chamar a policia. Quem ja era procurado continua
    struct Hush { Ped p; bool on; ~Hush() { if (on && game::exists(p)) police(p, false); } } hushed{p, hush};
    const Vector3 home = ENTITY::GET_ENTITY_COORDS(p, FALSE); const float hh = ENTITY::GET_ENTITY_HEADING(p); g_going = T("Buscando o seu {0}\u2026", s.name); g_heldPed = p; ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE); const char* from = "";
    const bool lost = s.out && !s.hasPos;  // o save diz que ele saiu da vaga, mas nao onde esta (visto num carro que foi apreendido): uma olhada rapida na garagem e so
    for (auto& w : spots) { double look = now() + 0.8; for (const double t0 = now(); now() - t0 < (lost ? 8 : 18) && !v.valid();) { put(p, Vector3{w.x, w.y, w.z, 0}); STREAMING::REQUEST_COLLISION_AT_COORD(Vector3{w.x, w.y, w.z, 0}); if (now() > look) { look = now() + 0.5; v = findReal(s, false); } cover(); scriptWait(0); } if (v.valid()) { from = w.what; break; } }
    bool failed = false; if (v.valid()) {
        ENTITY::FREEZE_ENTITY_POSITION(p, FALSE); PED::SET_PED_INTO_VEHICLE(p, v, -1); for (const double t0 = now(); now() - t0 < 3 && myCar() != v;) { cover(); scriptWait(0); }
        if (myCar() == v) {
            for (const double t0 = now(); now() - t0 < 1.0;) { cover(); scriptWait(0); }  // o jogo percebe que o carro e o seu, antes de ele sair da vaga
            float g = 0; g_held = v; ENTITY::FREEZE_ENTITY_POSITION(v, TRUE); const bool ok = holdCar(v, home.x, home.y, home.z - 1.f, 3.f, hh, 1.0, 15, &g); landCar(v, home.x, home.y, ok ? g : home.z - 1.f, hh); ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE); g_heldPed = Ped{}; util::log("chamar %s de verdade: trazido da %s", s.name.c_str(), from);
            if (*from == 'g') { g_pulled = s.guid; g_pulledName = s.name; g_pulledAt = g_data ? g_data->time : 0; }
            return toast(*from == 'g' ? T("{0} saiu da garagem e chegou, com voc\u00EA dentro", s.name) : T("{0} chegou, com voc\u00EA dentro", s.name));
        }
        failed = true;
    }
    findReal(s, true); ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); for (const double t0 = now(); now() - t0 < 1.5 || (now() - t0 < 12 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(p));) { put(p, home); STREAMING::REQUEST_COLLISION_AT_COORD(home); cover(); scriptWait(0); }
    ENTITY::SET_ENTITY_HEADING(p, hh); ENTITY::FREEZE_ENTITY_POSITION(p, FALSE); ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE); g_heldPed = Ped{};
    toast(failed ? cod("CHAMAR-04", T("Achei {0}, mas n\u00E3o consegui entrar nele", s.name)) : lost ? cod("CHAMAR-07", T("O jogo n\u00E3o marcou onde est\u00E1 {0}. Salve o jogo e tente de novo", s.name)) : cod("CHAMAR-03", T("{0} n\u00E3o estava onde o \u00FAltimo save marcou. Salve o jogo e tente de novo", s.name)));
}

// ============================================================ performance no talo: so motor, cambio, turbo e nitro
static void maxPerf() {
    const Vehicle v = myCar(); if (!v.valid()) return toast(T("Entre num carro primeiro")); const uint64_t k = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); const gd::Perf* f = nullptr;
    if (g_data) for (auto& q : g_data->cat.models) if (modelKey(q.second.first) == k) for (auto& e : gd::kPerf) if (e.model == q.first) f = &e;
    if (!f) return toast(T("O jogo n\u00E3o tem pe\u00E7as de performance para este ve\u00EDculo"));
    auto have = [&] { std::vector<uint32_t> c(1024); const int n = std::clamp(getVehicleParts(v, c.data(), 1024), 0, 1024); return std::set<uint32_t>(c.begin(), c.begin() + n); }; const auto before = have();
    // disco de freio: padrao, esportivo 1 e esportivo 2. So troca em quem ja usa um destes, para nao por disco de carro em moto ou caminhao
    constexpr uint32_t kDisc[3] = {0xabafccff, 0x615dd057, 0x752077dc}; const bool disc = before.count(kDisc[0]) || before.count(kDisc[1]) || before.count(kDisc[2]);
    const uint32_t want[5] = {f->engine, f->gearbox, f->turbo, f->boost, disc ? kDisc[2] : 0}; static const char* const n[5] = {N_("motor"), N_("c\u00E2mbio"), N_("turbo"), N_("nitro"), N_("freio esportivo")}; for (uint32_t w : want) if (w && !before.count(w)) { addVehiclePart(v, w); pause(2); }
    for (auto& q : gd::kPerfParts) if (want[q.kind] && q.word != want[q.kind] && before.count(q.word) && have().count(want[q.kind])) removeVehiclePart(v, q.word);  // o nivel antigo, se sobrou
    if (disc && have().count(kDisc[2])) for (int i = 0; i < 2; ++i) if (have().count(kDisc[i])) removeVehiclePart(v, kDisc[i]);
    pause(3); const auto after = have(); std::string ok, no; for (int i = 0; i < 5; ++i) if (want[i]) { std::string& t = after.count(want[i]) ? ok : no; t += (t.empty() ? "" : ", ") + T(n[i]); }
    size_t other = 0; for (uint32_t w : before) { bool perf = w == kDisc[0] || w == kDisc[1]; for (auto& q : gd::kPerfParts) perf = perf || q.word == w; other += !perf && !after.count(w); }
    util::log("performance: no maximo [%s], recusou [%s], outras pecas que sumiram %zu", ok.c_str(), no.c_str(), other);
    toast(ok.empty() ? cod("DESEMPENHO-01", T("O jogo n\u00E3o aceitou as pe\u00E7as neste carro")) : no.empty() ? T("No m\u00E1ximo: {0}", ok) : T("No m\u00E1ximo: {0}. N\u00E3o aceitou: {1}", ok, no));
}

static const char* const kTabs[] = {N_("MINHA GARAGEM"), N_("CAT\u00C1LOGO"), N_("OP\u00C7\u00D5ES"), N_("MUDAN\u00C7AS")};
static bool g_open = false, g_typing = false, g_inCats = true, g_confirm = false, g_yes = true; static int g_tab = 0, g_sel = 0, g_catSel = 0; static float g_scroll = 0; static double g_opened = 0;
static std::string g_find, g_status; static double g_statusAt = 0; static int64_t g_swap = 0;  // guid do carro que vai ser trocado (0: catalogo livre)
static std::function<void()> g_later;  // o que chama o jogo com espera roda fora do desenho
static std::vector<const gd::Car*> g_list; static std::string g_listFor = "?"; static const Data* g_listData = nullptr;
static void say(const std::string& s) { g_status = s; g_statusAt = now(); reg::linha(reg::Info, "menu", "", idioma::original(s)); }
// textos que vem do save, do catalogo e do nucleo, e passam por T na hora de mostrar
static const char* const kOthers[] = {N_("Fora da garagem"), N_("Apreendido"), N_("Garagem"), N_("Estacionado na rua")};
// ---- mudancas ja feitas (mudancas.txt, escrito pelo Aplicar) e os carros originais guardados
static std::vector<gd::Change> g_done; static bool g_tell = false;
static const gd::Original* original(const std::string& id) {
    static std::map<std::string, std::unique_ptr<gd::Original>> memo; if (id.empty()) return nullptr; auto f = memo.find(id); if (f != memo.end()) return f->second.get();
    std::unique_ptr<gd::Original> o; try { o = std::make_unique<gd::Original>(gd::unpackOriginal(gd::readFile(g_dir + L"originais\\" + gd::wide(id) + L".txt"))); } catch (const std::exception& e) { reg::linha(reg::Erro, "troca", "TROCA-22", id + ": " + e.what()); } return (memo[id] = std::move(o)).get();
}
std::string ui::ofOriginal(const std::string& id, const std::string& model) { const gd::Original* o = original(id); if (!o) return ofName(model); const std::string m = mineId(o->guid); return shotDone(m) ? m + "/" + o->modelName : ofName(o->modelName); }
// o carro restaurado volta com outro numero no save: a foto que ja era dele vai junto
static void bringPhoto(const gd::Change& c) {
    if (c.kind != 2 || !c.ok || c.car.compare(0, 2, "o:")) return; const gd::Original* o = original(c.car.substr(2)); if (!o || o->guid == c.guid) return; const std::string a = mineId(o->guid), b = mineId(c.guid); auto f = g_mine.find(o->guid);
    if (!shotDone(a) || shotDone(b) || f == g_mine.end()) return; if (CopyFileW((g_new + gd::wide(a) + L".jpg").c_str(), (g_new + gd::wide(b) + L".jpg").c_str(), TRUE)) { g_shot[b] = true; const Mine m = f->second; g_mine[c.guid] = m; writeMine(); }
}
static const gd::Stored* stored(int64_t g);
static const gd::Change* changeOf(int64_t guid) { for (size_t i = g_done.size(); i--;) if (g_done[i].ok && g_done[i].guid == guid && !g_done[i].restored && !g_done[i].original.empty() && g_done[i].kind != 2) return &g_done[i]; return nullptr; }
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
struct PLine { bool done; size_t i; };  // a aba Mudancas: as marcadas e, embaixo, as ja feitas que da para desfazer
static std::vector<PLine> pendLines() { std::vector<PLine> o; for (size_t i = 0; i < g_pend.size(); ++i) o.push_back({false, i}); for (auto& s : g_data ? g_data->mine : std::vector<gd::Stored>()) if (const gd::Change* c = changeOf(s.guid)) { bool marked = false; for (auto& p : g_pend) marked = marked || (p.guid == s.guid && !p.car.empty()); if (!marked) o.push_back({true, size_t(c - g_done.data())}); } return o; }
static const gd::Pending* pending(int64_t g) { for (auto& p : g_pend) if (p.guid == g) return &p; return nullptr; }
static void go(int tab) { g_tab = tab; g_sel = 0; g_scroll = 0; g_confirm = g_typing = false; g_inCats = true; if (tab != TCat) g_swap = 0; }
static void callStored(const gd::Stored& s) { gd::Stored c = s; if (const gd::Pending* p = pending(s.guid)) if (!p->plate.empty()) c.plate = p->plate; g_open = false; g_later = [c] { callCar(c.name, c.modelName, c.parts, c.plate, true); }; }

struct Row { const char* name; const char* help; int kind; void* p; };  // 0 liga/desliga, 1 potencia, 2 velocidade, 3 acao, 4 idioma, 5 combinacao do controle
static const Row kRows[] = {
    {N_("Colocar na garagem"), N_("Voc\u00EA escolhe qual carro quer pegar. O menu leva voc\u00EA at\u00E9 a garagem dele: \u00E9 s\u00F3 entrar que este carro fica guardado e o outro vem para a sua m\u00E3o."), 3, (void*)10},
    {N_("Performance no talo"), N_("Troca as pe\u00E7as do carro pelas melhores que o jogo tem para ele: motor, c\u00E2mbio, turbo, nitro e disco de freio esportivo. Pintura, rodas e lataria n\u00E3o mudam."), 3, (void*)11},
    {N_("Tunar este carro"), N_("Abre a oficina do menu para o carro em que voc\u00EA est\u00E1, at\u00E9 para os que a oficina do jogo n\u00E3o aceita: rodas, cores, adesivos, lataria, luzes e motor."), 3, (void*)14},
    {N_("Gasolina infinita"), N_("O tanque fica sempre cheio."), 0, &g_o.fuel}, {N_("Carro blindado"), N_("Batida, tiro e explos\u00E3o n\u00E3o amassam nem quebram o carro."), 0, &g_o.god},
    {N_("Conserto autom\u00E1tico"), N_("Se estragar, conserta sozinho na hora."), 0, &g_o.repair}, {N_("Pneus que n\u00E3o furam"), N_("Nem com tiro nem com prego."), 0, &g_o.tyres},
    {N_("Pot\u00EAncia do motor"), N_("For\u00E7a do motor. Setas para os lados mudam."), 1, &g_o.power}, {N_("Velocidade final"), N_("Quanto a mais o carro corre. Setas para os lados mudam."), 2, &g_o.top},
    {N_("Consertar agora"), N_("Deixa o carro novo."), 3, (void*)1}, {N_("Encher o tanque"), N_("Completa a gasolina."), 3, (void*)2}, {N_("Lavar o carro"), N_("Tira a sujeira."), 3, (void*)3}, {N_("Desvirar o carro"), N_("P\u00F5e as rodas no ch\u00E3o."), 3, (void*)4},
    {N_("Abrir as portas"), N_("Abre portas, cap\u00F4 e porta-malas."), 3, (void*)5}, {N_("Fechar as portas"), N_("Fecha tudo."), 3, (void*)6},
    {N_("Entrar direto no carro chamado"), N_("Ao chamar um carro voc\u00EA j\u00E1 aparece dentro dele."), 0, &g_o.inside}, {N_("S\u00F3 um carro chamado por vez"), N_("Chamar outro tira o anterior da rua."), 0, &g_o.one}, {N_("Tirar o carro chamado"), N_("Some com o \u00FAltimo carro que voc\u00EA chamou."), 3, (void*)7},
    {N_("Tirar as fotos que faltam"), N_("Fotografa todos os ve\u00EDculos do cat\u00E1logo, com os extras. Voc\u00EA escolhe entre a pista do aeroporto e o lugar onde est\u00E1. D\u00E1 para parar no meio e continuar depois."), 3, (void*)8}, {N_("Refazer todas as fotos"), N_("Tira tudo de novo, por cima das fotos que j\u00E1 existem."), 3, (void*)9},
    {N_("Fotografar os meus carros"), N_("Tira a foto de cada carro seu como ele \u00E9, com a pintura e as pe\u00E7as dele."), 3, (void*)12}, {N_("Foto nova quando o carro muda"), N_("Depois de sair da oficina ou do Pay 'n' Spray com o carro diferente, tira uma foto r\u00E1pida dele assim que voc\u00EA parar."), 0, &g_o.portraits},
    {N_("Idioma do menu"), N_("Autom\u00E1tico usa o idioma do jogo. Setas para os lados mudam."), 4, &g_o.lang}, {N_("Abrir pelo controle"), N_("Os bot\u00F5es que abrem este menu no controle. Setas para os lados mudam."), 5, &g_o.combo},
    {N_("Registro detalhado"), N_("Anota mais coisas no registro do GD Garage. Ligue s\u00F3 para investigar um problema."), 0, &g_o.detail}, {N_("Juntar os registros"), N_("Junta os registros num arquivo s\u00F3, para mandar a quem cuida do mod. O seu save n\u00E3o vai junto."), 3, (void*)13}};
constexpr int kRowN = int(sizeof kRows / sizeof kRows[0]);
static bool g_plateOn = false; static std::string g_plateTxt; static gd::Stored g_plateCar;  // janelinha da placa
static bool g_actOn = false; static int g_actSel = 0; struct Act { std::string name, help; std::function<void()> f; }; static std::vector<Act> g_acts; static gd::Stored g_actCar;  // o que da para fazer com o carro escolhido
static int g_oskSel = 0; constexpr int kOskCols = 10, kOskN = 40; static const char kOskKeys[] = "1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM"; static bool osk() { return g_pad && (g_typing || g_plateOn); }  // teclado na tela, para o controle
static bool g_ask = false, g_air = true; static std::vector<gd::Car> g_askCars;
static void shoot(std::vector<gd::Car> v) { if (myCar().valid()) return say(T("Saia do carro antes de tirar as fotos")); g_askCars = std::move(v); g_ask = true; }
static void shootNow() { g_ask = false; g_open = false; const bool air = g_air; std::vector<gd::Car> v; v.swap(g_askCars); g_later = [v, air] { studio(v, air); }; }
// janelinha: o jogo troca o seu carro pelo que esta na vaga. Por isso a escolha e pelo carro que voce quer pegar
struct Pick { const gd::Door* door = nullptr; std::string name, photo; int64_t guid = 0; };  // guid 0: vaga livre
static bool g_gar = false; static int g_garSel = 0; static std::vector<Pick> g_garList; static std::string g_garMine; constexpr int kGarCols = 4, kGarRows = 3;
static void askGarage(int64_t want = 0) {
    if (!g_data || !g_data->error.empty()) return say(T("A sua garagem ainda n\u00E3o abriu")); const Vehicle v = myCar(); if (!v.valid()) return say(T("Entre no carro que voc\u00EA quer guardar"));
    if (g_lastAny && v == g_last) return say(T("Este \u00E9 um carro chamado pelo menu. S\u00F3 d\u00E1 para guardar um carro seu"));
    const uint64_t mk = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); auto isMine = [&](uint32_t m) { auto f = g_data->cat.models.find(m); return f != g_data->cat.models.end() && modelKey(f->second.first) == mk; };
    g_garList.clear(); g_garMine = T("O seu carro"); for (auto& q : g_data->cat.models) if (isMine(q.first)) g_garMine = q.second.second;
    for (auto& p : g_data->places) for (int i = 0; i < p.free(); ++i) g_garList.push_back({p.door, T("Vaga livre"), "", 0});
    for (auto& s : g_data->mine) if (s.spot >= 0 && s.where != "Estacionado na rua") for (auto& p : g_data->places) if (p.door->id == s.property) {
        if (s.out && isMine(s.model)) g_garList.insert(g_garList.begin(), Pick{p.door, T("Vaga deste carro"), "", 0});  // a vaga ja e dele
        else if (!s.out) g_garList.push_back({p.door, s.name, ui::ofStored(s), s.guid});
        break;
    }
    if (g_garList.empty()) return say(T("Nenhuma garagem sua neste save"));
    g_garSel = 0; for (size_t i = 0; want && i < g_garList.size(); ++i) if (g_garList[i].guid == want) g_garSel = int(i);
    g_gar = true;
}
static void goGarage() { if (g_garSel >= int(g_garList.size())) return; const Pick p = g_garList[size_t(g_garSel)]; g_gar = false; g_open = false; g_later = [p] { toGarage(*p.door, p.guid ? p.name : ""); }; }
static void shootMine(bool all) {
    if (!g_data || !g_data->error.empty()) return say(T("A sua garagem ainda n\u00E3o abriu")); std::vector<gd::Car> v; for (auto& s : g_data->mine) if (!s.modelName.empty() && (all || !mineFresh(s))) v.push_back(asCar(s));
    if (v.empty()) return say(T("Nenhum ve\u00EDculo guardado neste save")); shoot(v);
}
// junta os registros num arquivo so (sem o save). O do ViceHook entra so com o fim
static void joinLogs() {
    std::string o = std::string("GD Garage ") + kVersao + "\r\n"; const std::wstring d = g_dir + L"logs\\"; auto add = [&](const std::wstring& f, const std::string& name) { try { std::string b = gd::readFile(f); if (b.size() > (512u << 10)) b = b.substr(b.size() - (512u << 10)); o += "\r\n===== " + name + "\r\n" + b; } catch (const std::exception& e) { o += "\r\n===== " + name + ": " + e.what() + "\r\n"; } };
    for (const wchar_t* k : {L"gdgarage-*.log", L"aplicar-*.log"}) { auto v = gd::listFiles(d + k); for (size_t i = v.size() > 3 ? v.size() - 3 : 0; i < v.size(); ++i) add(d + v[i], gd::utf8(v[i])); }
    add(g_dir + L"..\\ViceHook.log", "ViceHook.log"); if (GetFileAttributesW((g_dir + L"..\\ViceHook-crash.txt").c_str()) != INVALID_FILE_ATTRIBUTES) add(g_dir + L"..\\ViceHook-crash.txt", "ViceHook-crash.txt");
    std::string clean; { const std::string u = reg::estado().usuario; for (size_t a = 0; a < o.size();) { size_t b = o.find('\n', a); if (b == std::string::npos) b = o.size(); clean += reg::limpar(o.substr(a, b - a), u); if (!clean.empty() && clean.back() == ' ') clean.pop_back(); clean += "\r\n"; a = b + 1; } }
    try { gd::writeFile(d + L"para-enviar.txt", clean); say(T("Pronto: est\u00E1 em {0}", "GD Garage\\logs\\para-enviar.txt")); } catch (const std::exception& e) { say(cod("MENU-03", T(e.what()))); }
}
static void act(intptr_t a) {
    if (a == 12) return shootMine(true);
    if (a == 13) return joinLogs();
    if (a == 10) return askGarage();
    if (a == 14) { if (!myCar().valid()) return say(T("Entre num carro primeiro")); g_open = false; g_later = [] { tune(); }; return; }
    if (a == 11) { if (!myCar().valid()) return say(T("Entre num carro primeiro")); g_open = false; g_later = [] { maxPerf(); }; return; }
    if (a == 8 || a == 9) { if (!g_data || !g_data->error.empty()) return say(T("O cat\u00E1logo ainda n\u00E3o abriu")); std::vector<gd::Car> v; for (auto& c : g_data->cat.cars) if (a == 9 || !shotDone(c.id)) v.push_back(c); if (v.empty()) return say(T("Todas as fotos j\u00E1 foram tiradas")); return shoot(v); }
    if (a == 7) { if (g_lastAny && game::exists(g_last) && g_last != myCar()) { game::deleteEntity(g_last); say(T("Carro tirado da rua")); } else say(T("Nenhum carro para tirar (saia de dentro dele antes)")); return; }
    const Vehicle v = myCar(); if (!v.valid()) return say(T("Entre num carro primeiro"));
    if (a == 1) { repair(v); say(T("Carro consertado")); } if (a == 2) { if (has(kFuelSet)) vh::invoke<void>(kFuelSet, v, 1.0f); say(T("Tanque cheio")); } if (a == 3) { VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f); say(T("Carro lavado")); }
    if (a == 4) { Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float h = ENTITY::GET_ENTITY_HEADING(v); c.z += 0.8f; ENTITY::SET_ENTITY_COORDS(v, c, FALSE, FALSE, FALSE, FALSE, -1.0f); ENTITY::SET_ENTITY_HEADING(v, h); VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE); say(T("Carro desvirado")); }
    if (a == 5) { for (int d = 0; d < 6; ++d) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, d, FALSE, FALSE); say(T("Portas abertas")); } if (a == 6) { VEHICLE::SET_VEHICLE_DOORS_SHUT(v, FALSE); say(T("Portas fechadas")); }
}
static void change(int dir) {
    const Row& r = kRows[g_sel];
    if (r.kind == 4) { constexpr int n = idioma::kTotal + 1; g_o.lang = (g_o.lang + dir + n) % n; saveOpts(); loadLang(); return; }
    if (r.kind == 5) { g_o.combo = (g_o.combo + dir + kComboN) % kComboN; saveOpts(); return; }
    if (r.kind == 0) { bool& b = *static_cast<bool*>(r.p); b = !b; } else if (r.kind < 3) { int& i = *static_cast<int*>(r.p); i = (i + dir + 6) % 6; } else return;
    saveOpts(); reg::detalhe(g_o.detail);
}
// o vigia compara a data do save com esta: mudou, a pessoa salvou depois de marcar
static std::atomic<uint64_t> g_stamp{0}; static std::atomic<bool> g_waitSave{false}, g_saved{false};
static bool g_tuneWait = false;  // ha tunagem para conferir no proximo save
static void markSaved() { g_stamp = gd::saveStamp(g_dir); g_saved = false; g_waitSave = !g_pend.empty() || g_tuneWait; }
static void confirmSwap() {
    const gd::Stored* s = stored(g_swap); auto& l = list(); if (!s || g_sel >= int(l.size())) return; const gd::Car& c = *l[size_t(g_sel)];
    std::string plate; if (const gd::Pending* old = pending(s->guid)) plate = old->plate; std::vector<gd::Pending> n = g_pend; n.erase(std::remove_if(n.begin(), n.end(), [&](const gd::Pending& p) { return p.guid == s->guid; }), n.end()); n.push_back({s->guid, s->key, c.id, s->name, c.label, s->modelName, c.model, plate});
    try { gd::writePending(g_dir, n); } catch (const std::exception& e) { return say(cod("TROCA-20", T("N\u00E3o deu para marcar: {0}", T(e.what())))); }
    g_pend = n; markSaved(); if (!startHelper()) { say(cod("TROCA-21", T("O GDGarage-Aplicar.exe n\u00E3o abriu. Rode ele na pasta GD Garage com o jogo fechado"))); g_confirm = false; return; }
    toast(T("{0} vai virar {1}. Salve e feche o jogo para aplicar", s->name, c.label)); go(TPend);
}
static void queue(std::vector<gd::Pending> n, const std::string& msg) {
    try { gd::writePending(g_dir, n); } catch (const std::exception& e) { return say(cod("TROCA-20", T("N\u00E3o deu para marcar: {0}", T(e.what())))); }
    g_pend = n; markSaved(); if (!n.empty() && !startHelper()) return say(cod("TROCA-21", T("O GDGarage-Aplicar.exe n\u00E3o abriu. Rode ele na pasta GD Garage com o jogo fechado"))); say(msg);
}
static void restore(const gd::Change& c) {
    const gd::Original* o = original(c.original); if (!o) return say(cod("TROCA-22", T("N\u00E3o consegui ler a ficha do carro original"))); const gd::Stored* s = stored(c.guid); if (!s) return say(T("Este ve\u00EDculo n\u00E3o est\u00E1 mais no save"));
    if (!s->parked) return say(T("{0}: guarde ele numa garagem e salve o jogo antes de restaurar", s->name));
    auto n = g_pend; n.erase(std::remove_if(n.begin(), n.end(), [&](const gd::Pending& p) { return p.guid == s->guid; }), n.end()); n.push_back({s->guid, s->key, "o:" + c.original, s->name, o->label, s->modelName, o->modelName, ""});
    const std::string msg = T("{0} vai voltar a ser {1}. Salve e feche o jogo para aplicar", s->name, o->label); queue(n, msg); go(TPend);
}
static void askPlate() {
    if (!g_data || g_sel >= int(g_data->mine.size())) return; const gd::Stored& s = g_data->mine[size_t(g_sel)]; if (!s.parked) return say(T("{0}: guarde ele numa garagem e salve o jogo antes de mudar a placa", s.name));
    g_plateCar = s; const gd::Pending* p = pending(s.guid); g_plateTxt = p && !p->plate.empty() ? p->plate : ""; g_plateOn = true; g_oskSel = 0;
}
static void savePlate() {
    std::string b8; try { b8 = gd::plateLayout(g_plateTxt); } catch (const std::exception&) { return; }  // o motivo ja esta na tela
    auto n = g_pend; bool hit = false; for (auto& p : n) if (p.guid == g_plateCar.guid) { p.plate = b8; hit = true; }
    if (!hit) n.push_back({g_plateCar.guid, g_plateCar.key, "", g_plateCar.name, "", g_plateCar.modelName, g_plateCar.modelName, b8});
    g_plateOn = false; queue(n, T("Placa marcada. Salve e feche o jogo para ela ficar no carro"));
}
// veiculo que ja derrubou o jogo 2 vezes: avisa e so segue se apertar de novo em 10 s
static bool risky(const gd::Car& c, const char* what) {
    static std::string id; static double at = -99; const auto f = g_falls.find(c.id); if (f == g_falls.end() || f->second < 2) return false;
    const std::string k = c.id + what; if (id == k && now() - at < 10) { id.clear(); return false; }
    id = k; at = now(); say(T("CUIDADO: ele j\u00E1 derrubou o jogo. Salve antes e aperte de novo para continuar")); return true;
}
// tudo o que da para fazer com o carro escolhido, numa lista so
static void askActions() {
    if (!g_data || g_sel >= int(g_data->mine.size())) return; const gd::Stored s = g_data->mine[size_t(g_sel)]; g_actCar = s; g_acts.clear(); g_actSel = 0; const bool street = s.where == "Fora da garagem", held = inPound(s);
    if (!held && s.owned) g_acts.push_back({street ? T("Chamar") : T("Tirar da garagem e chamar"), street ? T("Traz o seu carro de verdade at\u00E9 voc\u00EA.") : T("O carro sai da garagem, a vaga fica livre e ele vem at\u00E9 voc\u00EA. Use fora de miss\u00E3o."), [s] { g_open = false; g_later = [s] { callReal(s); }; }});
    if (!held && s.owned) g_acts.push_back({T("Tunar"), street ? T("Abre a oficina do menu com ele. Se voc\u00EA n\u00E3o estiver dentro, ele vem at\u00E9 voc\u00EA. Fica no carro quando voc\u00EA salvar o jogo.") : T("O carro sai da garagem, vem at\u00E9 voc\u00EA e a oficina do menu abre. Fica no carro quando voc\u00EA salvar o jogo."), [s] { g_open = false; g_later = [s] { tuneStored(s); }; }});
    if (s.parked) g_acts.push_back({T("Trocar por outro ve\u00EDculo"), T("Escolha no cat\u00E1logo. O carro novo fica nesta mesma vaga, com a mesma placa e a tunagem que servir nele. O original fica guardado e pode ser restaurado na aba Mudan\u00E7as."), [s] { go(TCat); g_swap = s.guid; }});
    if (const gd::Change* c = changeOf(s.guid)) { const gd::Change k = *c; const gd::Original* o = original(k.original); g_acts.push_back({T("Restaurar o carro original"), T("Volta a ser {0}, com as pe\u00E7as, a pintura e a placa de antes.", o ? o->label : k.from), [k] { restore(k); }}); }
    if (s.parked) g_acts.push_back({T("Mudar a placa"), T("Voc\u00EA escreve a placa e ela \u00E9 gravada quando voc\u00EA salvar e fechar o jogo."), [] { askPlate(); }});
    if (s.parked && !s.out) g_acts.push_back({T("Guardar o meu e pegar este"), T("Dentro do seu carro: o menu leva voc\u00EA at\u00E9 a garagem, ele fica guardado e este vem para a sua m\u00E3o."), [s] { askGarage(s.guid); }});
    g_acts.push_back({T("Criar uma c\u00F3pia"), T("Cria uma c\u00F3pia dele aqui, s\u00F3 para usar agora. A c\u00F3pia n\u00E3o fica no save."), [s] { callStored(s); }});
    g_acts.push_back({T("Tirar a foto dele"), T("Fotografa o carro com a pintura e as pe\u00E7as dele."), [s] { shoot({asCar(s)}); }}); g_actOn = true;
}
static void enter() {
    if (g_actOn) { if (g_actSel < int(g_acts.size())) { g_actOn = false; const auto f = g_acts[size_t(g_actSel)].f; f(); } return; }
    if (g_plateOn) return savePlate();
    if (g_ask) return shootNow();
    if (g_gar) return goGarage();
    if (g_tab == TOpt) { if (kRows[g_sel].kind == 3) act(intptr_t(kRows[g_sel].p)); else change(1); return; }
    if (!g_data || !g_data->error.empty()) return reload();
    if (g_tab == TMine) return askActions();
    if (g_tab == TPend) {
        const auto ls = pendLines(); if (g_sel >= int(ls.size())) return; if (ls[size_t(g_sel)].done) { const gd::Change c = g_done[ls[size_t(g_sel)].i]; return restore(c); }
        auto n = g_pend; n.erase(n.begin() + long(ls[size_t(g_sel)].i)); try { gd::writePending(g_dir, n); g_pend = n; g_waitSave = !n.empty(); say(T("Cancelado")); } catch (const std::exception& e) { say(cod("TROCA-20", T("N\u00E3o deu para cancelar: {0}", T(e.what())))); }
        g_sel = std::max(0, std::min(g_sel, int(pendLines().size()) - 1)); return;
    }
    if (g_inCats) { if (!list().empty()) { g_inCats = false; g_sel = 0; g_scroll = 0; } return; }
    if (g_sel >= int(list().size())) return;
    if (g_confirm) { if (g_yes) confirmSwap(); else g_confirm = false; return; }
    if (g_swap) { if (risky(*list()[size_t(g_sel)], "trocar")) return; g_confirm = g_yes = true; return; }
    if (risky(*list()[size_t(g_sel)], "chamar")) return;
    const gd::Car c = *list()[size_t(g_sel)]; g_open = false; g_later = [c] { callCar(c.label, c.model, gd::words(c.raw), ""); };
}
static void back() {
    if (g_actOn) g_actOn = false; else if (g_plateOn) g_plateOn = false; else if (g_ask) g_ask = false; else if (g_gar) g_gar = false; else if (g_confirm) g_confirm = false; else if (g_tab == TCat && !g_inCats) { g_inCats = true; g_sel = 0; g_scroll = 0; } else if (g_tab == TCat && !g_find.empty()) { g_find.clear(); } else if (g_tab == TCat && g_swap) go(TMine); else g_open = false;
}
static int columns() { return g_tab == TCat ? 3 : 4; }
static int count() { return g_tab == TOpt ? kRowN : g_tab == TPend ? int(pendLines().size()) : !g_data ? 0 : g_tab == TCat ? int(list().size()) : int(g_data->mine.size()); }
static void move(int dx, int dy) {
    if (g_tuning) return tuneMove(dx, dy);
    if (osk()) { const int row = (g_oskSel / kOskCols + dy + kOskN / kOskCols) % (kOskN / kOskCols), col = (g_oskSel % kOskCols + dx + kOskCols) % kOskCols; g_oskSel = row * kOskCols + col; return; }
    if (g_plateOn) return;
    if (g_actOn) { const int n = int(g_acts.size()); if (dy && n) g_actSel = (g_actSel + dy + n) % n; return; }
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
        if (cy >= y - 0.02f && cy + ch * 0.5f < y + h) hit(cx, std::max(cy, y), cw, ch, [i](bool k) { if (g_confirm || g_actOn) return; const bool same = g_sel == i && !g_inCats; g_sel = i; g_inCats = false; if (k && same) enter(); });
    }
    clipEnd();
    if (rows > vis) { const float bx = x + w + 0.006f; box(bx, y, 0.0025f, h, 0xFFFFFF18, 0.003f); box(bx, y + h * g_scroll / float(rows), 0.0025f, h * float(vis) / float(rows), kPink, 0.003f); }
}
static void side(const std::string& model, const std::string& title, const std::string& sub, const std::vector<std::pair<std::string, std::string>>& facts, const std::string& note, const std::string& button) {
    using namespace ui; const float x = 0.705f, y = 0.215f, w = 0.245f; box(x, y, w, 0.655f, 0x1F1530F2, 0x140D20F2, false, 0.014f);
    pic(model, x + 0.008f, y + 0.014f, w - 0.016f); float yy = y + 0.014f + (w - 0.016f) * asp * 9 / 16 + 0.014f; txt(cut(title, w - 0.024f, 0.034f, Bold), x + 0.012f, yy, 0.034f, kText, Bold); yy += 0.040f; txt(cut(sub, w - 0.024f, 0.020f), x + 0.012f, yy, 0.020f, kSun); yy += 0.034f;
    for (auto& f : facts) { txt(f.first, x + 0.012f, yy, 0.0185f, kLow); txt(cut(f.second, w * 0.62f, 0.0185f), x + w - 0.012f, yy, 0.0185f, kText, Semi, 2); yy += 0.027f; }
    yy += 0.006f; for (auto& l : wrap(note, w - 0.024f, 0.0175f)) { txt(l, x + 0.012f, yy, 0.0175f, 0xFFD27AFF); yy += 0.023f; }
    if (!button.empty()) { const float by = y + 0.655f - 0.062f; hot(x + 0.012f, by, w - 0.024f, 0.046f); mid(button, x + w / 2, by + 0.023f, 0.0225f, kText, Bold, 1); hit(x + 0.012f, by, w - 0.024f, 0.046f, [](bool k) { if (k) enter(); }); }
}
static void screenShape() { RECT r; HWND h = GetForegroundWindow(); if (h && GetClientRect(h, &r) && r.right > 0 && r.bottom > 0) ui::asp = std::clamp(float(r.right) / float(r.bottom), 1.2f, 3.6f); }
static const char* const kOpenCap = "\x01";  // no aviso: a tecla ou os botoes que abrem o menu, conforme o aparelho em uso naquele momento
static std::vector<std::string> noteCaps(const std::string& c) {
    if (c.empty()) return {}; if (c != kOpenCap) return {c}; if (!g_pad || !kCombos[g_o.combo].hold) return {keyName()};
    const std::string s = comboName(); const size_t a = s.find(" + "); return {s.substr(0, a), s.substr(a + 3)};
}
static void drawNote() {
    using namespace ui; if (g_note.msg.empty()) { if (g_notes.empty()) return; g_note = g_notes.front(); g_notes.pop_front(); } if (g_note.at < 0) { if (!game::exists(me())) return; g_note.at = now(); }
    const double t = now() - g_note.at, life = 5.5 + 0.03 * double(g_note.msg.size()); if (t > life) { g_note.msg.clear(); return; }
    screenShape(); const float in = std::clamp(float(t / 0.32), 0.f, 1.f), e = 1 - (1 - in) * (1 - in) * (1 - in), a = std::min(e, std::clamp(float((life - t) / 0.45), 0.f, 1.f));
    auto k = [a](uint32_t c) { return (c & 0xFFFFFF00u) | uint32_t(float(c & 0xFF) * a); };
    const float fs = 0.0215f, u = 1 / asp, pad = 0.014f, badge = 0.056f, tx0 = pad * u + badge * u + 0.013f * u, maxw = 0.40f * u;  // medidas em altura de tela: igual em qualquer monitor
    const std::vector<std::string> caps = noteCaps(g_note.cap); const float capGap = tw("+", 0.0185f, Bold) + 0.010f * u; float capw = 0; for (auto& c : caps) capw += tw(c, 0.0185f, Bold) + 0.016f * u + (capw > 0 ? capGap : 0); const std::vector<std::string> ls = wrap(g_note.msg, maxw, fs);
    float wide = tw("GD GARAGE", 0.0175f, Bold); for (auto& l : ls) wide = std::max(wide, tw(l, fs) + (capw > 0 ? capw + 0.008f * u : 0));
    const float w = tx0 + wide + 0.020f * u, h = std::max(badge + 2 * pad, 0.038f + 0.026f * float(ls.size()) + pad), x = 0.026f * u - (1 - e) * 0.06f, y = 0.735f - h;  // logo acima do mapa
    box(x, y, w, h, k(0x2B1C45F0u), k(0x120B20F0u), false, 0.012f); box(x, y, w, h, k(0xFF4D9D90u), k(0x9B5CFF90u), true, 0.012f, 0.0018f);
    const float by = y + (h - badge) / 2; box(x + pad * u, by, badge * u, badge, k(kPink), k(kViolet), true, 0.010f); mid("GD", x + (pad + badge / 2) * u, by + badge / 2, 0.033f, k(kText), Bold, 1);
    const float cap = 0.0123f, gap = 0.011f, first = capw > 0 ? 0.028f : 0.0155f, rest = 0.026f * float(ls.size() - 1), tx = x + tx0, top = y + (h - cap - gap - first - rest) / 2;  // titulo + espaco + linhas, medidos pela letra e nao pela caixa da fonte
    mid("GD GARAGE", tx, top + cap / 2, 0.0175f, k(kPink), Bold); float cy = top + cap + gap + first / 2, lx = tx;
    for (auto& c : caps) { const float cw = tw(c, 0.0185f, Bold) + 0.016f * u; if (&c != &caps[0]) mid("+", lx - capGap / 2, cy, 0.0185f, k(kText), Bold, 1); box(lx, cy - 0.014f, cw, 0.028f, k(0xFFFFFF2Eu), 0.006f); mid(c, lx + cw / 2, cy, 0.0185f, k(kText), Bold, 1); lx += cw + capGap; } if (capw > 0) lx += 0.008f * u - capGap;
    for (auto& l : ls) { mid(l, lx, cy, fs, k(kText)); cy += 0.026f; }
}
constexpr float kTuneEdge = .335f; static float g_mouseX = 0;  // na oficina, a direita da lista o mouse mexe na camera
static void pointer(const std::function<void()>& onBack, const std::function<void(int)>& onWheel) {  // o mouse: clique, botao direito para voltar e rodinha
    using namespace ui;
    static float mx = -1, my = -1; static uint32_t was = 0; static int32_t wheel = 0; VhMouse m{}; m.size = sizeof m;
    if (getMouseState(&m) && m.inside) {
        const bool moved = std::fabs(m.x - mx) + std::fabs(m.y - my) > 0.0015f, click = (m.buttons & 1) && !(was & 1); static double shown = 0; if (moved || click) { shown = now(); if (mx >= 0) useDevice(false); }
        if (click) for (size_t i = hits.size(); i--;) { auto h2 = hits[i]; if (m.x >= h2.x && m.x < h2.x + h2.w && m.y >= h2.y && m.y < h2.y + h2.h) { g_typing = false; h2.f(true); break; } }
        g_mouseX = m.x; if ((m.buttons & 2) && !(was & 2) && !(g_tuning && m.x > kTuneEdge)) onBack(); if (m.wheel != wheel && mx >= 0) onWheel(m.wheel > wheel ? -1 : 1); wheel = m.wheel; mx = m.x; my = m.y; was = m.buttons;
        if (now() - shown < 3) { const float s = 0.016f; const float p[] = {m.x, m.y, m.x + s * 0.62f / asp * 1.2f, m.y + s * 1.05f, m.x + s * 0.28f / asp, m.y + s * 1.12f, m.x, m.y + s * 1.5f}; drawPoly(p, 4, 0xFFFFFFFF); }
    }
}
static void draw() {
    using namespace ui; hits.clear(); screenShape();
    drawBlur(0, 0, 1, 1, 0.012f, 0x0A0614B8); drawGradient(0, 0, 1, 1, 0x2A0F3AB0, 0x07040FE8, 0, 0, 0); drawGradient(0, 0.80f, 1, 0.20f, 0xFF4D9D00, 0xFF4D9D26, 0, 0, 0);
    // topo
    txt("GD", 0.05f, 0.052f, 0.062f, kPink, Bold); const float gw = tw("GD ", 0.062f, Bold); txt("GARAGE", 0.05f + gw, 0.052f, 0.062f, kText, Bold);
    const std::string sv = g_data && g_data->error.empty() ? T("Save: {0}", g_data->save) : ""; txt(cut(sv, 0.36f, 0.018f), 0.95f, 0.078f, 0.018f, kLow, Semi, 2);
    float tx = 0.05f; for (int i = 0; i < TCount; ++i) {
        std::string t = T(kTabs[i]); if (i == TPend && !g_pend.empty()) t += "  " + std::to_string(g_pend.size()); const float w = tw(t, 0.0225f, Bold) + 0.024f;
        if (i == g_tab) hot(tx, 0.136f, w, 0.040f, 0.008f); else box(tx, 0.136f, w, 0.040f, 0xFFFFFF12, 0.008f); mid(t, tx + w / 2, 0.156f, 0.0225f, i == g_tab ? kText : kDim, Bold, 1); hit(tx, 0.136f, w, 0.040f, [i](bool k) { if (k) go(i); }); tx += w + 0.007f;
    }
    const float y = 0.215f, h = 0.655f;
    if (g_tab == TOpt) {
        constexpr int vis = 18; static int top = 0; if (g_sel < top) top = g_sel; if (g_sel >= top + vis) top = g_sel - vis + 1; top = std::clamp(top, 0, std::max(0, kRowN - vis)); const float rh = h / float(vis);
        for (int i = top; i < std::min(kRowN, top + vis); ++i) {
            const Row& r = kRows[i]; const bool on = i == g_sel; const float ry = y + rh * float(i - top), cy = ry + (rh - 0.005f) / 2; if (on) hot(0.05f, ry, 0.635f, rh - 0.005f, 0.009f); else box(0.05f, ry, 0.635f, rh - 0.005f, 0x231839E8, 0.009f);
            std::string v; bool lit = false; if (r.kind == 0) { lit = *static_cast<bool*>(r.p); v = lit ? T("LIGADO") : T("DESLIGADO"); } if (r.kind == 1) { v = g_o.power ? kPowN[g_o.power] : T("Original"); lit = g_o.power; } if (r.kind == 2) { v = g_o.top ? "+" + std::to_string(kTop[g_o.top]) + "%" : T("Original"); lit = g_o.top; }
            if (r.kind == 4) { v = g_o.lang ? idioma::kLinguas[g_o.lang - 1].nome : T("Autom\u00E1tico: {0}", idioma::kLinguas[langNow()].nome); lit = true; } if (r.kind == 5) { lit = kCombos[g_o.combo].hold; v = lit ? comboName() : T("DESLIGADO"); }
            mid(cut(T(r.name), 0.40f, 0.0225f, on ? Bold : Semi), 0.064f, cy, 0.0225f, kText, on ? Bold : Semi);
            if (r.kind == 3) { if (on) keycap("Enter", "A", 0.674f - (g_pad ? 0.024f / asp : tw("Enter", 0.024f * 0.58f, Bold) + 0.012f), cy, 0.024f); } else { if (r.kind) v = "\u2039  " + v + "  \u203A"; mid(v, 0.674f, cy, 0.0205f, on ? kText : lit ? 0x7DF0A8FF : kLow, Bold, 2); }
            hit(0.05f, ry, 0.635f, rh - 0.005f, [i](bool k) { g_sel = i; if (k) enter(); });
        }
        if (kRowN > vis) { box(0.691f, y, 0.0025f, h, 0xFFFFFF18, 0.003f); box(0.691f, y + h * float(top) / float(kRowN), 0.0025f, h * float(vis) / float(kRowN), kPink, 0.003f); }
        std::string m, nm = T("Voc\u00EA est\u00E1 a p\u00E9"); const Vehicle v = myCar(); std::vector<std::pair<std::string, std::string>> f;
        if (v.valid()) { static Vehicle lv; static std::string lm, ln; if (lv != v) { lv = v; lm.clear(); ln = T("Carro atual"); const uint64_t k = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); if (g_data) for (auto& q : g_data->cat.models) if (modelKey(q.second.first) == k) { lm = ofModel(q.first, q.second.first); ln = q.second.second; } } m = lm; nm = ln; auto pc = [](float a) { return std::to_string(int((a <= 1.001f ? a * 100 : a / 10) + .5f)) + "%"; }; f = {{T("Lataria"), pc(VEHICLE::GET_VEHICLE_BODY_HEALTH(v))}, {T("Motor"), pc(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v))}}; }
        if (g_w.mine && g_w.v == v) m = ofStored(g_w.car);  // carro seu: a foto dele, nao a do catalogo
        side(m, nm, T("O carro em que voc\u00EA est\u00E1"), f, T(kRows[g_sel].help), "");
    } else if (!g_data) { txt(T("Abrindo a sua garagem\u2026"), 0.5f, 0.48f, 0.030f, kDim, Bold, 1); }
    else if (!g_data->error.empty()) { txt(T("N\u00E3o consegui ler: {0}", T(g_data->error)) + " (SAVE-01)", 0.5f, 0.46f, 0.026f, kText, Bold, 1); txt(T("Salve o jogo uma vez e aperte {0} para tentar de novo", g_pad ? btn("A") : std::string("Enter")), 0.5f, 0.50f, 0.020f, kDim, Semi, 1); }
    else if (g_tab == TPend) {
        const auto ls = pendLines(); if (g_sel >= int(ls.size())) g_sel = std::max(0, int(ls.size()) - 1);
        if (ls.empty()) { txt(T("Nenhuma mudan\u00E7a marcada"), 0.5f, 0.44f, 0.034f, kText, Bold, 1); txt(T("Em Minha garagem, escolha um carro e depois Trocar por outro ve\u00EDculo"), 0.5f, 0.49f, 0.021f, kDim, Semi, 1); }
        else {
            constexpr int vis = 5; const int n = int(ls.size()), top = std::clamp(g_sel - vis / 2, 0, std::max(0, n - vis)); float ry = y; const float pw = 0.085f, ph = pw * asp * 9 / 16; int last = -1;
            for (int i = top; i < std::min(n, top + vis); ++i) {
                const PLine l = ls[size_t(i)]; if (last != int(l.done)) { last = int(l.done); txt(l.done ? T("J\u00C1 FEITAS") : T("AP\u00D3S REINICIAR O JOGO"), 0.052f, ry, 0.0195f, kSun, Bold); ry += 0.030f; } const bool on = i == g_sel; if (on) hot(0.0472f, ry - 0.005f, 0.6456f, 0.100f, 0.013f); box(0.05f, ry, 0.64f, 0.090f, 0x2A1C42FF, 0.010f); const float my = ry + 0.045f, py = ry + (0.090f - ph) / 2;
                std::string a, b, pa, pb, w = T("vira"), plate; if (l.done) { const gd::Change& c = g_done[l.i]; const gd::Original* o = original(c.original); a = o ? o->label : c.from; b = c.to; const gd::Stored* s = stored(c.guid); pa = ofOriginal(c.original, c.oldModel); pb = s ? ofStored(*s) : ofPend(c.car, c.newModel); w = T("virou"); if (c.kind == 1 && s) b = s->name; }
                else { const gd::Pending& p = g_pend[l.i]; a = p.from; b = p.to; const gd::Stored* s = stored(p.guid); pa = s ? ofStored(*s) : ofName(p.oldModel); pb = p.car.compare(0, 2, "o:") ? ofPend(p.car, p.newModel) : ofOriginal(p.car.substr(2), p.newModel); plate = p.plate; if (!p.car.compare(0, 2, "o:")) w = T("volta a ser"); if (p.car.empty()) { b = plate; pb.clear(); w = T("placa nova"); plate.clear(); } }
                pic(pa, 0.056f, py, pw); mid(cut(a, 0.165f, 0.024f, Bold), 0.150f, my, 0.024f, kText, Bold); mid(cut(w, 0.080f, 0.019f, Bold), 0.357f, my, 0.019f, kSun, Bold, 1); if (!pb.empty()) pic(pb, 0.400f, py, pw); mid(cut(b, 0.185f, 0.024f, Bold), pb.empty() ? 0.410f : 0.494f, plate.empty() ? my : my - 0.012f, 0.024f, kText, Bold); if (!plate.empty()) mid(T("placa {0}", plate), 0.494f, my + 0.016f, 0.0185f, kSun);
                hit(0.05f, ry, 0.64f, 0.090f, [i](bool) { g_sel = i; }); ry += 0.102f;
            }
            const PLine l = ls[size_t(g_sel)];
            if (l.done) { const gd::Change& c = g_done[l.i]; const gd::Original* o = original(c.original); const gd::Stored* s = stored(c.guid); side(ofOriginal(c.original, c.oldModel), o ? o->label : c.from, T("Carro original"), {{T("Agora \u00E9"), s ? s->name : c.to}, {T("Lugar"), s ? T(s->where) : "-"}, {T("Data"), c.when}}, T("O original volta para a vaga onde o carro novo est\u00E1, com as pe\u00E7as, a pintura e a placa de antes. O carro novo sai do save."), T("Restaurar original")); }
            else { const gd::Pending& p = g_pend[l.i]; const gd::Stored* s = stored(p.guid); const bool back = !p.car.compare(0, 2, "o:"); side(p.car.empty() ? (s ? ofStored(*s) : ofName(p.newModel)) : back ? ofOriginal(p.car.substr(2), p.newModel) : ofPend(p.car, p.newModel), p.car.empty() ? p.from : p.to, p.car.empty() ? T("placa {0}", p.plate) : T("no lugar de {0}", p.from), {}, T("Agora salve o jogo e feche. A mudan\u00E7a \u00E9 feita sozinha, com backup antes, e uma janelinha avisa quando terminar."), T("Cancelar")); }
        }
    } else if (g_tab == TCat) {
        const float cw = 0.150f; box(0.05f, y, cw, 0.044f, g_typing ? 0x4A2A6EFF : 0x2B1E40FF, 0.010f); if (g_typing) box(0.05f, y, cw, 0.044f, kPink, kViolet, true, 0.010f, 0.0025f);
        std::string q = g_find.empty() && !g_typing ? T("Pesquisar") + (g_pad ? " (" + btn("X") + ")" : " (F)") : g_find; if (g_typing && fmod(now(), 1.0) < 0.55) q += "|"; txt(cut(q, 0.130f, 0.0205f), 0.060f, y + 0.0115f, 0.0205f, g_find.empty() && !g_typing ? kLow : kText); hit(0.05f, y, cw, 0.044f, [](bool k) { if (k) g_typing = true; });
        const auto& cs = g_data->cat.cats; const float cy0 = y + 0.054f, rh = (h - 0.054f) / float(cs.size()); std::vector<int> num(cs.size()); for (auto& c : g_data->cat.cars) ++num[size_t(c.cat)];
        for (int i = 0; i < int(cs.size()); ++i) { const float ry = cy0 + rh * i; const bool on = g_find.empty() && i == g_catSel; if (on && g_inCats) hot(0.05f, ry, cw, rh - 0.003f, 0.007f); else if (on) box(0.05f, ry, cw, rh - 0.003f, 0x5A2F80FF, 0.007f); mid(cut(T(cs[size_t(i)]), 0.115f, 0.0190f, on ? Bold : Semi), 0.058f, ry + (rh - 0.003f) / 2, 0.0190f, on ? kText : i + 1 == int(cs.size()) ? kSun : kDim, on ? Bold : Semi); mid(std::to_string(num[size_t(i)]), 0.05f + cw - 0.007f, ry + (rh - 0.003f) / 2, 0.0165f, on ? kText : kLow, Semi, 2); hit(0.05f, ry, cw, rh - 0.003f, [i](bool k) { if (k && !g_confirm) { g_find.clear(); g_catSel = i; g_inCats = true; g_sel = 0; g_scroll = 0; } }); }
        const auto& l = list(); const float gx = 0.215f, gwid = 0.470f; if (l.empty()) txt(T("Nenhum carro com \"{0}\"", g_find), gx + gwid / 2, 0.48f, 0.026f, kDim, Bold, 1); if (g_sel >= int(l.size())) g_sel = 0;
        grid(gx, y, gwid, h, int(l.size()), [&](int i, std::string& m, std::string& a, std::string& b, uint32_t& k) { const gd::Car& c = *l[size_t(i)]; m = of(c); a = c.label; auto f = g_data->cat.models.find(c.hash); b = c.cat + 1 == int(cs.size()) && f != g_data->cat.models.end() ? f->second.second : T(cs[size_t(c.cat)]); if (c.flags & gd::F_CRASH) k = 0xFFC24DFF; });
        if (!l.empty()) { const gd::Car& c = *l[size_t(g_sel)]; const gd::Stored* s = stored(g_swap); auto f = g_data->cat.models.find(c.hash); std::vector<std::pair<std::string, std::string>> facts{{T("Categoria"), T(cs[size_t(c.cat)])}}; if (f != g_data->cat.models.end()) facts.push_back({T("Modelo"), f->second.second}); if (s) facts.push_back({T("No lugar de"), s->name});
            std::string note; if (c.cat + 1 == int(cs.size())) note = (shotDone(c.id) ? T("Vers\u00E3o especial.") : T("Vers\u00E3o especial. A foto ainda \u00E9 a do modelo comum.")) + " "; if (c.flags & gd::F_CRASH) note += T("Aten\u00E7\u00E3o: j\u00E1 houve relato de o jogo fechar com este ve\u00EDculo.") + " "; if (s && (c.flags & gd::F_UNUSUAL)) note += T("O jogo n\u00E3o guarda este tipo em garagem. Pode n\u00E3o caber ou n\u00E3o sair.");
            side(of(c), c.label, s ? T("Trocar {0} por este", s->name) : T("Chamar na rua para experimentar"), facts, note, g_inCats ? "" : s ? T("Trocar") : T("Chamar aqui")); }
    } else {
        auto& v = g_data->mine; if (g_sel >= int(v.size())) g_sel = std::max(0, int(v.size()) - 1);
        if (v.empty()) txt(T("Nenhum ve\u00EDculo guardado neste save"), 0.5f, 0.46f, 0.030f, kText, Bold, 1);
        else { grid(0.05f, y, 0.635f, h, int(v.size()), [&](int i, std::string& m, std::string& a, std::string& b, uint32_t& k) { auto& s = v[size_t(i)]; m = ofStored(s); a = s.name; b = T(s.where); if (pending(s.guid)) k = kPink; });
            auto& s = v[size_t(g_sel)]; std::vector<std::pair<std::string, std::string>> f{{T("Lugar"), T(s.where)}}; const gd::Pending* p = pending(s.guid); if (p && !p->plate.empty()) f.push_back({T("Placa nova"), gd::plateShown(p->plate)}); else if (!s.plate.empty()) f.push_back({T("Placa"), s.plate});
            const bool street = s.where == "Fora da garagem", held = inPound(s); std::string note = !s.owned ? T("Este ainda n\u00E3o \u00E9 seu de vez: o jogo pode parar de guardar ele quando sair da garagem. D\u00E1 para criar uma c\u00F3pia ou trocar por outro.") : held ? T("Ele est\u00E1 apreendido. Pegue de volta no p\u00E1tio da pol\u00EDcia.") : street ? T("\u00C9 o seu carro de verdade, o que aparece no mapa. Para trocar ou mudar a placa, guarde ele numa garagem e salve o jogo.") : T("Voc\u00EA pode chamar, trocar por outro ve\u00EDculo, mudar a placa e mais."); if (!mineFresh(s)) note += " " + (mineShot(s) ? T("A foto \u00E9 de antes da \u00FAltima mudan\u00E7a.") : T("A foto \u00E9 a do modelo de f\u00E1brica. D\u00E1 para tirar a dele."));
            side(ofStored(s), s.name, p && !p->car.empty() ? T("Vai virar {0}", p->to) : p ? T("Placa nova marcada") : street ? T("Na rua") : held ? T("Apreendido") : s.out ? T("Tem vaga, mas est\u00E1 na rua") : T("Est\u00E1 guardado"), f, note, T("O que fazer com ele")); }
    }
    if (g_confirm) { const gd::Stored* s = stored(g_swap); const auto& l = list(); if (s && g_sel < int(l.size())) {
        const gd::Car c = *l[size_t(g_sel)]; hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const float x = 0.22f, yy = 0.235f, w = 0.56f; box(x, yy, w, 0.50f, 0x2B1C45FF, 0x160E25FF, false, 0.018f); box(x, yy, w, 0.50f, kPink, kViolet, true, 0.018f, 0.0025f);
        txt(T("CONFIRMAR TROCA"), 0.5f, yy + 0.022f, 0.034f, kText, Bold, 1); pic(ofStored(*s), x + 0.025f, yy + 0.080f, 0.215f); pic(of(c), x + w - 0.240f, yy + 0.080f, 0.215f); txt("\u203A", 0.5f, yy + 0.120f, 0.090f, kPink, Bold, 1); const float ty = yy + 0.080f + 0.215f * asp * 9 / 16 + 0.010f;
        txt(cut(s->name, 0.215f, 0.026f, Bold), x + 0.1325f, ty, 0.026f, kText, Bold, 1); txt(cut(c.label, 0.215f, 0.026f, Bold), x + w - 0.1325f, ty, 0.026f, kText, Bold, 1); txt(cut(T(s->where), 0.215f, 0.018f), x + 0.1325f, ty + 0.031f, 0.018f, kLow, Semi, 1); txt(T("na mesma vaga"), x + w - 0.1325f, ty + 0.031f, 0.018f, kLow, Semi, 1);
        txt(T("A troca acontece quando voc\u00EA salvar e fechar o jogo. Antes dela \u00E9 feito um backup."), 0.5f, yy + 0.378f, 0.0195f, kDim, Semi, 1);
        for (int i = 0; i < 2; ++i) { const float bx = i ? 0.505f : 0.325f; const bool on = g_yes == !i; if (on) hot(bx, yy + 0.420f, 0.17f, 0.050f); else box(bx, yy + 0.420f, 0.17f, 0.050f, 0xFFFFFF1C); mid(i ? T("Voltar") : T("Trocar"), bx + 0.085f, yy + 0.445f, 0.024f, kText, Bold, 1); hit(bx, yy + 0.420f, 0.17f, 0.050f, [i](bool k) { g_yes = !i; if (k) enter(); }); } } }
    if (g_plateOn) {
        hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const float x = 0.28f, yy = g_pad ? 0.13f : 0.24f, w = 0.44f; box(x, yy, w, 0.47f, 0x2B1C45FFu, 0x160E25FFu, false, 0.018f); box(x, yy, w, 0.47f, kPink, kViolet, true, 0.018f, 0.0025f);
        txt(T("ESCREVA A PLACA"), 0.5f, yy + 0.024f, 0.034f, kText, Bold, 1); txt(g_plateCar.name + (g_plateCar.plate.empty() ? "" : "  \u2022  " + T("placa atual {0}", g_plateCar.plate)), 0.5f, yy + 0.066f, 0.020f, kSun, Semi, 1);
        std::string b8, why; try { if (!g_plateTxt.empty()) b8 = gd::plateLayout(g_plateTxt); } catch (const std::exception& e) { why = T(e.what()); }
        const float px = 0.385f, py = yy + 0.110f, pw2 = 0.23f, ph = 0.135f; box(px, py, pw2, ph, 0xF7F3EAFFu, 0xE4DED0FFu, false, 0.012f); box(px + 0.003f, py + 0.005f, pw2 - 0.006f, ph - 0.010f, 0x2B1C45FFu, 0x2B1C45FFu, false, 0.010f, 0.002f); txt("GD GARAGE", 0.5f, py + 0.011f, 0.017f, 0x8A3A66FF, Bold, 1);
        for (int i = 0; i < 8; ++i) { const float cx = px + 0.0215f + 0.0267f * float(i); const char c = b8.empty() ? '-' : b8[size_t(i)]; if (c != ' ') mid(std::string(1, c), cx, py + 0.077f, 0.066f, b8.empty() ? 0xB9B2A6FF : 0x1E2A5AFF, Bold, 1); }
        std::string t = g_plateTxt; if (fmod(now(), 1.0) < 0.55) t += "|"; else t += " "; box(0.385f, yy + 0.268f, 0.23f, 0.046f, 0x4A2A6EFFu, 0.010f); mid(t, 0.5f, yy + 0.291f, 0.025f, kText, Bold, 1);
        if (!why.empty()) txt(why, 0.5f, yy + 0.328f, 0.0185f, 0xFFD27AFF, Semi, 1); else { txt(T("At\u00E9 6 com o emblema no meio, ou 7 e 8 letras seguidas. S\u00F3 letras e n\u00FAmeros."), 0.5f, yy + 0.328f, 0.0175f, kDim, Semi, 1); }
        txt(T("Fica gravada no carro quando voc\u00EA salvar e fechar o jogo."), 0.5f, yy + 0.353f, 0.0175f, kDim, Semi, 1);
        for (int i = 0; i < 2; ++i) { const float bx = i ? 0.505f : 0.345f; if (!i) hot(bx, yy + 0.392f, 0.15f, 0.048f); else box(bx, yy + 0.392f, 0.15f, 0.048f, 0xFFFFFF1C); mid(i ? T("Voltar") : T("Gravar"), bx + 0.075f, yy + 0.416f, 0.023f, kText, Bold, 1); hit(bx, yy + 0.392f, 0.15f, 0.048f, [i](bool k) { if (!k) return; if (i) g_plateOn = false; else savePlate(); }); }
    }
    if (g_ask) {
        hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const float x = 0.22f, yy = 0.27f, w = 0.56f; box(x, yy, w, 0.42f, 0x2B1C45FFu, 0x160E25FFu, false, 0.018f); box(x, yy, w, 0.42f, kPink, kViolet, true, 0.018f, 0.0025f);
        txt(T("ONDE TIRAR AS FOTOS?"), 0.5f, yy + 0.024f, 0.034f, kText, Bold, 1); const size_t n = g_askCars.size(); txt(n == 1 ? g_askCars[0].label : T("{0} fotos", n), 0.5f, yy + 0.066f, 0.020f, kSun, Semi, 1);
        const std::string t[2][2] = {{T("AEROPORTO"), T("Leva voc\u00EA para a pista, tira os carros, avi\u00F5es e pessoas, e segura a pol\u00EDcia. No fim volta para onde voc\u00EA estava.")}, {T("ONDE EU ESTOU"), T("Usa o lugar em que voc\u00EA est\u00E1 agora. Escolha um ponto aberto e plano, olhando para o espa\u00E7o livre.")}};
        for (int i = 0; i < 2; ++i) { const float bx = i ? 0.505f : 0.245f; const bool on = g_air == !i; if (on) hot(bx - 0.003f, yy + 0.110f, 0.256f, 0.215f, 0.014f); box(bx, yy + 0.1155f, 0.25f, 0.204f, on ? 0x3A2359FFu : 0x231839FFu, on ? 0x28163FFFu : 0x1C132CFFu, false, 0.012f); txt(t[i][0], bx + 0.125f, yy + 0.140f, 0.030f, on ? kText : kDim, Bold, 1); { float ty = yy + 0.190f; for (auto& l : wrap(t[i][1], 0.232f, 0.0180f)) { txt(l, bx + 0.125f, ty, 0.0180f, on ? kText : kLow, Semi, 1); ty += 0.026f; } } hit(bx, yy + 0.115f, 0.25f, 0.21f, [i](bool k) { g_air = !i; if (k) enter(); }); }
        txt(T("Sol e hora s\u00E3o arrumados sozinhos e devolvidos no fim."), 0.5f, yy + 0.360f, 0.0185f, kDim, Semi, 1);
    }
    if (g_gar) {
        hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const int n = int(g_garList.size()), rows = (n + kGarCols - 1) / kGarCols, vis = std::min(rows, kGarRows), top = std::clamp(g_garSel / kGarCols - 1, 0, rows - vis);
        const float cw = 0.140f, gx = 0.012f, ph = cw * asp * 9 / 16, ch = ph + 0.056f, gy = 0.014f, w = cw * kGarCols + gx * (kGarCols - 1) + 0.044f, x = 0.5f - w / 2, bh = 0.104f + (ch + gy) * float(vis) + 0.034f, yy = 0.492f - bh / 2;
        box(x, yy, w, bh, 0x2B1C45FFu, 0x160E25FFu, false, 0.018f); box(x, yy, w, bh, kPink, kViolet, true, 0.018f, 0.0025f); mid(T("QUAL CARRO VOC\u00CA QUER PEGAR?"), 0.5f, yy + 0.038f, 0.034f, kText, Bold, 1);
        mid(T("{0} fica guardado na vaga do carro que voc\u00EA escolher, e ele vem para a sua m\u00E3o", g_garMine), 0.5f, yy + 0.073f, 0.0190f, kSun, Semi, 1);
        for (int k = 0; k < vis * kGarCols; ++k) {
            const int i = top * kGarCols + k; if (i >= n) break; const Pick& p = g_garList[size_t(i)]; const float cx = x + 0.022f + float(k % kGarCols) * (cw + gx), cy = yy + 0.100f + float(k / kGarCols) * (ch + gy); const bool on = i == g_garSel;
            if (on) hot(cx - 0.0028f, cy - 0.005f, cw + 0.0056f, ch + 0.010f, 0.014f);
            box(cx, cy, cw, ch, on ? 0x351F52FF : kCard, on ? 0x25143DFF : 0x1C132CFF, false, 0.010f); if (p.guid) pic(p.photo, cx, cy, cw); else mid(p.name, cx + cw / 2, cy + ph / 2, 0.0230f, 0x7DF0A8FF, Bold, 1);
            mid(cut(p.guid ? p.name : T("Guardar aqui"), cw - 0.012f, 0.0215f, Bold), cx + 0.006f, cy + ph + 0.018f, 0.0215f, kText, Bold); mid(cut(p.door->name, cw - 0.012f, 0.0165f), cx + 0.006f, cy + ph + 0.040f, 0.0165f, on ? 0xFFC4DEFF : kLow);
            hit(cx, cy, cw, ch, [i](bool k2) { const bool same = g_garSel == i; g_garSel = i; if (k2 && same) enter(); });
        }
        mid(rows > vis ? T("Tem mais carros abaixo") : T("Voc\u00EA vai junto, dentro do carro, at\u00E9 a porta. Use fora de miss\u00E3o."), 0.5f, yy + bh - 0.021f, 0.0175f, kDim, Semi, 1);
    }
    if (g_actOn) {
        hits.clear(); drawRect(0, 0, 1, 1, 0x05030AC8); const int n = int(g_acts.size()); const float rh = 0.046f, w = 0.40f, x = 0.5f - w / 2; const auto help = wrap(g_acts[size_t(g_actSel)].help, w - 0.044f, 0.0185f); const float bh = 0.092f + rh * float(n) + 0.018f + 0.025f * 4, yy = 0.485f - bh / 2;
        box(x, yy, w, bh, 0x2B1C45FFu, 0x160E25FFu, false, 0.018f); box(x, yy, w, bh, kPink, kViolet, true, 0.018f, 0.0025f); mid(cut(g_actCar.name, w - 0.04f, 0.034f, Bold), 0.5f, yy + 0.034f, 0.034f, kText, Bold, 1); mid(T(g_actCar.where), 0.5f, yy + 0.066f, 0.0190f, kSun, Semi, 1);
        for (int i = 0; i < n; ++i) { const float ry = yy + 0.088f + rh * float(i); const bool on = i == g_actSel; if (on) hot(x + 0.022f, ry, w - 0.044f, rh - 0.006f, 0.009f); else box(x + 0.022f, ry, w - 0.044f, rh - 0.006f, 0xFFFFFF14, 0.009f); mid(cut(g_acts[size_t(i)].name, w - 0.070f, 0.0225f, on ? Bold : Semi), x + 0.036f, ry + (rh - 0.006f) / 2, 0.0225f, on ? kText : kDim, on ? Bold : Semi); hit(x + 0.022f, ry, w - 0.044f, rh - 0.006f, [i](bool k) { g_actSel = i; if (k) enter(); }); }
        float ty = yy + 0.088f + rh * float(n) + 0.010f; for (auto& l : help) { txt(l, 0.5f, ty, 0.0185f, 0xFFD27AFF, Semi, 1); ty += 0.025f; }
    }
    if (osk()) {  // teclado na tela
        const float kw = 0.036f, kh = 0.044f, gx = 0.004f, gy = 0.007f, w = kw * kOskCols + gx * (kOskCols - 1), x = 0.5f - w / 2, y0 = 0.655f; box(x - 0.012f, y0 - 0.018f, w + 0.024f, (kh + gy) * 4 + 0.030f, 0x1F1530FFu, 0x120B20FFu, false, 0.014f); box(x - 0.012f, y0 - 0.018f, w + 0.024f, (kh + gy) * 4 + 0.030f, kPink, kViolet, true, 0.014f, 0.002f);
        for (int i = 0; i < kOskN; ++i) { const float cx = x + float(i % kOskCols) * (kw + gx), cy = y0 + float(i / kOskCols) * (kh + gy); const bool on = i == g_oskSel; if (on) hot(cx, cy, kw, kh, 0.008f); else box(cx, cy, kw, kh, 0xFFFFFF1C, 0.008f); const std::string s = i == 37 ? T("Espa\u00E7o") : i == 38 ? "\u232B" : i == 39 ? "OK" : std::string(1, kOskKeys[i]); mid(cut(s, kw - 0.004f, i == 37 ? 0.014f : 0.024f, Bold), cx + kw / 2, cy + kh / 2, i == 37 ? 0.014f : 0.024f, kText, Bold, 1); }
    }
    // rodape
    float kx = 0.05f; auto hint = [&](const std::string& k, const std::string& pad, const std::string& t) { kx += keycap(k, pad, kx, 0.914f) + 0.005f; mid(t, kx, 0.914f, 0.0175f, kDim); kx += tw(t, 0.0175f) + 0.016f; };
    const bool pop = g_actOn || g_ask || g_gar || g_confirm, text = g_typing || g_plateOn;
    if (osk()) { hint("", "A", T("escrever")); hint("", "X", T("apagar")); hint("", "Y", T("espa\u00E7o")); hint("", "RT", g_plateOn ? T("gravar") : T("ver resultado")); hint("", "B", T("voltar")); }
    else {
        const bool bar = !pop && !text, cars = bar && g_tab == TMine && g_data && g_data->error.empty() && !g_data->mine.empty(); hint(T("Setas"), "L", T("mover"));
        auto tabs = [&] { if (!bar) return; if (g_pad) { hint("", "LB", ""); kx -= 0.013f; hint("", "RB", T("mudar aba")); } else hint("Q  E", "", T("mudar aba")); };
        if (g_pad) tabs();  // no controle, os botoes A X Y B ficam juntos
        hint("Enter", "A", g_typing ? T("ver resultado") : g_plateOn ? T("gravar") : cars ? T("op\u00E7\u00F5es do carro") : T("escolher")); if (!g_pad) tabs();
        if (cars) { hint("G", "X", T("guardar e pegar outro")); const float px = kx; hint("R", "Y", T("fotografar todos")); hit(px, 0.897f, kx - px - 0.010f, 0.034f, [](bool k) { if (k) shootMine(true); }); }  // a placa e a copia ficam nas opcoes do carro (P e C continuam)
        if (bar && g_tab == TCat) hint("F", "X", T("pesquisar")); if (bar && g_tab == TCat && !g_inCats) hint("R", "Y", T("refazer foto"));
        hint(text ? "Esc" : "Backspace", "B", T("voltar")); if (!g_pad) hint(keyName(), "", T("fechar"));
    }
    if (!g_status.empty() && now() - g_statusAt < 5) { const std::string s = cut(g_status, 0.42f, 0.021f, Bold); const float w = tw(s, 0.021f, Bold) + 0.026f; hot(0.95f - w, 0.942f, w, 0.038f); mid(s, 0.95f - w / 2, 0.961f, 0.021f, kText, Bold, 1); }
    pointer(back, [](int d) { if (!(g_tab == TCat && g_inCats && !g_find.empty())) move(0, d); });
}

static void tickPad(); static std::atomic<ULONGLONG> g_tick{0};
// ============================================================ tunagem: a "oficina" do menu, para o carro em que voce esta
// As pecas entram no proprio carro, pela mesma rotina do jogo que a oficina usa. Quem grava e o jogo, quando a pessoa salva; o menu confere depois.
// A oficina de verdade nao abre para qualquer carro (o Marshall nem passa na porta), por isso a tela e nossa, com a camera girando em volta dele
struct TRow { int kind = 0; std::string name; uint32_t id = 0; int slot = -1, rgb = -1; };  // 0 titulo, 1 encaixe, 2 performance, 3 desfazer, 4 pronto, 5 sem peca, 6 peca
static std::shared_ptr<gd::Tuning> g_tun; static std::vector<gd::TuneCheck> g_tuneChecks;
struct TView { const char* bone = nullptr; float x = 0, y = 0, z = .5f, turn = .70f, el = .21f, dist = 0; int in = 0; bool hood = false; };  // sem osso: x, y, z sao fracoes da caixa. dist: vezes a largura (0: o carro inteiro). in: 1 volante, 2 bancos, 3 cabine
// first: como entrou; kept: o que foi confirmado com Enter; have: o que esta no carro agora, contando a peca que so esta sendo olhada
static struct Tuner {
    Vehicle v; std::string model, name; bool mine = false, done = false, grid = false; std::set<uint32_t> first, have, kept; Dim dim{}; float ground = 0; int seen = -1; double seenAt = 0; bool tried = true, side = false, busy = false; std::map<uint32_t, uint32_t> best; std::vector<TRow> rows; int sel = 0, slot = -1, rootSel = 0; float turn = 0.70f, turnTo = 0.70f, zoom = 1, zoomTo = 1, scroll = 0, el = .21f, elTo = .21f, whole = 1, dist = 0, distTo = 0, free = 1; TView view; Vector3 focus{}, at{}; bool inside = false, hood = false, drag = false; std::string msg; double msgAt = -9; bool wants = false;
} g_t;
// ha pecas que sao um conjunto (tipo de pintura, pelicula): o jogo poe as de dentro e a do conjunto nao aparece na lista do carro
struct TSet { uint32_t id; gd::TuneCheck diff; }; static std::map<uint32_t, TSet> g_tSets;  // por encaixe, os conjuntos confirmados
static uint32_t tuneKept(uint32_t slot) { auto f = g_tSets.find(slot); return f != g_tSets.end() ? f->second.id : g_tun->fitted(g_t.kept, slot); }
constexpr int kTuneCols = 8;
static void tuneSay(const std::string& s) { g_t.msg = s; g_t.msgAt = now(); reg::linha(reg::Info, "tunagem", "", idioma::original(s)); }
static std::set<uint32_t> partsOf(const Vehicle& v) { std::vector<uint32_t> c(1024); const int n = std::clamp(getVehicleParts(v, c.data(), 1024), 0, 1024); return std::set<uint32_t>(c.begin(), c.begin() + n); }
// a mesma pergunta que o script da oficina faz ao jogo antes de mostrar a de Donks. So le: nada e liberado aqui
static bool ultimate() { return has(0x49FBF18A3B499F38ull) && UNLOCK::UNLOCK_IS_UNLOCKED(Hash(0xB8B5876Au), 0); }
static bool tuneData() {
    if (g_tun) return true; try { g_tun = std::make_shared<gd::Tuning>(gd::loadTuning(gd::readFile(g_dir + L"tunagem.txt"))); util::log("tunagem: %zu pecas de %zu modelos", g_tun->parts.size(), g_tun->models.size()); return true; } catch (const std::exception& e) { reg::linha(reg::Erro, "tunagem", "TUNAR-03", e.what()); return false; }
}
static std::string gameText(uint32_t label) {  // o nome no idioma do jogo, sem as marcas ~assim~
    static const auto f = hook<decltype(&textLabelGet)>("textLabelGet"); char b[512] = {}; if (!f || !label || f(label, b, sizeof b) <= 0) return ""; b[sizeof b - 1] = 0; std::string o; bool in = false; for (const char* p = b; *p; ++p) { if (*p == '~') in = !in; else if (!in) o += *p; } return o;
}
static std::string partName(const gd::TunePart& p) {
    if (p.sized) return p.slot == 0x39d5e253 ? fmt("%.0f%%", p.value * 100) : fmt("%+.1f", p.value * 100); const std::string s = gameText(p.label); if (!s.empty() || p.name.size() != 3 || p.name[0] != '@') return s.empty() ? p.name : s;
    const std::string n(1, p.name[2]); switch (p.name[1]) { case 'N': return T("N\u00EDvel {0}", n); case 'E': return T("Esportivo {0}", n); case 'C': return T("Corrida {0}", n); case 'P': return T("Pista {0}", n); default: return T("Padr\u00E3o"); }
}
static int partColor(uint32_t id) {
    constexpr uint64_t kRgb = 0xCC9674C536710C5Cull; if (!has(kRgb)) return -1; alignas(16) int32_t r[4] = {}, g[4] = {}, b[4] = {}; if (!(vh::invoke<uint64_t>(kRgb, uint64_t(id), reinterpret_cast<Any>(r), reinterpret_cast<Any>(g), reinterpret_cast<Any>(b)) & 0xFF)) return -1;
    auto k = [](int32_t v) { return std::clamp(v, 0, 255); }; return k(r[0]) << 16 | k(g[0]) << 8 | k(b[0]);
}
static float colorOrder(int c) {  // cinzas primeiro, do escuro para o claro; depois pela cor
    const float r = float(c >> 16 & 255) / 255, g = float(c >> 8 & 255) / 255, b = float(c & 255) / 255, mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn; if (d < 0.08f) return mx - 2; float h = mx == r ? (g - b) / d : mx == g ? 2 + (b - r) / d : 4 + (r - g) / d; if (h < 0) h += 6; return std::floor(h * 2) + (1 - mx) * 0.99f;
}
// o que da para por neste encaixe: as pecas do modelo e a melhor que "Performance no talo" usa, mesmo quando o catalogo nao lista ela para ele
static std::vector<const gd::TunePart*> tuneOptions(const gd::TuneSlot& s) {
    auto o = g_tun->options(g_t.model, s, ultimate()); auto b = g_t.best.find(s.id); if (b == g_t.best.end()) return o; for (auto* p : o) if (p->id == b->second) return o; if (const gd::TunePart* p = g_tun->find(b->second)) o.push_back(p); return o;
}
static void tuneBest(uint64_t key) {  // as mesmas pecas de maxPerf()
    for (auto& q : g_data->cat.models) if (modelKey(q.second.first) == key) for (auto& e : gd::kPerf) if (e.model == q.first) { const std::pair<uint32_t, uint32_t> w[] = {{0x1324c9da, e.engine}, {0x03bc4fb4, e.gearbox}, {0xda2aa669, e.turbo}, {0xcf237743, e.boost}}; for (auto& x : w) if (x.second) g_t.best[x.first] = x.second; }
    for (uint32_t w : {0xabafccffu, 0x615dd057u, 0x752077dcu}) if (g_t.first.count(w)) g_t.best[0x814a6407] = 0x752077dc;
}
static void tuneRoot() {
    g_t.slot = -1; g_t.grid = false; g_t.scroll = 0; g_t.rows.clear(); g_t.rows.push_back({2, T("Performance no talo")});
    for (int g = 0; g < int(sizeof gd::kTuneGroups / sizeof gd::kTuneGroups[0]); ++g) { bool head = false; for (int i = 0; i < gd::kTuneSlotN; ++i) {
        const auto& s = gd::kTuneSlots[i]; if (s.group != g) continue; const auto o = tuneOptions(s); const uint32_t cur = g_tun->fitted(g_t.have, s.id); if (o.empty() || (s.group && o.size() == 1 && o[0]->id == cur && !(s.flags & gd::S_OFF))) continue;
        if (!head) { head = true; g_t.rows.push_back({0, T(gd::kTuneGroups[g])}); } g_t.rows.push_back({1, T(s.name), cur, i}); } }
    g_t.rows.push_back({0, ""}); g_t.rows.push_back({3, T("Desfazer tudo")}); g_t.rows.push_back({4, T("Pronto")}); g_t.sel = std::clamp(g_t.rootSel, 0, int(g_t.rows.size()) - 1); if (!g_t.rows[size_t(g_t.sel)].kind) ++g_t.sel;
}
static void tuneAim(int slot);
static void tuneSlot(int i) {
    const auto& s = gd::kTuneSlots[i]; g_t.rootSel = g_t.sel; g_t.slot = i; g_t.side = false; g_t.tried = true; g_t.scroll = 0; g_t.rows.clear(); const auto o = tuneOptions(s); auto best = g_t.best.find(s.id); const uint32_t was = g_tun->fitted(g_t.first, s.id); bool listed = false; std::vector<TRow> v; std::map<std::string, int> seen; int blank = 0, colors = 0;
    for (auto* p : o) { listed = listed || p->id == was; std::string n = partName(*p); if (n.empty()) n = s.flags & gd::S_COLOR ? T("Cor {0}", ++blank) : T("Op\u00E7\u00E3o {0}", ++blank); else if (const int k = ++seen[n]; k > 1) n += " (" + std::to_string(k) + ")"; if (best != g_t.best.end() && best->second == p->id) n += " (" + T("melhor") + ")"; const int c = s.flags & gd::S_COLOR ? partColor(p->id) : -1; colors += c >= 0; v.push_back({6, n, p->id, i, c}); }
    g_t.grid = (s.flags & gd::S_COLOR) && colors * 2 > int(v.size()); if (g_t.grid) std::stable_sort(v.begin(), v.end(), [](const TRow& a, const TRow& b) { return (a.rgb < 0 ? 99 : colorOrder(a.rgb)) < (b.rgb < 0 ? 99 : colorOrder(b.rgb)); });
    if ((s.flags & gd::S_OFF) || !was) g_t.rows.push_back({5, T("Sem esta pe\u00E7a"), 0, i}); if (was && !listed) g_t.rows.push_back({6, T("Como estava"), was, i, g_t.grid ? partColor(was) : -1});
    g_t.rows.insert(g_t.rows.end(), v.begin(), v.end()); g_t.sel = 0; const uint32_t cur = tuneKept(s.id); for (size_t k = 0; k < g_t.rows.size(); ++k) if (g_t.rows[k].id == cur) { g_t.sel = int(k); break; }
    g_t.seen = g_t.sel; tuneAim(i);
}
static void tuneMove(int dx, int dy) {
    const int n = int(g_t.rows.size()); if (!n) return;
    if (g_t.grid) { int q = g_t.sel + dx + dy * kTuneCols; if (dy > 0 && q >= n) q = g_t.sel / kTuneCols < (n - 1) / kTuneCols ? n - 1 : g_t.sel; if (q >= 0 && q < n) g_t.sel = q; return; }
    if (dx) { g_t.turnTo += float(dx) * 0.35f; return; } if (dy) do g_t.sel = (g_t.sel + dy + n) % n; while (!g_t.rows[size_t(g_t.sel)].kind);
}
// ---- a oficina de verdade: o carro e levado para dentro de uma das oficinas do jogo, com voce dentro, e no fim volta para onde estava.
// A lista de interiores do jogo fica na memoria (posicao em +0x20, nome em +0x110). O padrao e os campos sao os que o ViceMenu (ViceHook, MIT) usa
struct ShopDef { uint64_t key; const char* name; };
// os nomes sao os do interior por dentro ("_bespoke"). Tres nao tem nome conhecido: foram achados na lista do jogo aberto (27/12/2026), na posicao das oficinas do mapa
static const ShopDef kShops[] = {{0xb992d6c7dfdad7acull, "Rideout Customs"}, {0x8db4d23c5ee8c66bull, "Lowballers Customs"}, {0x68bcf533e242d734ull, "Stockyard Speedshop"}, {0x2f257a9486caaf91ull, "ss25_mod_1_bespoke (Euroform)"}, {0x6bd43b3a4d14aa33ull, "nm05b_mod_1_bespoke"}, {0x38f7fa5b45a448d1ull, "tw4_04d_mod_1_bespoke"}, {0xb0be3573fa6b83b9ull, "tw4_30_mod_1_bespoke"}, {0x2a81bd44a07c004cull, "ss68_mod_1_bespoke (motos)"}};
struct ShopRoom { int id = 0; Vector3 at{}; const char* name = ""; };
static std::vector<ShopRoom> shopRooms() {
    std::vector<ShopRoom> o; static uint64_t at = 0; static bool looked = false; if (!looked) { looked = true; int n = 0, rel = 0; auto* p = static_cast<uint8_t*>(patternFind("C1 E8 08 4C 8B 0D ? ? ? ? 4D 8B 51 28 45 8B 14 82", &n)); if (p && n == 1 && memRead(p + 6, &rel, 4)) at = reinterpret_cast<uint64_t>(p + 10 + rel); }
    auto rd = [](uint64_t a, void* d, size_t n) { return memRead(reinterpret_cast<const void*>(a), d, n) != FALSE; };
    struct { uint64_t items = 0; uint32_t size = 0, count = 0; } h; uint64_t pool = 0, flags = 0; uint32_t mask = 0; if (!at || !rd(at, &pool, 8) || !pool || !rd(pool, &h, 16) || !rd(pool + 0x28, &flags, 8) || !rd(pool + 0x30, &mask, 4) || !h.items || !flags || h.size < 0x118 || h.count > 0x10000) { util::log("oficina: a lista de interiores nao foi achada"); return o; }
    for (uint32_t i = 0; i < h.count; ++i) { uint32_t f = 0; uint64_t key = 0; float q[3] = {}; const uint64_t e = h.items + uint64_t(h.size) * i; if (!rd(flags + 4ull * i, &f, 4) || (mask & ~f) || !rd(e + 0x110, &key, 8) || !key) continue; for (auto& s : kShops) if (s.key == key && rd(e + 0x20, q, 12) && std::isfinite(q[0] + q[1] + q[2]) && std::fabs(q[0]) + std::fabs(q[1]) > 1) o.push_back({int(i << 8 | (f >> 24 & 0x7F)), Vector3{q[0], q[1], q[2], 0}, s.name}); }
    return o;
}
// raio contra parede, piso e objetos (os mesmos numeros que o script do jogo usa). Devolve a distancia ate bater, ou o comprimento todo
static float rayTo(Vector3 a, Vector3 b, const Entity& skip, float* wall = nullptr) {  // wall: para onde a parede olha, em radianos
    const float len = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z)); if (!has(0x5CE1AA79C886F927ull) || !has(0xAEF704E212175383ull)) return len;
    alignas(16) int32_t hit[4] = {}; alignas(16) float end[4] = {}, nor[4] = {}; alignas(16) uint64_t ent[2] = {}; const int h = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a, b, 81, skip, 4);
    if (SHAPETEST::GET_SHAPE_TEST_RESULT(h, reinterpret_cast<Any>(hit), reinterpret_cast<Any>(end), reinterpret_cast<Any>(nor), reinterpret_cast<Any>(ent), FALSE) != 2 || !(hit[0] & 0xFF)) return len;
    const float d = std::sqrt((end[0] - a.x) * (end[0] - a.x) + (end[1] - a.y) * (end[1] - a.y) + (end[2] - a.z) * (end[2] - a.z)); if (wall && std::fabs(nor[2]) < .3f && std::fabs(nor[0]) + std::fabs(nor[1]) > .5f) *wall = std::atan2(-nor[0], nor[1]); return std::isfinite(d) ? std::min(d, len) : len;
}
static struct ShopStay { bool on = false; Vehicle v; Vector3 home{}; float head = 0; int pin = 0; std::set<std::string> bad; } g_shop;
static void shopCover(Studio& s) { SetEnvironmentVariableW(L"GD_MENU_ABERTO", L"1"); cover(); s.quiet = true; s.hold(); s.stop = false; g_tick = GetTickCount64(); }
static void shopUnpin() { if (g_shop.pin && has(0x7EB09FAAF802E5F4ull)) INTERIOR::UNPIN_INTERIOR(g_shop.pin); g_shop.pin = 0; }
// onde o carro cabe la dentro com mais espaco em volta para a camera
struct ShopSpot { Vector3 at{}; float head = 0, room = -9; };
static bool shopSpot(Studio& s, const Vehicle& v, const Dim& d, const ShopRoom& r, float floor, ShopSpot* best) {
    const float hw = std::max(std::fabs(d.a.x), std::fabs(d.b.x)), hl = std::max(std::fabs(d.a.y), std::fabs(d.b.y)), tall = std::max(1.2f, d.hgt()); constexpr int N = 24; constexpr float step = 6.2831853f / N; const auto others = cars(); int tried = 0, floors = 0;
    for (int gx = -18; gx <= 18; ++gx) for (int gy = -18; gy <= 18; ++gy) {
        const float x = r.at.x + float(gx), y = r.at.y + float(gy); float z = 0; if (!topAt(x, y, floor + 1.2f, &z) || std::fabs(z - floor) > 0.35f) continue; ++floors;
        if (INTERIOR::GET_INTERIOR_AT_COORDS(Vector3{x, y, z + 1.f, 0}) != r.id) continue; bool busy = false; for (auto& c : others) if (c != v) { const Vector3 q = ENTITY::GET_ENTITY_COORDS(c, FALSE); busy = busy || (std::fabs(q.z - z) < 4 && std::hypot(q.x - x, q.y - y) < hw + 2.6f); } if (busy) continue;
        if (++tried % 25 == 0) shopCover(s); float w[N], wall[N]; std::fill(wall, wall + N, 99.f); bool narrow = false; const Vector3 c{x, y, z + 0.55f, 0}; if (rayTo(c, Vector3{x, y, z + tall + 0.3f, 0}, v) < tall - 0.4f) continue;
        for (int i = 0; i < N && !narrow; ++i) { const float a = float(i) * step; w[i] = 12; for (float up : {0.f, std::min(1.f, tall * 0.5f)}) { const Vector3 f{c.x, c.y, c.z + up, 0}; w[i] = std::min(w[i], rayTo(f, Vector3{f.x - std::sin(a) * 12, f.y + std::cos(a) * 12, f.z, 0}, v, up > 0 ? nullptr : &wall[i])); } narrow = w[i] < hw + 0.2f; } if (narrow) continue;
        for (int k = 0; k < N; ++k) {  // k: para onde o carro aponta
            float slack = 9, sum = 0; for (int i = 0; i < N; ++i) { const float a = float(i - k) * step, need = std::min(hl / std::max(0.01f, std::fabs(std::cos(a))), hw / std::max(0.01f, std::fabs(std::sin(a)))); slack = std::min(slack, w[i] - need); sum += std::min(w[i] - need, 6.f); } if (slack < 0.25f) continue;
            float h = float(k) * step, room = std::min(slack, 2.5f) * 2 + sum / N, off = 9; for (int q = 0; q < 4; ++q) if (const float a = wall[(k + q * 6) % N]; a < 90) { const float t = std::remainder(a - h, 1.5707963f); if (std::fabs(t) < std::fabs(off)) off = t; } if (std::fabs(off) < .14f) { h += off; room += 2; }  // alinhado com a parede, como um carro na vaga
            if (room <= best->room) continue; bool flat = true;
            for (int q = 0; q < 4; ++q) { const float lx = q & 1 ? hw : -hw, ly = q & 2 ? hl * .8f : -hl * .8f; float g = 0; flat = flat && topAt(x + lx * std::cos(h) - ly * std::sin(h), y + lx * std::sin(h) + ly * std::cos(h), z + 1.2f, &g) && std::fabs(g - z) < 0.12f; } if (flat) *best = {Vector3{x, y, z, 0}, h, room};
        }
    }
    util::log("oficina %s: %d pontos de chao, %d dentro, folga %.1f", r.name, floors, tried, best->room); return best->room > -9;
}
static bool shopEnter(Studio& s, const Vehicle& v, const Dim& d) {
    auto rooms = shopRooms(); util::log("oficina: %zu no mapa", rooms.size()); if (rooms.empty() || !has(0x2BA240376BEA9F2Dull) || !has(0xA3B96F8F322C9361ull)) return false; g_going = T("Indo para a oficina\u2026"); g_shop.on = true; g_shop.v = v; g_shop.home = ENTITY::GET_ENTITY_COORDS(v, FALSE); g_shop.head = ENTITY::GET_ENTITY_HEADING(v);
    const Vector3 h = g_shop.home; std::sort(rooms.begin(), rooms.end(), [&](const ShopRoom& a, const ShopRoom& b) { return std::hypot(a.at.x - h.x, a.at.y - h.y) < std::hypot(b.at.x - h.x, b.at.y - h.y); }); int went = 0;
    for (auto& r : rooms) {
        if (g_shop.bad.count(r.name)) continue; if (++went > 6) break; util::log("oficina %s: %.0f, %.0f, %.0f, a %.0f m", r.name, r.at.x, r.at.y, r.at.z, std::hypot(r.at.x - h.x, r.at.y - h.y)); const double t0 = now(); double since = 0; float floor = 0; bool ok = false;
        while (now() - t0 < 20) {  // parado no meio dela ate o piso existir
            if (!game::exists(v) || myCar() != v) return false; putCar(v, Vector3{r.at.x, r.at.y, r.at.z + 1.5f, 0}, g_shop.head); if (!g_shop.pin && INTERIOR::IS_VALID_INTERIOR(r.id)) { INTERIOR::PIN_INTERIOR_IN_MEMORY(r.id); g_shop.pin = r.id; }
            float q = 0; if (INTERIOR::IS_INTERIOR_READY(r.id) && topAt(r.at.x, r.at.y, r.at.z + 2.2f, &q) && std::fabs(q - r.at.z) < 6) { if (since == 0 || std::fabs(q - floor) > 0.3f) { since = now(); floor = q; } if (now() - since > 1.5 && now() - t0 > 2.5) { ok = true; break; } } else since = 0; shopCover(s);
        }
        ShopSpot best; if (ok) ok = shopSpot(s, v, d, r, floor, &best); else util::log("oficina %s: nao carregou (pronta %d)", r.name, int(INTERIOR::IS_INTERIOR_READY(r.id)));
        if (ok) {
            const float up = std::clamp(-d.a.z, 0.3f, 3.f) + 0.10f; const Vector3 at{best.at.x, best.at.y, best.at.z + up, 0}; putCar(v, at, best.head); ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); ENTITY::SET_ENTITY_VELOCITY(v, Vector3{0, 0, 0, 0}); VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);
            for (const double t = now(); now() - t < 1.3 && game::exists(v);) shopCover(s); if (!game::exists(v)) return false; ENTITY::FREEZE_ENTITY_POSITION(v, TRUE); const Vector3 q = ENTITY::GET_ENTITY_COORDS(v, FALSE);
            ok = std::hypot(q.x - at.x, q.y - at.y) < 1.5f && std::fabs(q.z - at.z) < 1.2f; util::log("oficina %s: carro em %.1f, %.1f, %.1f, virado para %.2f: %s", r.name, q.x, q.y, q.z, best.head, ok ? "certo" : "saiu do lugar"); if (ok) return true;
        }
        g_shop.bad.insert(r.name); shopUnpin();
    }
    return false;
}
static void shopLeave(Studio& s, bool calm) {  // calm: com tempo de esperar o chao de la carregar
    if (!g_shop.on) return; g_shop.on = false; const Vehicle v = g_shop.v; const Vector3 h = g_shop.home; shopUnpin(); if (!game::exists(v)) return; ENTITY::FREEZE_ENTITY_POSITION(v, TRUE); g_going = T("Voltando para onde voc\u00EA estava\u2026"); putCar(v, h, g_shop.head); if (!calm) return;
    double since = 0; for (const double t = now(); now() - t < 20 && game::exists(v);) { putCar(v, h, g_shop.head); float g = 0; if (groundBy(h.x, h.y, h.z, &g) && (ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(v) || now() - t > 6)) { if (since == 0) since = now(); if (now() - since > 0.8 && now() - t > 1.5) break; } else since = 0; shopCover(s); }
    for (const double t = now(); now() - t < 5 && game::exists(v) && someoneAt(v, h.x, h.y, h.z);) { putCar(v, Vector3{h.x, h.y, h.z + 4.f, 0}, g_shop.head); shopCover(s); } if (game::exists(v)) putCar(v, Vector3{h.x, h.y, h.z + 0.05f, 0}, g_shop.head);
}
// ---- a oficina do proprio jogo: o carro e levado ate a entrada, com voce dirigindo, e quem abre o menu, a camera e as barras e o jogo.
// O spawn.cpp faz ela aceitar qualquer carro e mostrar as pecas das outras oficinas, so enquanto isto roda
struct GameShop { const char* name; float x, y, z; };  // a porta, quando os dados do jogo dizem onde e. Nenhuma destas e da edicao paga
static const GameShop kDoors[] = {{"Rideout Customs", -873.0f, 960.3f, 2.4f}, {"Stockyard Speedshop", -257.0f, 1947.9f, 2.8f}, {"ss25_mod_1_bespoke (Euroform)", -1175.8f, -134.6f, .9f}, {"Lowballers Customs", 0, 0, 0}, {"tw4_30_mod_1_bespoke", 0, 0, 0}};
static int cash() { return has(0x0368842118780FA2ull) && has(0x5C09919CEC2DCB5Dull) ? INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID(INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(me()), Hash(0x7C407083u), FALSE) : -1; }  // so para o registro
static bool g_shopHere = false;  // a tela reserva fica na rua: dentro de uma oficina, a do jogo abriria por cima dela
static bool shopGame(const Vehicle& v, const Dim& d) {  // true: o menu do jogo abriu (e ja fechou)
    std::string why; if (!has(0xB7CB1BED799F158Eull)) return false; std::vector<uint32_t> paid; if (g_tun && !ultimate()) for (auto& p : g_tun->parts) if (p.paid) paid.push_back(p.id); if (!vspawn::shopHook(g_mod, ultimate(), paid, &why)) { util::log("oficina do jogo: %s", why.c_str()); return false; }
    g_shopHere = true; util::log("oficina do jogo: Ultimate Edition %s", ultimate() ? "sim" : "nao"); util::log("oficina do jogo: saldo antes %d", cash()); auto rooms = shopRooms(); const Vector3 h = ENTITY::GET_ENTITY_COORDS(v, FALSE); g_shop.on = true; g_shop.v = v; g_shop.home = h; g_shop.head = ENTITY::GET_ENTITY_HEADING(v); g_going = T("Indo para a oficina\u2026"); int patched = 0; bool menu = false;
    auto frame = [&](bool dark) { if (dark) { SetEnvironmentVariableW(L"GD_MENU_ABERTO", L"1"); cover(); blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE); } g_keys.clear(); g_tick = GetTickCount64(); if (!patched) patched = vspawn::shopPatch(dark ? 6000 : 600); scriptWait(0); return game::exists(v) && (!dark || myCar() == v); };  // no menu do jogo o motorista pode aparecer fora do carro
    std::vector<std::pair<ShopRoom, const GameShop*>> go; for (auto& r : rooms) for (auto& g : kDoors) if (!strcmp(r.name, g.name)) go.push_back({r, &g}); std::sort(go.begin(), go.end(), [&](auto& a, auto& b) { return std::hypot(a.first.at.x - h.x, a.first.at.y - h.y) < std::hypot(b.first.at.x - h.x, b.first.at.y - h.y); }); if (go.size() > 2) go.resize(2);
    const float up = std::clamp(-d.a.z, .3f, 3.f) + .15f; bool alive = true;
    for (auto& [r, g] : go) {
        util::log("oficina do jogo: %s", r.name); const double t0 = now(); double since = 0; float z = r.at.z, q = 0; bool floor = false; patched = 0;
        while (alive && now() - t0 < 25 && !vspawn::shopCame()) {  // parado do lado de dentro ate o piso e o script da oficina existirem
            putCar(v, Vector3{r.at.x, r.at.y, r.at.z + 1.5f, 0}, g_shop.head); ENTITY::FREEZE_ENTITY_POSITION(v, TRUE); if (topAt(r.at.x, r.at.y, r.at.z + 2.2f, &q) && std::fabs(q - r.at.z) < 6) { z = q; floor = true; } alive = frame(true); if (patched < 0) break; if (floor && patched > 0) { if (since == 0) since = now(); if (now() - since > 1.5) break; }
        }
        if (!alive) break; const bool early = vspawn::shopCame();  // um carro que ela ja aceita entra antes de o script ser achado: tambem vale
        if (!early && (!floor || patched <= 0)) { util::log("oficina do jogo: %s nao ficou pronta (piso %d, script %d)", r.name, floor, patched); continue; }
        ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); if (!early) putCar(v, Vector3{r.at.x, r.at.y, z + up, 0}, g_shop.head); ENTITY::SET_ENTITY_VELOCITY(v, Vector3{0, 0, 0, 0}); for (const double t = now(); alive && now() - t < 9 && !vspawn::shopCame();) alive = frame(true); util::log("oficina do jogo: solto no meio dela, recebeu %d", vspawn::shopCame());  // ela ja percebe o carro la dentro, e leva uns 3 s esvaziando a vaga
        std::vector<float> dirs; if (!vspawn::shopCame()) { if (g->x != 0) dirs.push_back(std::atan2(g->y - r.at.y, g->x - r.at.x)); else for (int i = 0; i < 8; ++i) dirs.push_back(float(i) * .7853982f); }
        for (float a : dirs) {  // de fora para dentro, 1 m por vez, solto: o jogo precisa ver o carro entrando
            const float far_ = g->x != 0 ? std::hypot(g->x - r.at.x, g->y - r.at.y) + 8 : 24;
            for (float k = far_; alive && k >= 0 && !vspawn::shopCame(); k -= 1) { const float x = r.at.x + std::cos(a) * k, y = r.at.y + std::sin(a) * k; float f = 0; if (!topAt(x, y, z + 1.6f, &f) || std::fabs(f - z) > 1.5f) continue; ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); putCar(v, Vector3{x, y, f + up, 0}, a + 1.5707963f); ENTITY::SET_ENTITY_VELOCITY(v, Vector3{0, 0, 0, 0}); for (const double t = now(); alive && now() - t < .3 && !vspawn::shopCame();) alive = frame(true); }
            if (!alive || vspawn::shopCame()) break;
        }
        for (const double t = now(); alive && now() - t < 4 && !vspawn::shopCame();) alive = frame(true);  // no meio dela, mais um pouco
        if (!alive) break; if (!vspawn::shopCame()) { util::log("oficina do jogo: %s nao reagiu ao carro", r.name); continue; }
        util::log("oficina do jogo: %s recebeu o carro", r.name); ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); SetEnvironmentVariableW(L"GD_MENU_ABERTO", nullptr); double calm = 0, off = 0, still = now(), walk = 0; const double t1 = now(); Vector3 last = ENTITY::GET_ENTITY_COORDS(v, FALSE), spot{}; bool set = false, in = false; int slow = 0, seen = 0; double told = 0, was = now(), worst = 0;
        while (alive) {  // daqui em diante a tela e do jogo. Acabou quando o carro, que ficou parado na vaga, esta fora do predio: e o jogo que o leva para fora.
            // A camera nao serve de sinal: a do menu da oficina conta como a de dirigir (visto em 27/12/2026)
            alive = frame(false); const bool drive = CAM::IS_GAMEPLAY_CAM_RENDERING(); if (drive) off = 0; else if (off == 0) off = now(); if (!menu && (vspawn::shopMenu() || (off > 0 && now() - off > 4))) { menu = true; util::log("oficina do jogo: o menu do jogo abriu (pecas pedidas: %d, camera dela: %d)", vspawn::shopMenu(), !drive); } if (!menu && now() - t1 > 45) break;
            { const double n = now(), gap = n - was; was = n; ++seen; if (gap > worst) worst = gap; if (gap > .05) ++slow; }  // a entrada: um carro que engasga aparece aqui, andando ou nao, e se foi o jogo que parou
            if (alive && !set && now() - t1 < 20 && now() - told > 1) { told = now(); const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE); util::log("oficina do jogo: entrando %.0f s: %.1f, %.1f, %.1f, %.1f m/s, quadros %d (lentos %d, pior %.0f ms)", now() - t1, c.x, c.y, c.z, ENTITY::GET_ENTITY_SPEED(v), seen, slow, worst * 1000); seen = slow = 0; worst = 0; }
            if (!alive) break; const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE); const bool inside = INTERIOR::GET_INTERIOR_FROM_ENTITY(v) != 0; if (std::hypot(c.x - last.x, c.y - last.y) > .15f) { last = c; still = now(); }
            if (menu && now() - still > 3 && (!set || (in && inside && std::hypot(c.x - spot.x, c.y - spot.y) > 1))) { set = true; spot = c; in = inside; util::log("oficina do jogo: na vaga em %.1f, %.1f (dentro %d)", c.x, c.y, inside); }
            if (set && now() - t1 > 10 && (!in || !inside) && std::hypot(c.x - spot.x, c.y - spot.y) > 3) { if (calm == 0) calm = now(); if (now() - calm > 1) { util::log("oficina do jogo: o carro saiu"); break; } } else calm = 0;
            const Vector3 m = ENTITY::GET_ENTITY_COORDS(me(), FALSE); if (set && drive && myCar() != v && std::hypot(m.x - c.x, m.y - c.y) > 10) { if (walk == 0) walk = now(); if (now() - walk > 3) break; } else walk = 0;  // foi embora a pe
        }
        break;
    }
    vspawn::shopClose(); alive = alive && myCar() == v; util::log("oficina do jogo: fim (menu %d, no carro %d), saldo %d", menu, alive, cash()); if (!alive && menu) { g_shop.on = false; if (game::exists(v)) ENTITY::FREEZE_ENTITY_POSITION(v, FALSE); return true; }  // desceu do carro: fica onde esta
    Studio s; shopLeave(s, true); dropCar(v); g_keys.clear(); SetEnvironmentVariableW(L"GD_MENU_ABERTO", nullptr); return menu;
}
// ---- a camera de cada peca. A oficina do jogo mira nos ossos do carro (roda, capo, volante...); os nomes sao os que o script dela usa
static TView tuneView(int slot) {
    if (slot < 0) return {}; const auto& t = gd::kTuneSlots[slot]; auto is = [&](std::initializer_list<uint32_t> l) { return std::find(l.begin(), l.end(), t.id) != l.end(); };
    if (t.id == 0x74d5e091 || t.id == 0x6e24e5b7) return {"steeringwheel", 0, 0, 0, 0, 0, 0, 1}; if (t.id == 0xf977af0d) return {"steeringwheel", 0, 0, 0, 0, 0, 0, 2};
    if (is({0xfb653f49, 0x1324c9da, 0xfb1f80ff, 0xda2aa669, 0xcf237743, 0xba5dedee, 0x235e97c9})) return {"engine", 0, .8f, .6f, .42f, .52f, 1.45f, 0, true}; if (t.group == 5) return {"steeringwheel", 0, 0, 0, 0, 0, 0, 3};
    if (is({0x113e14bb, 0xf58f0e57, 0x8cbb1281, 0x3e67c803, 0xd2ba6a19, 0x3db98196, 0x79259ac6})) return {"wheel_lr", 0, 0, 0, 1.95f, .10f, 1.15f}; if (is({0x7c20a488, 0x96c92330})) return {"wheel_lr", 0, 0, 0, 2.65f, .10f, 1.3f};
    if (is({0x2709d15c, 0x45331854, 0x22102152, 0xf75a745a})) return {"wheel_lf", 0, 0, 0, .45f, .10f, 1.3f}; if (t.group == 1 || is({0x814a6407, 0x3a25339a, 0xe6de018f, 0x439fddac})) return {"wheel_lf", 0, 0, 0, 1.20f, .10f, 1.15f};
    if (is({0xe7a4b1f5, 0x7057084c, 0x473ddc0c, 0x1e614435, 0x1ead7c99, 0xa8729566, 0x2b768e01, 0x3f7f3587})) return {nullptr, 0, 1, .42f, .38f, .12f, 1.75f}; if (is({0x659da09b})) return {"bonnet", 0, .75f, .7f, .35f, .45f, 1.7f};
    if (is({0x8d48fd33, 0xe646752c, 0x80116e55, 0x3850b474, 0x2a1b3fe0, 0x8d608ff1, 0x95786aeb, 0xb55e9119, 0xa111027a, 0x39352203})) return {nullptr, 0, 0, .40f, 2.76f, .12f, 1.75f}; if (is({0x1c9dd6fe, 0x5a6d7716, 0x86795afc, 0x4149e54f, 0xd450d996})) return {nullptr, 0, .12f, .6f, 2.60f, .50f, 1.95f};
    if (is({0x574ac2cd, 0x24976c6b, 0x9128a436, 0x9d8534a4, 0x12e67559, 0x90f3c780, 0x40c38113})) return {"windscreen_r", 0, .2f, .8f, 2.86f, .30f, 1.45f}; if (is({0x8cb81681, 0x97b2584c})) return {"spoiler", 0, .04f, .85f, 2.45f, .28f, 1.75f};
    if (is({0x6ae72f96, 0xae6293fd, 0x1466f110})) return {"windscreen", 0, .65f, .8f, .28f, .30f, 1.45f}; if (is({0xbc96a7e5, 0xff4fb4a6, 0x253270ab, 0xa3f3538a, 0xee6777a4})) return {nullptr, 0, .5f, 1, .65f, .48f, 2.1f};
    if (is({0xa0e3ab7f, 0x87c4912b, 0xbf7dcc43, 0xb341236f, 0x75139cd6, 0x6a3db192, 0x661831ad})) return {nullptr, -1, .5f, .5f, 1.30f, .14f, 1.9f}; if (is({0x312aab15})) return {nullptr, -1, .35f, .7f, 1.85f, .16f, 1.8f}; return {};
}
static bool boneAt(const Vehicle& v, const char* name, Vector3* o) {  // em relacao ao carro: x direita, y frente, z cima
    if (!name || !has(0x3893EDB145357016ull) || !has(0xCB97E35A7D305AF1ull)) return false; const int i = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(v, int(gd::joaat(name))); if (i < 0) return false; const Vector3 w = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(v, i), c = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float h = ENTITY::GET_ENTITY_HEADING(v), dx = w.x - c.x, dy = w.y - c.y;
    *o = {dx * std::cos(h) + dy * std::sin(h), dy * std::cos(h) - dx * std::sin(h), w.z - c.z, 0}; const Dim& d = g_t.dim; const float m = 1.2f; return std::isfinite(o->x + o->y + o->z) && std::fabs(dx) + std::fabs(dy) + std::fabs(w.z - c.z) > 0.02f && o->x > d.a.x - m && o->x < d.b.x + m && o->y > d.a.y - m && o->y < d.b.y + m && o->z > d.a.z - m && o->z < d.b.z + m;
}
static float turnNear(float to, float from) { return from + std::remainder(to - from, 6.2831853f); }
static void tuneHood(bool open) { if (g_t.hood == open || !game::exists(g_t.v)) return; g_t.hood = open; if (open && has(0x5B98DBEDAAF31C6Dull)) VEHICLE::SET_VEHICLE_DOOR_OPEN(g_t.v, 4, FALSE, TRUE); if (!open && has(0xE02F15F695C3DB46ull)) VEHICLE::SET_VEHICLE_DOOR_SHUT(g_t.v, 4, TRUE); }
static void tuneAim(int slot) {  // muda para a vista da peca que abriu
    TView w = tuneView(slot); Vector3 b{}; const bool bone = boneAt(g_t.v, w.bone, &b); if (w.in && !bone) w = TView{}; const Dim& d = g_t.dim; const float bigWheel = std::strncmp(w.bone ? w.bone : "", "wheel", 5) ? 1 : std::clamp(d.hgt() / d.wid() / 0.72f, 1.f, 1.6f);
    if (w.dist > 0 && !w.in) { if (!bone) b = {w.x * d.wid() * .5f, d.a.y + d.len() * w.y, d.a.z + d.hgt() * w.z, 0}; else if (std::strncmp(w.bone, "wheel", 5)) b.x = 0; }
    g_t.view = w; g_t.focus = b; const bool cut = (w.in != 0) != g_t.inside; g_t.inside = w.in != 0; g_t.zoomTo = 1; g_t.turnTo = turnNear(w.in == 2 ? 3.14159265f : w.in ? 0 : w.turn, g_t.turn); g_t.elTo = w.in == 2 ? -.42f : w.in == 1 ? -.40f : w.in ? -.22f : w.el; tuneHood(w.hood);
    if (cut) { g_t.turn = g_t.turnTo; g_t.el = g_t.elTo; g_t.zoom = 1; g_t.whole = w.dist > 0 ? 0.f : 1.f; g_t.at = b; g_t.dist = w.dist * d.wid() * bigWheel; } g_t.distTo = w.dist * d.wid() * bigWheel;
}
// a camera deixa o carro a direita da lista
static void tuneCamera(Studio& s, const Dim& d, float ground, bool aside) {
    auto ease = [](float& a, float b, float k) { a += (b - a) * k; }; ease(g_t.turn, g_t.turnTo, .20f); ease(g_t.zoom, g_t.zoomTo, .20f); ease(g_t.el, g_t.elTo, .20f); const Vector3 o = ENTITY::GET_ENTITY_COORDS(g_t.v, FALSE); const float h = ENTITY::GET_ENTITY_HEADING(g_t.v), ch = std::cos(h), sh = std::sin(h); auto world = [&](Vector3 l) { return Vector3{o.x + l.x * ch - l.y * sh, o.y + l.x * sh + l.y * ch, o.z + l.z, 0}; };
    if (g_t.inside) {  // dentro do carro: o olho fica parado e o mouse vira a cabeca
        const Vector3 w = g_t.focus; const int in = g_t.view.in; const Vector3 eye = in == 2 ? Vector3{0, w.y + .05f, w.z + .42f, 0} : in == 1 ? Vector3{w.x * .72f, w.y - .62f, w.z + .30f, 0} : Vector3{0, w.y - .85f, w.z + .36f, 0}; s.lens = 58 * g_t.zoom; s.cp = world(eye); const float a = h + g_t.turn, off = aside ? std::atan(.26f * std::tan(s.lens * .5f * 0.0174532925f) * ui::asp) : 0;
        s.yaw = a + off; s.pitch = std::clamp(g_t.el, -1.3f, 1.1f); s.mid = {s.cp.x - std::sin(a) * std::cos(s.pitch), s.cp.y + std::cos(a) * std::cos(s.pitch), s.cp.z + std::sin(s.pitch), 0}; if (aside) s.aim(); return;
    }
    s.lens = Studio::fov; s.frame(g_t.v, d, ground, g_t.turn, g_t.el); if (!aside) return; const float full = std::sqrt((s.cp.x - s.mid.x) * (s.cp.x - s.mid.x) + (s.cp.y - s.mid.y) * (s.cp.y - s.mid.y) + (s.cp.z - s.mid.z) * (s.cp.z - s.mid.z));
    const bool part = g_t.distTo > 0; ease(g_t.whole, part ? 0.f : 1.f, .16f); if (part) { ease(g_t.at.x, g_t.focus.x, .20f); ease(g_t.at.y, g_t.focus.y, .20f); ease(g_t.at.z, g_t.focus.z, .20f); ease(g_t.dist, g_t.distTo, .20f); }
    const Vector3 fp = world(g_t.at); auto mix = [&](float a, float b) { return a + (b - a) * g_t.whole; }; s.mid = {mix(fp.x, s.mid.x), mix(fp.y, s.mid.y), mix(fp.z, s.mid.z), 0}; float dist = std::max(.6f, mix(g_t.dist, full) * g_t.zoom);
    const float a = h + g_t.turn, el = g_t.el, dx = -std::sin(a) * std::cos(el), dy = std::cos(a) * std::cos(el), dz = std::sin(el); s.yaw = std::atan2(dx, -dy); s.pitch = -el; const float t0 = std::tan(Studio::fov * .5f * 0.0174532925f);
    // parede no caminho: a camera para antes dela e a lente abre na mesma medida, para o carro continuar inteiro
    auto place = [&](float r, float tl) { const float side = .34f * tl * ui::asp * r; return Vector3{s.mid.x + dx * r - std::cos(s.yaw) * side, s.mid.y + dy * r - std::sin(s.yaw) * side, std::max(s.mid.z + dz * r, ground + .25f), 0}; };
    float free = 1; if (g_shop.on) { const Vector3 to = place(dist, t0), up{s.mid.x, s.mid.y, std::max(s.mid.z, ground + .5f), 0}; const float len = std::sqrt((to.x - up.x) * (to.x - up.x) + (to.y - up.y) * (to.y - up.y) + (to.z - up.z) * (to.z - up.z)), hit = rayTo(up, to, g_t.v); if (hit < len - .01f) free = std::clamp((hit - .25f) / len, .15f, 1.f); }
    g_t.free = free < g_t.free ? free : g_t.free + (free - g_t.free) * .10f; const float r = dist * g_t.free, tl = std::min(t0 / g_t.free, std::tan(36 * 0.0174532925f)); s.lens = 2 * std::atan(tl) * 57.2957795f; s.cp = place(r, tl); s.aim();
}
// ---- as barras: os numeros vem da mesma funcao que a oficina do jogo chama (vspawn::statsAsk) e a escala tambem e a dela
struct TStats { float v[5] = {}; bool ok = false; }; static std::map<uint32_t, TStats> g_stats; static struct { bool off = false, asking = false, proven = false; uint32_t key = 0; double at = 0; } g_bars;
static uint32_t statsKey(const std::set<uint32_t>& p) { return partsHash(std::vector<uint32_t>(p.begin(), p.end())); }
static void tuneStats() {
    const std::wstring mark = g_dir + L"barras.txt"; static bool looked = false; if (!looked) { looked = true; if (GetFileAttributesW(mark.c_str()) != INVALID_FILE_ATTRIBUTES) { g_bars.off = true; reg::linha(reg::Aviso, "tunagem", "TUNAR-06", "o jogo fechou da ultima vez que as barras foram lidas: ficam desligadas. Apague barras.txt para tentar de novo"); } }
    if (g_bars.off) return;
    if (g_bars.asking) {
        float r[2][6] = {}; const int st = vspawn::statsPoll(r); if (!st) { if (now() - g_bars.at > 8 && !g_bars.proven) { g_bars.off = true; reg::linha(reg::Aviso, "tunagem", "TUNAR-06", "o jogo nao respondeu os numeros das barras"); DeleteFileW(mark.c_str()); } return; }
        g_bars.asking = false; TStats t; const float w[5] = {r[0][1] * .1f, r[0][3] * .1f, r[0][2] * .1f, r[1][2] * .1f, r[1][5] * 100}; t.ok = st == 1; for (int i = 0; i < 5; ++i) { t.ok = t.ok && std::isfinite(w[i]) && w[i] >= 0 && w[i] < 400; t.v[i] = std::floor(w[i]); } t.ok = t.ok && w[0] > .5f && w[1] > .5f; g_stats[g_bars.key] = t;
        if (!g_bars.proven) { g_bars.proven = true; DeleteFileW(mark.c_str()); util::log("barras: %.3f %.3f %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f %.3f %.3f: %s", r[0][0], r[0][1], r[0][2], r[0][3], r[0][4], r[0][5], r[1][0], r[1][1], r[1][2], r[1][3], r[1][4], r[1][5], t.ok ? "valem" : "nao parecem certos"); if (!t.ok) g_bars.off = true; } return;
    }
    const uint32_t k = statsKey(g_t.have); if (g_stats.count(k) || g_t.busy) return; if (!g_bars.proven) { HANDLE f = CreateFileW(mark.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f != INVALID_HANDLE_VALUE) CloseHandle(f); }
    std::string why; g_bars.key = k; g_bars.at = now(); if (vspawn::statsAsk(g_t.v, &why)) g_bars.asking = true; else { g_bars.off = true; DeleteFileW(mark.c_str()); reg::escreve(reg::Aviso, "tunagem", "TUNAR-06", "barras indisponiveis: %s", why.c_str()); }
}
static void tuneBars() {
    using namespace ui; auto a = g_stats.find(statsKey(g_t.kept)); if (a == g_stats.end() || !a->second.ok) return; auto b = g_stats.find(statsKey(g_t.have)); const TStats& was = a->second; static TStats seen; if (b != g_stats.end() && b->second.ok) seen = b->second; else if (!seen.ok) seen = was; const TStats& is = seen;
    static const struct { uint32_t label; const char* name; } kBars[] = {{0x0968799f, N_("Velocidade")}, {0x87fa1f00, N_("Acelera\u00E7\u00E3o")}, {0x2094cfec, N_("Desempenho no asfalto")}, {0x9701e5dc, N_("Desempenho na lama")}, {0x11122c71, N_("Durabilidade")}}; const float x = .700f, w = .270f, rh = .046f, h = 5 * rh + .030f, y = .875f - h; box(x, y, w, h, 0x120B20D8u, 0.014f);
    for (int i = 0; i < 5; ++i) {
        const float cy = y + .034f + float(i) * rh, bx = x + .014f, bw = w - .028f, by = cy + .014f, bh = .009f, p = std::clamp(was.v[i] / 100, 0.f, 1.f), q = std::clamp(is.v[i] / 100, 0.f, 1.f); const int diff = int(is.v[i]) - int(was.v[i]); std::string n = gameText(kBars[i].label); if (n.empty()) n = T(kBars[i].name);
        mid(cut(n, bw - .070f, .0185f, Semi), bx, cy, .0185f, kText, Semi); std::string val = fmt("%.1f", is.v[i] / 10); mid(val, bx + bw, cy, .0185f, kText, Bold, 2); if (diff) mid(fmt("%+.1f", float(diff) / 10), bx + bw - .032f, cy, .0165f, diff > 0 ? 0x7DF0A8FFu : 0xFF6B6BFFu, Bold, 2);
        box(bx, by, bw, bh, 0xFFFFFF20u, .004f); if (std::max(p, q) > .005f) box(bx, by, bw * std::max(p, q), bh, q > p ? 0x7DF0A8FFu : q < p ? 0xFF6B6BFFu : kText, .004f); if (p != q && std::min(p, q) > .005f) box(bx, by, bw * std::min(p, q), bh, kText, .004f);
    }
}
static void tuneDraw();
static void tuneStep(Studio& s, int frames) {  // espera a peca entrar com a tela viva. As teclas apertadas enquanto isso ficam para depois
    std::vector<DWORD> ks; g_t.busy = true;
    while (frames-- && game::exists(g_t.v)) { ks.insert(ks.end(), g_keys.begin(), g_keys.end()); g_keys.clear(); tuneCamera(s, g_t.dim, g_t.ground, true); tuneDraw(); s.hold(); s.stop = false; }
    g_t.busy = false; g_keys.insert(g_keys.begin(), ks.begin(), ks.end());
}
static bool tuneFit(Studio& s, int slot, uint32_t id) {  // id 0: tira a peca do encaixe
    const uint32_t which = gd::kTuneSlots[slot].id, old = g_tun->fitted(g_t.have, which); if (id == old) return true; const auto before = g_t.have;
    if (id) { addVehiclePart(g_t.v, id); tuneStep(s, 3); g_t.have = partsOf(g_t.v); if (old && g_t.have.count(id) && g_t.have.count(old)) removeVehiclePart(g_t.v, old); } else removeVehiclePart(g_t.v, old);
    tuneStep(s, 3); g_t.have = partsOf(g_t.v); if (id && old && !g_t.have.count(id) && !g_t.have.count(old)) { addVehiclePart(g_t.v, old); tuneStep(s, 3); g_t.have = partsOf(g_t.v); }  // recusou a nova e perdeu a antiga: a antiga volta
    const auto c = gd::tuneDiff(before, g_t.have); const bool ok = id ? g_t.have.count(id) > 0 || !c.in.empty() : !g_t.have.count(old); g_t.side = g_t.side || c.in.size() > 1 || c.out.size() > 1 || (id && ok && !g_t.have.count(id)); util::log("tunagem: %s, encaixe %08x, de %08x para %08x: %s (%zu entraram, %zu sairam)", g_t.name.c_str(), which, old, id, ok ? "entrou" : "recusada", c.in.size(), c.out.size()); return ok;
}
static bool tuneTo(Studio& s, const std::set<uint32_t>& want) {  // deixa o carro com exatamente estas pecas
    int n = 0; for (uint32_t w : want) if (!g_t.have.count(w)) { addVehiclePart(g_t.v, w); if (++n % 24 == 0) tuneStep(s, 1); } tuneStep(s, 3); g_t.have = partsOf(g_t.v);
    bool extra = false; for (uint32_t w : g_t.have) if (!want.count(w)) { extra = true; removeVehiclePart(g_t.v, w); } if (extra) { tuneStep(s, 3); g_t.have = partsOf(g_t.v); } g_t.side = false; return g_t.have == want;
}
static void tuneKeep(Studio& s, int slot, uint32_t id) {  // Enter: a peca olhada vira a do carro
    const uint32_t which = gd::kTuneSlots[slot].id; const std::string name = id ? g_t.rows[size_t(g_t.sel)].name : ""; g_t.tried = true;
    if (id == tuneKept(which)) { if (g_t.have != g_t.kept) tuneTo(s, g_t.kept); return tuneSay(id ? T("J\u00E1 est\u00E1 no carro") : T("J\u00E1 est\u00E1 sem esta pe\u00E7a")); }
    if (auto f = g_tSets.find(which); !id && f != g_tSets.end()) { auto want = g_t.kept; for (uint32_t w : f->second.diff.in) want.erase(w); want.insert(f->second.diff.out.begin(), f->second.diff.out.end()); g_tSets.erase(f); const bool ok = tuneTo(s, want); g_t.kept = g_t.have; return tuneSay(ok ? T("Pe\u00E7a tirada") : cod("TUNAR-01", T("Algumas pe\u00E7as n\u00E3o voltaram"))); }
    if (g_t.side) tuneTo(s, g_t.kept);  // uma peca olhada antes levou outras junto: parte do que estava confirmado
    if (!tuneFit(s, slot, id)) return tuneSay(cod("TUNAR-01", T("O jogo n\u00E3o aceitou esta pe\u00E7a neste carro"))); g_tSets.erase(which); if (id && !g_t.have.count(id)) g_tSets[which] = {id, gd::tuneDiff(g_t.kept, g_t.have)}; g_t.kept = g_t.have; tuneSay(id ? T("{0}: colocado", name) : T("Pe\u00E7a tirada"));
}
static void tuneLook(Studio& s) {  // parou numa opcao: ela aparece no carro, sem confirmar. Voltar sem Enter devolve a de antes
    if (g_t.slot < 0) { if (g_t.have != g_t.kept && !tuneTo(s, g_t.kept)) { util::log("tunagem: %zu pecas confirmadas, %zu no carro", g_t.kept.size(), g_t.have.size()); g_t.kept = g_t.have; tuneSay(cod("TUNAR-01", T("Algumas pe\u00E7as n\u00E3o voltaram"))); tuneRoot(); } return; }
    if (g_t.sel != g_t.seen) { g_t.seen = g_t.sel; g_t.seenAt = now(); g_t.tried = false; } if (g_t.tried || now() - g_t.seenAt < 0.10) return;
    g_t.tried = true; const TRow r = g_t.rows[size_t(std::min(g_t.sel, int(g_t.rows.size()) - 1))]; if (r.kind != 5 && r.kind != 6) return; const uint32_t id = r.kind == 6 ? r.id : 0;
    if (g_t.side || id == tuneKept(gd::kTuneSlots[r.slot].id)) { if (g_t.have != g_t.kept) tuneTo(s, g_t.kept); g_t.side = false; } if (id != tuneKept(gd::kTuneSlots[r.slot].id) && !tuneFit(s, r.slot, id)) tuneSay(T("O jogo n\u00E3o aceitou esta pe\u00E7a neste carro"));
}
static void tuneDrop() {  // o mod sai no meio (Insert): a peca que so estava sendo olhada nao fica
    if (!game::exists(g_t.v)) return; const auto h = partsOf(g_t.v); if (h.empty() || h == g_t.kept) return; for (uint32_t w : g_t.kept) if (!h.count(w)) addVehiclePart(g_t.v, w); for (uint32_t w : h) if (!g_t.kept.count(w)) removeVehiclePart(g_t.v, w);
}
static void tuneUndo(Studio& s) {
    const bool ok = tuneTo(s, g_t.first); g_tSets.clear(); g_t.kept = g_t.have; tuneSay(ok ? T("O carro voltou a ser como estava") : cod("TUNAR-01", T("Algumas pe\u00E7as n\u00E3o voltaram"))); tuneRoot();
}
static void tuneEnter() {
    if (g_t.sel >= int(g_t.rows.size())) return; const TRow r = g_t.rows[size_t(g_t.sel)]; if (r.kind == 1) return tuneSlot(r.slot); if (r.kind == 4) { g_t.done = true; return; }
    g_t.wants = true;  // quem espera quadros roda fora do desenho, em tuneRun
}
static void tuneBack() { if (g_t.slot >= 0) { tuneRoot(); tuneAim(-1); } else g_t.done = true; }
static void tuneKey(DWORD k) {
    if (int(k) == g_key) { g_t.done = true; return; }
    switch (k) {
    case VK_LEFT: case VK_GAMEPAD_DPAD_LEFT: tuneMove(-1, 0); break; case VK_RIGHT: case VK_GAMEPAD_DPAD_RIGHT: tuneMove(1, 0); break; case VK_UP: case VK_GAMEPAD_DPAD_UP: tuneMove(0, -1); break; case VK_DOWN: case VK_GAMEPAD_DPAD_DOWN: tuneMove(0, 1); break;
    case VK_RETURN: case VK_GAMEPAD_A: tuneEnter(); break; case VK_BACK: case VK_ESCAPE: case VK_GAMEPAD_B: tuneBack(); break;
    case 'Q': case VK_GAMEPAD_LEFT_SHOULDER: g_t.turnTo -= 0.35f; break; case 'E': case VK_GAMEPAD_RIGHT_SHOULDER: g_t.turnTo += 0.35f; break;
    case 'Z': case VK_GAMEPAD_Y: g_t.zoomTo = g_t.zoomTo > 0.9f ? 0.72f : g_t.zoomTo > 0.6f ? 0.5f : 1.f; break; case 'R': case VK_GAMEPAD_RIGHT_THUMBSTICK_BUTTON: tuneAim(g_t.slot); break; default: break;
    }
}
static void tuneDraw() {
    using namespace ui; hits.clear(); screenShape(); const float x = 0.030f, y = 0.050f, w = 0.300f, h = 0.825f, top = y + 0.112f, area = h - 0.126f; box(x, y, w, h, 0x1F1530F0u, 0x120B20F0u, false, 0.016f); box(x, y, w, h, 0xFF4D9D90u, 0x9B5CFF90u, true, 0.016f, 0.0018f);
    mid(g_t.slot < 0 ? T("OFICINA") : cut(T(gd::kTuneSlots[g_t.slot].name), w - 0.030f, 0.034f, Bold), x + 0.015f, y + 0.036f, 0.034f, kText, Bold); mid(cut(g_t.mine ? g_t.name : T("{0}: n\u00E3o \u00E9 um carro guardado seu, a tunagem some com ele", g_t.name), w - 0.030f, 0.019f), x + 0.015f, y + 0.074f, 0.019f, kSun);
    const int n = int(g_t.rows.size()), cols = g_t.grid ? kTuneCols : 1; const float gap = 0.005f, cw = (w - 0.030f - gap * float(cols - 1)) / float(cols), rh = g_t.grid ? cw * asp + gap * asp : 0.0388f; const float room = g_t.grid ? area - 0.045f : area; const int vis = std::max(1, int(room / rh)), lines = (n + cols - 1) / cols; int first = int(g_t.scroll); const int line = g_t.sel / cols;
    if (line < first + 1) first = line - 1; if (line >= first + vis) first = line - vis + 1; first = std::clamp(first, 0, std::max(0, lines - vis)); g_t.scroll = float(first);
    for (int i = first * cols; i < std::min(n, (first + vis) * cols); ++i) {
        const TRow& r = g_t.rows[size_t(i)]; const bool on = i == g_t.sel; const float cx = x + 0.015f + float(i % cols) * (cw + gap), ry = top + float(i / cols - first) * rh; const bool fitted = r.kind == 6 ? g_t.kept.count(r.id) > 0 || tuneKept(gd::kTuneSlots[r.slot].id) == r.id : r.kind == 5 && !tuneKept(gd::kTuneSlots[r.slot].id);
        if (g_t.grid) { const float ch = cw * asp; if (on) box(cx - 0.0025f, ry - 0.0025f * asp, cw + 0.005f, ch + 0.005f * asp, kText, 0.009f); box(cx, ry, cw, ch, r.rgb < 0 ? 0x3A2A55FFu : uint32_t(r.rgb) << 8 | 0xFF, 0.008f); if (fitted) { box(cx + cw / 2 - 0.004f, ry + ch / 2 - 0.004f * asp, 0.008f, 0.008f * asp, 0x120B20FFu, 0.02f); box(cx + cw / 2 - 0.0025f, ry + ch / 2 - 0.0025f * asp, 0.005f, 0.005f * asp, kText, 0.02f); } hit(cx, ry, cw, ch, [i](bool k) { g_t.sel = i; if (k) tuneEnter(); }); continue; }
        const float cy = ry + (rh - 0.005f) / 2; if (!r.kind) { mid(r.name, cx + 0.002f, cy + 0.004f, 0.0180f, kSun, Bold); continue; }
        if (on) hot(cx, ry, cw, rh - 0.005f, 0.008f); else box(cx, ry, cw, rh - 0.005f, 0xFFFFFF10, 0.008f); std::string val; if (fitted) val = T("NO CARRO"); else if (r.kind == 1) { const uint32_t cur = tuneKept(gd::kTuneSlots[r.slot].id); if (const gd::TunePart* p = g_tun->find(cur)) val = partName(*p); if (!cur) val = T("Sem"); }
        val = cut(val, r.kind == 1 ? 0.115f : 0.09f, 0.0165f); const float vw = val.empty() ? 0 : tw(val, 0.0165f) + 0.008f; mid(cut(r.name, cw - 0.018f - vw, 0.0205f, on ? Bold : Semi), cx + 0.008f, cy, 0.0205f, on ? kText : kDim, on ? Bold : Semi); if (!val.empty()) mid(val, cx + cw - 0.008f, cy, 0.0165f, on ? kText : fitted ? 0x7DF0A8FF : kLow, Semi, 2);
        hit(cx, ry, cw, rh - 0.005f, [i](bool k) { g_t.sel = i; if (k) tuneEnter(); });
    }
    if (g_t.grid && g_t.sel < n) mid(cut(g_t.rows[size_t(g_t.sel)].name, w - 0.030f, 0.021f, Bold), x + 0.015f, y + h - 0.028f, 0.021f, kText, Bold);
    if (lines > vis) { const float bx = x + w - 0.008f; box(bx, top, 0.0025f, room, 0xFFFFFF18, 0.003f); box(bx, top + room * float(first) / float(lines), 0.0025f, room * float(vis) / float(lines), kPink, 0.003f); }
    float kx = x; const float fy = 0.914f; auto hint = [&](const std::string& k, const std::string& pad, const std::string& t) { kx += keycap(k, pad, kx, fy) + 0.005f; mid(t, kx, fy, 0.0175f, kText); kx += tw(t, 0.0175f) + 0.016f; };
    box(x - 0.010f, fy - 0.026f, 0.62f, 0.052f, 0x120B20C8u, 0.012f); hint(T("Setas"), "L", T("mover")); hint("Enter", "A", g_t.slot < 0 ? T("escolher") : T("colocar")); if (g_pad) { hint("", "LB", ""); kx -= 0.013f; hint("", "RB", T("girar")); }  if (!g_pad) hint("Mouse", "", T("arraste para ver o carro")); hint("Z", "Y", T("aproximar")); hint("Backspace", "B", g_t.slot < 0 ? T("terminar") : T("voltar"));
    if (now() - g_t.msgAt < 5) { const std::string s = cut(g_t.msg, 0.50f, 0.021f, Bold); const float mw = tw(s, 0.021f, Bold) + 0.026f; hot(0.67f - mw / 2, 0.060f, mw, 0.042f); mid(s, 0.67f, 0.081f, 0.021f, kText, Bold, 1); }
    tuneBars(); if (!g_t.busy) pointer(tuneBack, [](int d) { if (g_mouseX > kTuneEdge) g_t.zoomTo = std::clamp(g_t.zoomTo * (d > 0 ? 1.12f : 1 / 1.12f), .35f, 1.6f); else tuneMove(0, d); });
}
static void tuneMouse() {  // segurar um botao fora da lista e arrastar gira a camera; um clique direito parado ali volta
    static float mx = 0, my = 0, went = 0; static uint32_t was = 0; VhMouse m{}; m.size = sizeof m; if (!getMouseState(&m) || !m.inside) { g_t.drag = false; was = 0; return; } const uint32_t b = m.buttons & 7;
    if (b && !was) { g_t.drag = m.x > kTuneEdge; went = 0; } if (g_t.drag && b) { const float dx = m.x - mx, dy = m.y - my; went += std::fabs(dx) + std::fabs(dy); g_t.turnTo += dx * (g_t.inside ? 2.6f : -4.6f); g_t.elTo += dy * (g_t.inside ? 1.7f : 2.4f); } if (!b && was) { if (g_t.drag && went < .006f && (was & 2)) tuneBack(); g_t.drag = false; } was = b; mx = m.x; my = m.y;
}
static void tuneRun(Studio& s, const Dim& d, float ground) {
    const Vehicle v = g_t.v; double clear = 0; while (!g_t.done && game::exists(v) && myCar() == v) {
        tickPad(); std::vector<DWORD> ks; ks.swap(g_keys); for (DWORD k : ks) if (!g_t.done) tuneKey(k);  // antes do hold(), que esvazia a fila
        VhPad p{}; if (g_pad && getPadState(&p)) { if (std::abs(int(p.thumbRX)) > 9000) g_t.turnTo += float(p.thumbRX) / 32767.f * (g_t.inside ? -.03f : .05f); if (std::abs(int(p.thumbRY)) > 9000) g_t.elTo += float(p.thumbRY) / 32767.f * (g_t.inside ? .02f : -.025f); if (p.rightTrigger > 40) g_t.zoomTo *= .985f; if (p.leftTrigger > 40) g_t.zoomTo *= 1.015f; }
        tuneMouse(); g_t.elTo = g_t.inside ? std::clamp(g_t.elTo, -1.2f, 1.f) : std::clamp(g_t.elTo, .02f, 1.25f); g_t.zoomTo = std::clamp(g_t.zoomTo, .35f, 1.6f); if (now() >= clear) { clear = now() + .4; s.clearView(v, 45); } tuneStats();
        if (g_t.wants) { g_t.wants = false; const TRow r = g_t.rows[size_t(std::min(g_t.sel, int(g_t.rows.size()) - 1))]; tuneDraw(); if (r.kind == 5 || r.kind == 6) tuneKeep(s, r.slot, r.kind == 6 ? r.id : 0); if (r.kind == 3) tuneUndo(s); if (r.kind == 2) { const size_t was = g_notes.size(); maxPerf(); g_t.kept = g_t.have = partsOf(v); if (g_notes.size() > was) { g_t.msg = g_notes.back().msg; g_t.msgAt = now(); g_notes.pop_back(); } tuneRoot(); } continue; }
        tuneLook(s); tuneCamera(s, d, ground, true); tuneDraw(); s.hold(); s.stop = false; g_tick = GetTickCount64();
    }
    if (game::exists(v) && g_t.have != g_t.kept) tuneTo(s, g_t.kept);  // saiu olhando uma peca
}
static void tune() {
    const Vehicle v = myCar(); const Ped p = me(); if (!v.valid()) return toast(T("Entre num carro primeiro")); if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != p) return toast(T("Sente no lugar do motorista para tunar"));
    if (PLAYER::GET_PLAYER_WANTED_LEVEL(p) > 0) return toast(T("Despiste a pol\u00EDcia antes de tunar")); if (ENTITY::GET_ENTITY_SPEED(v) > 1.5f) return toast(T("Pare o carro antes de tunar"));
    if (!g_data || g_data->cat.models.empty()) return toast(T("O cat\u00E1logo ainda n\u00E3o abriu")); if (!tuneData()) return toast(cod("TUNAR-03", T("Falta o arquivo tunagem.txt na pasta GD Garage")));
    g_t = Tuner{}; g_tSets.clear(); g_t.v = v; const uint64_t k = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); for (auto& q : g_data->cat.models) if (modelKey(q.second.first) == k) { g_t.model = q.second.first; g_t.name = q.second.second; } if (g_t.model.empty()) return toast(T("N\u00E3o conhe\u00E7o este ve\u00EDculo")); for (char& c : g_t.model) if (c >= 'A' && c <= 'Z') c += 32;
    g_t.first = g_t.kept = g_t.have = partsOf(v); if (g_t.first.size() < 20) return toast(cod("TUNAR-01", T("O jogo n\u00E3o deixa mudar as pe\u00E7as deste ve\u00EDculo")));
    tuneBest(k); int64_t guid = 0; float best = 0.75f; if (!isCopy(v)) for (auto& s : g_data->mine) if (modelKey(s.modelName) == k) { std::vector<uint32_t> want = s.parts; const float l = likeness(v, want); if (l > best) { best = l; guid = s.guid; g_t.mine = true; } }
    util::log("tunagem: %s (%s), %zu pecas, %s", g_t.name.c_str(), g_t.model.c_str(), g_t.first.size(), g_t.mine ? "carro seu" : "nao esta no save"); tuneRoot(); std::string bad; alignas(16) Vehicle tow[2] = {}; if ((VEHICLE::GET_VEHICLE_TRAILER_VEHICLE(v, reinterpret_cast<Any>(tow)) && game::exists(tow[0])) || game::exists(VEHICLE::GET_ENTITY_ATTACHED_TO_TOW_TRUCK(v))) return toast(T("Solte o reboque antes de tunar")); bool real = false;
    try { real = shopGame(v, dims(k)); } catch (const std::exception& e) { vspawn::shopClose(); util::log("oficina do jogo: %s", e.what()); }
    if (!game::exists(v)) return; if (!real) toast(cod("TUNAR-07", T("A oficina do jogo n\u00E3o abriu. Usei a tela do GD Garage")));
    if (!real) { Studio s; g_back.begin(s, p); g_held = v; ENTITY::FREEZE_ENTITY_POSITION(v, TRUE); SetEnvironmentVariableW(L"GD_MENU_ABERTO", L"1"); g_tuning = true; const Dim d = dims(k); g_t.dim = d; bool shop = false; try { shop = !g_shopHere && shopEnter(s, v, d); if (!shop) shopLeave(s, true); } catch (const std::exception& e) { shopLeave(s, false); util::log("oficina: %s", e.what()); } s.quiet = false; ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
      const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, FALSE); const float ground = floorAt(c, c.z); g_t.ground = ground; if (!shop && !g_shopHere) tuneSay(cod("TUNAR-05", T("N\u00E3o consegui entrar na oficina: a tunagem abriu aqui mesmo")));
      s.line = T("Abrindo a oficina\u2026"); s.clearView(v, 25); screenShape(); tuneCamera(s, d, ground, false); bool cam = false;
      try { cam = s.look(); s.quiet = true; s.lens = Studio::fov; if (cam && !s.stop) { tuneAim(-1); tuneRun(s, d, ground); } } catch (const std::exception& e) { bad = e.what(); }
      if (!cam && !s.stop) bad = "camera"; g_tuning = false; tuneHood(false); s.unhide(); if (g_shop.on) { g_going = T("Voltando para onde voc\u00EA estava\u2026"); cover(); s.drop(); shopLeave(s, true); s.quiet = false; } dropCar(v); g_back.end(true); g_keys.clear(); SetEnvironmentVariableW(L"GD_MENU_ABERTO", nullptr); ui::hits.clear(); }
    if (bad == "camera") return toast(cod("TUNAR-04", T("A c\u00E2mera n\u00E3o ligou aqui. Tente num lugar aberto"))); if (!bad.empty()) reg::linha(reg::Erro, "tunagem", "MENU-01", bad);
    if (!game::exists(v)) return; gd::TuneCheck c = gd::tuneDiff(g_t.first, partsOf(v)); if (c.in.empty() && c.out.empty()) return; if (!g_t.mine) return toast(T("Tunagem pronta, mas {0} n\u00E3o \u00E9 um carro guardado seu e ela n\u00E3o fica no save", g_t.name));
    c.guid = guid; c.name = g_t.name; try { const auto f = gd::findSaves(g_dir); if (!f.empty()) c.time = f[0].time; } catch (const std::exception&) {} bool joined = false; for (auto& q : g_tuneChecks) if (q.guid == guid) { q = gd::tuneJoin(q, c); joined = true; } if (!joined) g_tuneChecks.push_back(c); g_tuneWait = true; markSaved();
    toast(T("Tunagem de {0} pronta. Salve o jogo para ela ficar: o menu confere o save e avisa", g_t.name));
}
static void tuneStored(const gd::Stored& s) {  // o carro escolhido na lista: vem ate voce, com voce dentro, e a oficina abre
    const uint64_t key = modelKey(s.modelName); auto inIt = [&] { const Vehicle c = myCar(); return c.valid() && !isCopy(c) && vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, c) == key && likeness(c, s.parts) >= 0.75f; };  // o carro em que voce esta vale mais que um igual por perto
    if (!inIt()) {
        if (myCar().valid()) return toast(T("Saia deste carro primeiro: {0} vem at\u00E9 voc\u00EA e a oficina abre", s.name)); callReal(s);
        if (!inIt()) { const Vehicle v = findReal(s, false); if (!v.valid() || VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1).valid()) return; const Vector3 a = ENTITY::GET_ENTITY_COORDS(v, FALSE), b = ENTITY::GET_ENTITY_COORDS(me(), FALSE); if (std::hypot(a.x - b.x, a.y - b.y) > 25) return; PED::SET_PED_INTO_VEHICLE(me(), v, -1); for (const double t0 = now(); now() - t0 < 3 && myCar() != v;) pause(1); if (myCar() != v) return toast(cod("CHAMAR-04", T("Achei {0}, mas n\u00E3o consegui entrar nele", s.name))); }
        for (const double t0 = now(); now() - t0 < 3 && ENTITY::GET_ENTITY_SPEED(myCar()) > 1;) pause(1); pause(20);
    }
    tune();
}
static void checkTunes() {  // o save mudou depois da tunagem: ela esta la?
    for (size_t i = 0; i < g_tuneChecks.size();) { const gd::TuneCheck c = g_tuneChecks[i]; if (g_data->time == c.time) { ++i; continue; } g_tuneChecks.erase(g_tuneChecks.begin() + long(i)); const gd::Stored* s = stored(c.guid); const bool ok = s && gd::tuneSaved(c, s->parts);
        util::log("tunagem: %s no save: %s (%zu novas, %zu tiradas)", c.name.c_str(), !s ? "carro nao encontrado" : ok ? "gravada" : "diferente", c.in.size(), c.out.size()); toast(ok ? T("A tunagem de {0} est\u00E1 gravada no save", c.name) : cod("TUNAR-02", T("A tunagem de {0} n\u00E3o apareceu no save", c.name))); }
    g_tuneWait = !g_tuneChecks.empty(); if (g_tuneWait) g_waitSave = true;
}

// ============================================================ teclas e laco
static void onKey(DWORD k, WORD, BYTE, BOOL, BOOL, BOOL was, BOOL up) { if (!up) useDevice(k >= VK_GAMEPAD_A && k <= 0xDA); if (up || g_keys.size() > 40) return; const bool rep = k == VK_BACK || (k >= VK_LEFT && k <= VK_DOWN) || (k >= VK_GAMEPAD_DPAD_UP && k <= VK_GAMEPAD_DPAD_RIGHT); if (!was || ((rep || (g_tuning && (k == 'Q' || k == 'E'))) && (g_open || g_tuning))) g_keys.push_back(k); }
static void openMenu() {
    g_open = true; g_typing = g_confirm = g_ask = g_gar = g_plateOn = g_actOn = false; g_opened = now(); g_pend = gd::readPending(g_dir); reload(); reg::escreve(reg::Info, "menu", "", "menu aberto pelo %s", g_pad ? "controle" : "teclado");
}
static void typeChar(char c) {
    if (g_plateOn) { if (g_plateTxt.size() >= 8) return; if (c >= 'a' && c <= 'z') c = char(c - 32); if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ') g_plateTxt += c; }
    else if (g_find.size() < 24) { g_find += c; g_sel = 0; g_scroll = 0; }
}
static void erase() { if (g_plateOn) { if (!g_plateTxt.empty()) g_plateTxt.pop_back(); return; } while (!g_find.empty() && (uint8_t(g_find.back()) & 0xC0) == 0x80) g_find.pop_back(); if (!g_find.empty()) g_find.pop_back(); g_sel = 0; g_scroll = 0; }
static void finish() { if (g_plateOn) return savePlate(); g_typing = false; if (!g_find.empty() && !list().empty()) { g_inCats = false; g_sel = 0; } }
static void key(DWORD k) {
    if (int(k) == g_key && !(g_open && g_plateOn && g_key >= 0x20 && g_key < 0x5B && g_key != VK_DELETE)) { if (g_open) g_open = false; else openMenu(); return; }
    if (!g_open) return;
    if (g_plateOn || g_typing) switch (k) {  // o controle, com o teclado na tela
        case VK_GAMEPAD_A: if (g_oskSel == 37) typeChar(' '); else if (g_oskSel == 38) erase(); else if (g_oskSel == 39) finish(); else typeChar(kOskKeys[g_oskSel]); return; case VK_GAMEPAD_X: return erase(); case VK_GAMEPAD_Y: return typeChar(' '); case VK_GAMEPAD_RIGHT_TRIGGER: return finish();
        case VK_GAMEPAD_B: if (g_plateOn) g_plateOn = false; else { g_find.clear(); g_typing = false; } return; case VK_GAMEPAD_DPAD_LEFT: return move(-1, 0); case VK_GAMEPAD_DPAD_RIGHT: return move(1, 0); case VK_GAMEPAD_DPAD_UP: return move(0, -1); case VK_GAMEPAD_DPAD_DOWN: return move(0, 1); default: if (k >= VK_GAMEPAD_A && k <= 0xDA) return; }
    if (g_plateOn) {
        if (k == VK_ESCAPE) g_plateOn = false; else if (k == VK_RETURN) savePlate(); else if (k == VK_BACK) { if (g_plateTxt.empty()) g_plateOn = false; else erase(); }
        else { char b[16] = {}; const int n = keyToText(k, b, sizeof b); if (n == 1) typeChar(b[0]); } return;
    }
    if (g_typing) {
        if (k == VK_ESCAPE) { g_find.clear(); g_typing = false; } else if (k == VK_RETURN || k == VK_DOWN) finish(); else if (k == VK_BACK) erase();
        else { char b[16] = {}; const int n = keyToText(k, b, sizeof b); if (n > 0 && uint8_t(b[0]) >= 32 && g_find.size() < 24) { g_find += b; g_sel = 0; g_scroll = 0; } } return;
    }
    const bool pop = g_actOn || g_ask || g_gar || g_confirm;
    switch (k) {
    case VK_LEFT: case VK_GAMEPAD_DPAD_LEFT: move(-1, 0); break; case VK_RIGHT: case VK_GAMEPAD_DPAD_RIGHT: move(1, 0); break; case VK_UP: case VK_GAMEPAD_DPAD_UP: move(0, -1); break; case VK_DOWN: case VK_GAMEPAD_DPAD_DOWN: move(0, 1); break;
    case VK_RETURN: case VK_GAMEPAD_A: enter(); break; case VK_BACK: case VK_ESCAPE: case VK_GAMEPAD_B: back(); break;
    case VK_PRIOR: case VK_GAMEPAD_LEFT_TRIGGER: for (int i = 0; i < 3; ++i) move(0, -1); break; case VK_NEXT: case VK_GAMEPAD_RIGHT_TRIGGER: for (int i = 0; i < 3; ++i) move(0, 1); break;
    case 'Q': case VK_GAMEPAD_LEFT_SHOULDER: if (!pop) go((g_tab + TCount - 1) % TCount); break; case 'E': case VK_GAMEPAD_RIGHT_SHOULDER: if (!pop) go((g_tab + 1) % TCount); break;
    case VK_GAMEPAD_X: if (!pop) { if (g_tab == TMine) key('G'); else if (g_tab == TCat) { g_typing = g_inCats = true; g_oskSel = 10; } } break;
    case VK_GAMEPAD_Y: if (!pop && (g_tab == TMine || g_tab == TCat)) key('R'); break;  // foto nas duas abas
    case 'F': if (g_tab == TCat && !pop) { g_typing = true; g_inCats = true; } break;
    case 'P': if (g_tab == TMine && !pop) askPlate(); break;
    case 'C': if (g_tab == TMine && !pop && g_data && g_sel < int(g_data->mine.size())) callStored(g_data->mine[size_t(g_sel)]); break;
    case 'G': if (g_tab == TMine && !pop) askGarage(g_data && g_sel < int(g_data->mine.size()) ? g_data->mine[size_t(g_sel)].guid : 0); break;
    case 'R': if (g_tab == TMine && !pop) shootMine(true); else if (g_tab == TCat && !pop && !g_inCats && g_data && g_sel < int(list().size())) shoot({*list()[size_t(g_sel)]}); break;
    default: break;
    }
}
// ---- controle: a combinacao que abre o menu e o analogico, com repeticao
static void tickPad() {
    VhPad p{}; if (!getPadState(&p)) return; static bool both = false; const Combo& c = kCombos[g_o.combo];
    if (p.buttons || p.leftTrigger > 40 || p.rightTrigger > 40 || std::max({std::abs(int(p.thumbLX)), std::abs(int(p.thumbLY)), std::abs(int(p.thumbRX)), std::abs(int(p.thumbRY))}) > 13000) { if (!g_pad) useDevice(true); }  // vale tambem com o menu fechado
    if (!g_open && !g_tuning) { const bool b = c.hold && (p.buttons & (c.hold | c.press)) == (c.hold | c.press); if (c.hold && (p.buttons & c.hold) == c.hold) holdPad(c.press); if (b && !both) { useDevice(true); openMenu(); } both = b; return; }
    both = true; holdPad(0xF3EF | VH_PADMASK_LT | VH_PADMASK_RT | VH_PADMASK_LEFT_STICK | VH_PADMASK_RIGHT_STICK);  // tudo menos Start, que o jogo nao larga
    static int dir = 0; static double next = 0; const int x = p.thumbLX, y = p.thumbLY; const bool away = std::max(std::abs(x), std::abs(y)) > (dir ? 13000 : 18000); const int d = !away ? 0 : std::abs(x) > std::abs(y) ? (x < 0 ? 1 : 2) : (y > 0 ? 3 : 4);
    if (d != dir) { dir = d; next = now() + 0.38; if (d) { useDevice(true); move(d == 1 ? -1 : d == 2 ? 1 : 0, d == 3 ? -1 : d == 4 ? 1 : 0); } } else if (d && now() >= next) { next = now() + 0.11; move(d == 1 ? -1 : d == 2 ? 1 : 0, d == 3 ? -1 : d == 4 ? 1 : 0); }
}
// ---- pausa: com o menu aberto o tempo do jogo para. SET_GAME_PAUSED nao serve: para os scripts e o proprio menu junto.
// SET_TIME_SCALE(0) sozinho vira camera lenta (1%), porque o jogo tem um tempo minimo por quadro (1/3000 s). Enquanto o menu esta aberto esse minimo
// fica em 1/1000000 s. Nao e zero porque o jogo divide por ele. O lugar e achado pelo codigo em volta e so vale se o valor for o esperado: senao, fica nos 1%
static bool g_frozen = false; static float* g_minStep = nullptr; constexpr uint32_t kMinStep = 0x39AEC33E;
static void findMinStep() {
    int n = 0; auto* p = static_cast<uint8_t*>(patternFind("C5 FA 10 1D ? ? ? ? C5 F2 C2 CB 01 C4 E3 79 4A C3 10 C5 FA 59 C2", &n)); int32_t rel = 0; uint32_t v = 0; size_t size = 0; auto* img = static_cast<uint8_t*>(getGameImage(&size));
    if (p && n == 1 && img && memRead(p + 4, &rel, sizeof rel)) { uint8_t* q = p + 8 + rel; if (q >= img && q + sizeof v <= img + size && memRead(q, &v, sizeof v) && v == kMinStep) g_minStep = reinterpret_cast<float*>(q); }
    reg::escreve(g_minStep ? reg::Info : reg::Aviso, "menu", g_minStep ? "" : "MENU-04", g_minStep ? "pausa completa disponivel" : "tempo minimo do jogo nao encontrado (%d, %08x): com o menu aberto o jogo fica a 1%%", n, v);
}
static void minStep(uint32_t bits) { if (g_minStep && !memWrite(g_minStep, &bits, sizeof bits)) { static bool dito = false; if (!dito) reg::linha(reg::Aviso, "menu", "MENU-04", "nao consegui mudar o tempo minimo do jogo"); dito = true; } }
static void freeze(bool on) {
    if (on) { MISC::SET_TIME_SCALE(0.f); minStep(0x358637BD); g_frozen = true; }  // 0.000001f
    else if (g_frozen) { minStep(kMinStep); MISC::SET_TIME_SCALE(1.f); g_frozen = false; }
}
// ---- vigia: outra thread, porque na tela de pausa do jogo os scripts (e o menu) param.
// Se a tecla do menu for apertada la, ele fecha a tela de pausa com Esc e o menu abre em seguida, com a pausa do mod. Tambem percebe quando a pessoa salva
static std::atomic<bool> g_busy{false}, g_ready{false}, g_wantOpen{false}, g_wantPad{false}, g_quit{false}; static HANDLE g_watch = nullptr;
static bool sleepOk(int ms) { for (; ms > 0 && !g_quit; ms -= 20) Sleep(20); return !g_quit; }
static bool gameInFront() { DWORD pid = 0; const HWND h = GetForegroundWindow(); return h && GetWindowThreadProcessId(h, &pid) && pid == GetCurrentProcessId(); }
static void tapEscape() { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = VK_ESCAPE; i.ki.wScan = WORD(MapVirtualKeyW(VK_ESCAPE, MAPVK_VK_TO_VSC)); SendInput(1, &i, sizeof i); Sleep(70); i.ki.dwFlags = KEYEVENTF_KEYUP; SendInput(1, &i, sizeof i); }
static DWORD WINAPI watcher(LPVOID) {
    using GetPad = DWORD(WINAPI*)(DWORD, XINPUT_STATE*); GetPad pad = nullptr; if (HMODULE x = LoadLibraryW(L"xinput1_4.dll")) pad = reinterpret_cast<GetPad>(reinterpret_cast<void*>(GetProcAddress(x, "XInputGetState")));
    bool was = true; ULONGLONG nextSave = 0; uint64_t seen = 0;
    while (sleepOk(30)) {
        const ULONGLONG t = GetTickCount64();
        if (g_waitSave && t >= nextSave) { nextSave = t + 3000; const uint64_t s = gd::saveStamp(g_dir); if (s && s != g_stamp) { if (s == seen) { g_stamp = s; g_waitSave = false; g_saved = true; } seen = s; } }  // so vale quando para de mudar: a gravacao terminou
        if (!g_ready || g_busy || t - g_tick < 400 || !gameInFront()) { was = true; continue; }
        const Combo c = kCombos[std::clamp(g_o.combo, 0, kComboN - 1)]; bool byPad = false; if (pad && c.hold) for (DWORD i = 0; i < 4; ++i) { XINPUT_STATE s{}; if (pad(i, &s) == ERROR_SUCCESS) byPad = byPad || (s.Gamepad.wButtons & (c.hold | c.press)) == (c.hold | c.press); if (t % 1000 > 60 && i == 0) break; }
        const bool down = (GetAsyncKeyState(g_key) & 0x8000) || byPad; if (!down || was) { was = down; continue; } was = true; const ULONGLONG before = g_tick; g_wantPad = byPad; bool ok = false; reg::linha(reg::Info, "menu", "", "menu pedido com o jogo pausado: fechando a tela de pausa");
        for (int i = 0; i < 5 && !ok && !g_quit && gameInFront(); ++i) { tapEscape(); for (int k = 0; k < 45 && !(ok = g_tick != before) && sleepOk(20); ++k) {} }
        if (ok) g_wantOpen = true; else reg::linha(reg::Erro, "menu", "MENU-02", "a tela de pausa nao fechou");
    }
    return 0;
}
// ---- o que mudou no save depois da ultima leitura
static void onLoaded() {
    try { g_done = gd::readChanges(g_dir); } catch (const std::exception& e) { reg::linha(reg::Erro, "troca", "TROCA-22", e.what()); } g_tell = false; for (auto& c : g_done) g_tell = g_tell || !c.told;
    if (g_pulled && g_data->time != g_pulledAt) { if (!stored(g_pulled)) toast(cod("CHAMAR-06", T("{0} n\u00E3o aparece mais no save. N\u00E3o salve por cima e carregue um save anterior", g_pulledName))); else util::log("garagem: %s continua no save", g_pulledName.c_str()); g_pulled = 0; }
    bool moved = false; for (auto& s : g_data->mine) { auto f = g_mine.find(s.guid); if (f != g_mine.end() && f->second.adopt && f->second.hash != partsHash(s.parts)) { f->second.hash = partsHash(s.parts); f->second.adopt = false; moved = true; } } if (moved) writeMine();
    if (g_data->error.empty()) checkTunes();
}
static void tellChanges() {  // so na primeira vez que o jogo abre depois da troca, um aviso para cada
    static double since = 0; if (!g_tell) return; if (!game::exists(me()) || CAM::IS_SCREEN_FADED_OUT()) { since = 0; return; } if (since == 0) since = now(); if (now() - since < 3) return; g_tell = false;
    for (auto& c : g_done) if (!c.told) { c.told = true; bringPhoto(c); toast(!c.ok ? T("{0} n\u00E3o mudou: {1}", c.from, T(c.why)) : c.kind == 1 ? T("{0} agora tem a placa {1}", c.from, gd::plateShown(c.plate)) : c.kind == 2 ? T("{0} voltou a ser {1}", c.from, c.to) : T("{0} virou {1}", c.from, c.to)); }
    try { gd::writeChanges(g_dir, g_done); } catch (const std::exception& e) { reg::linha(reg::Erro, "troca", "TROCA-20", std::string("mudancas.txt: ") + e.what()); }
}
static void askPhotos() {  // so na primeira vez que o menu abre. Depois, um carro novo ja tem a foto certa do catalogo, e o que muda na oficina ganha a dele sozinho
    if (!g_open || !g_data || !g_data->error.empty() || g_load || g_ask || g_actOn || g_plateOn || g_confirm || g_gar || g_typing || myCar().valid()) return;
    for (auto& m : g_mine) if (m.second.asked) return;
    std::vector<gd::Car> v; for (auto& s : g_data->mine) if (!s.modelName.empty() && !mineFresh(s)) v.push_back(asCar(s)); if (v.empty()) return; for (auto& s : g_data->mine) g_mine[s.guid].asked = true; writeMine(); shoot(v); say(T("Os seus carros ainda n\u00E3o t\u00EAm foto pr\u00F3pria. Quer tirar agora?"));
}
static void scriptMain() {
    { const uint32_t g = getGameVersion(), h = getHookVersion(); const bool vodka = GetFileAttributesW((gd::upDir(gd::upDir(g_dir)) + L"vodka.exe").c_str()) != INVALID_FILE_ATTRIBUTES; if (!reg::iniciar(g_dir, L"gdgarage", fmt("GD Garage %s | ViceHook %06X | jogo %u | %s", kVersao, h, g, vodka ? "VODKA" : "larp"))) logLine("[GD Garage] nao consegui criar o registro em GD Garage\\logs"); else logLine((std::string("[GD Garage] ") + kVersao + ": registro proprio em GD Garage\\logs").c_str()); }
    gd::Unpacker pack; bool packing = true; pack.start(g_dir);
    loadOpts(); { const uint32_t h = uint32_t(LOCALIZATION::GET_CURRENT_LANGUAGE()); g_gameLang = idioma::doJogo(h); if (g_gameLang < 0) reg::escreve(reg::Aviso, "menu", "", "idioma do jogo desconhecido: %08x", h); } loadLang(); findMinStep(); readFalls(); readMine(); g_pend = gd::readPending(g_dir); markSaved(); g_watch = CreateThread(nullptr, 0, watcher, nullptr, 0, nullptr); reload(); if (!g_pend.empty()) startHelper();
    { const std::wstring r = g_dir + L"resultado.txt"; if (GetFileAttributesW(r.c_str()) != INVALID_FILE_ATTRIBUTES) { try { util::log("ultima troca: %s", gd::readFile(r).c_str()); } catch (const std::exception&) {} DeleteFileW(r.c_str()); } }
    util::log("pronto (ViceHook %06X)", getHookVersion()); { VhPad p{}; if (getPadState(&p)) useDevice(true); } toast(T("abre o menu"), kOpenCap);  // com controle ligado comeca por ele; a tecla do aviso muda sozinha com o que for usado
    if (GetFileAttributesW((g_dir + L"exportar-fotos.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {  // junta as fotos em pacotes, para mandar com o mod
        DeleteFileW((g_dir + L"exportar-fotos.txt").c_str()); try { toast(T("{0} fotos empacotadas", gd::packPhotos(g_dir))); } catch (const std::exception& e) { util::log("empacotar: %s", e.what()); }
    } else for (auto& f : gd::listFiles(g_dir + L"exportar-*.pak")) DeleteFileW((g_dir + f).c_str());  // sobras da ultima exportacao
    for (;;) {
        try {
        takeLoaded(); std::vector<DWORD> ks; ks.swap(g_keys); for (DWORD k : ks) key(k);
        g_tick = GetTickCount64(); if (game::exists(me())) g_ready = true; if (g_wantOpen.exchange(false)) { useDevice(g_wantPad); if (!g_open) openMenu(); } tickPad(); askPhotos(); tellChanges();
        if (g_saved.exchange(false)) { if (g_tuneWait) reload(); if (!g_pend.empty()) toast(T("Jogo salvo. Agora feche o jogo, espere o aviso do GD Garage e abra de novo para a mudan\u00E7a acontecer")); }
        { static bool dito = false; if (dito != g_open) { dito = g_open; SetEnvironmentVariableW(L"GD_MENU_ABERTO", dito ? L"1" : nullptr); } }  // o GD Teclas fica quieto com o menu aberto
        if (g_open) { blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE); draw(); }
        else drawNote();
        freeze(g_open);
        if (g_later) { auto f = std::move(g_later); g_later = nullptr; g_busy = true; f(); g_busy = false; g_tick = GetTickCount64(); }
        if (!g_open) { g_busy = true; tickPortrait(); g_busy = false; }
        tickOpts(); vspawn::tickLate(now());
        if (packing && !(packing = pack.step(6)) && pack.made) { g_shot.clear(); for (auto i = ui::tex.begin(); i != ui::tex.end();) i = i->second < 0 ? ui::tex.erase(i) : std::next(i); util::log("%d fotos que vieram com o mod", pack.made); }
        } catch (const std::exception& e) { reg::linha(reg::Erro, "menu", "MENU-01", e.what()); g_open = false; g_busy = false; }
        scriptWait(0);
    }
}
BOOL APIENTRY DllMain(HMODULE m, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) { g_mod = m; DisableThreadLibraryCalls(m); wchar_t p[MAX_PATH] = {}; GetModuleFileNameW(m, p, MAX_PATH); g_dir = p; g_dir.resize(g_dir.find_last_of(L"\\/") + 1); g_dir += L"GD Garage\\"; CreateDirectoryW(g_dir.c_str(), nullptr); scriptRegister(m, scriptMain); keyboardHandlerRegister(onKey); unloadHandlerRegister(m, [] { g_quit = true; if (g_watch) { WaitForSingleObject(g_watch, 3000); CloseHandle(g_watch); g_watch = nullptr; } freeze(false); vspawn::shopClose(); if (g_tuning) { tuneDrop(); tuneHood(false); } if (g_shop.on) { Studio x; shopLeave(x, false); } if (g_back.on) DeleteFileW((g_dir + L"em-andamento.txt").c_str()); g_back.end(false); if (g_held.valid()) dropCar(g_held); if (g_heldPed.valid()) { ENTITY::FREEZE_ENTITY_POSITION(g_heldPed, FALSE); ENTITY::SET_ENTITY_INVINCIBLE(g_heldPed, FALSE); } undoOpts(); }); }
    else if (why == DLL_PROCESS_DETACH) { keyboardHandlerUnregister(onKey); scriptUnregister(m); }
    return TRUE;
}
