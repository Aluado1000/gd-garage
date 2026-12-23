// GD Garage - acha os saves do VODKA no disco. So Windows. GPL-3.0.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "gdcore.hpp"
namespace gd {
inline Bytes readFile(const std::wstring& p) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    need(h != INVALID_HANDLE_VALUE, "nao consegui abrir um arquivo");
    LARGE_INTEGER n; Bytes b; DWORD got = 0; bool ok = GetFileSizeEx(h, &n) && n.QuadPart < (64 << 20);
    if (ok) { b.resize(size_t(n.QuadPart)); ok = b.empty() || (ReadFile(h, &b[0], DWORD(b.size()), &got, nullptr) && got == b.size()); }
    CloseHandle(h); need(ok, "nao consegui ler um arquivo"); return b;
}
inline void writeFile(const std::wstring& p, const Bytes& b) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); need(h != INVALID_HANDLE_VALUE, "nao consegui gravar um arquivo");
    DWORD put = 0; bool ok = WriteFile(h, b.data(), DWORD(b.size()), &put, nullptr) && put == b.size() && FlushFileBuffers(h); CloseHandle(h); need(ok, "nao consegui gravar um arquivo");
}
// grava ao lado e troca de uma vez: ou fica o arquivo velho inteiro, ou o novo inteiro
inline void writeAtomic(const std::wstring& p, const Bytes& b) {
    const std::wstring tmp = p + L".gdtmp"; try { writeFile(tmp, b); need(readFile(tmp) == b, "a copia gravada nao confere"); } catch (...) { DeleteFileW(tmp.c_str()); throw; }
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { DeleteFileW(tmp.c_str()); throw Err("nao consegui trocar um arquivo"); }
}
inline std::string utf8(const std::wstring& w) { if (w.empty()) return {}; int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(size_t(n), 0); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), &s[0], n, nullptr, nullptr); return s; }
inline std::wstring wide(const std::string& s) { if (s.empty()) return {}; int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0); std::wstring w(size_t(n), 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), &w[0], n); return w; }
struct SaveFile { std::wstring dir, container; std::string slot, title; uint64_t time = 0; };  // dir: ...\SARC0015~x\v2150\ .
template <class F> void eachDir(const std::wstring& base, const wchar_t* pat, F f) {
    WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((base + pat).c_str(), &d); if (h == INVALID_HANDLE_VALUE) return;
    do if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && d.cFileName[0] != L'.') f(std::wstring(d.cFileName)); while (FindNextFileW(h, &d));
    FindClose(h);
}
// todos os slots de historia, do mais novo para o mais velho (pela data que o proprio jogo gravou)
// O save certo e o do emulador onde o mod esta: <pasta>\mods\GD Garage. VODKA guarda em %APPDATA%; os da familia larp, em <pasta>\data.
// Nunca cai no save de outro emulador: sem achar a pasta certa, nao ha save nenhum.
inline bool isDir(const std::wstring& p) { const DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
inline std::wstring upDir(std::wstring p) { while (!p.empty() && (p.back() == L'\\' || p.back() == L'/')) p.pop_back(); const size_t k = p.find_last_of(L"\\/"); return k == std::wstring::npos ? L"" : p.substr(0, k + 1); }
inline std::wstring saveRoot(const std::wstring& dir) {
    const std::wstring base = upDir(upDir(dir)); if (base.empty()) return L"";
    if (GetFileAttributesW((base + L"vodka.exe").c_str()) != INVALID_FILE_ATTRIBUTES) { wchar_t e[MAX_PATH] = {}; return GetEnvironmentVariableW(L"APPDATA", e, MAX_PATH) ? std::wstring(e) + L"\\app.skuza.vodka\\data\\" : L""; }
    if (isDir(base + L"data")) return base + L"data\\";
    const std::wstring up = upDir(base); return !up.empty() && isDir(up + L"data") ? up + L"data\\" : L"";  // mods dentro de bin
}
inline std::vector<SaveFile> findSaves(const std::wstring& dir) {
    std::vector<SaveFile> o; const std::wstring root = saveRoot(dir); if (root.empty()) return o;
    eachDir(root, L"*", [&](const std::wstring& t) { const std::wstring s = root + t + L"\\saves\\";
        eachDir(s, L"*", [&](const std::wstring& u) { eachDir(s + u + L"\\", L"*", [&](const std::wstring& v) { const std::wstring b = s + u + L"\\" + v + L"\\";
            eachDir(b, L"SARC*", [&](const std::wstring& c) {
                long best = -1; eachDir(b + c + L"\\", L"v*", [&](const std::wstring& n) { long k = _wtol(n.c_str() + 1); if (k > best && GetFileAttributesW((b + c + L"\\" + n + L"\\0").c_str()) != INVALID_FILE_ATTRIBUTES) best = k; });
                if (best < 0) return;
                SaveFile f; f.container = c; f.dir = b + c + L"\\v" + std::to_wstring(best) + L"\\";
                try { Head h = parseHead(readFile(f.dir + L"0")); f.slot = h.slot; f.title = h.title; f.time = h.time; o.push_back(f); } catch (const std::exception&) {}
            }); }); }); });
    std::sort(o.begin(), o.end(), [](const SaveFile& a, const SaveFile& b) { return a.time > b.time; });
    return o;
}
// A hora da gravacao mais nova entre os saves deste emulador (FILETIME), sem abrir nenhum; 0 se nao houver. O menu olha isto para saber que o jogo foi salvo
inline uint64_t saveStamp(const std::wstring& dir) {
    uint64_t best = 0; const std::wstring root = saveRoot(dir); if (root.empty()) return 0;
    eachDir(root, L"*", [&](const std::wstring& t) { const std::wstring s = root + t + L"\\saves\\"; eachDir(s, L"*", [&](const std::wstring& u) { eachDir(s + u + L"\\", L"*", [&](const std::wstring& v) { const std::wstring b = s + u + L"\\" + v + L"\\";
        eachDir(b, L"SARC*", [&](const std::wstring& c) { eachDir(b + c + L"\\", L"v*", [&](const std::wstring& n) { WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExW((b + c + L"\\" + n + L"\\0").c_str(), GetFileExInfoStandard, &a)) best = std::max(best, uint64_t(a.ftLastWriteTime.dwHighDateTime) << 32 | a.ftLastWriteTime.dwLowDateTime); }); }); }); }); });
    return best;
}
// car: a opcao do catalogo; vazio: so a placa; "o:<id>": devolver o carro guardado em originais\<id>.txt
struct Pending { int64_t guid = 0; uint32_t key = 0; std::string car, from, to, oldModel, newModel, plate; };  // car vazio: so a placa
inline std::vector<Pending> readPending(const std::wstring& dir) {
    std::vector<Pending> o; Bytes t; try { t = readFile(dir + L"trocas.txt"); } catch (const std::exception&) { return o; }
    for (auto& l : split(t, '\n')) { auto f = split(l, '|'); if (f.size() < 7) continue; Pending p; p.guid = strtoll(f[0].c_str(), nullptr, 10); p.key = hx(f[1]); p.car = f[2]; p.from = f[3]; p.to = f[4]; p.oldModel = f[5]; p.newModel = f[6]; if (f.size() > 7) p.plate = f[7]; if (p.key && (!p.car.empty() || !p.plate.empty())) o.push_back(p); }
    return o;
}
inline void writePending(const std::wstring& dir, const std::vector<Pending>& v) {
    if (v.empty()) { DeleteFileW((dir + L"trocas.txt").c_str()); return; }
    auto f = [](std::string x) { for (char& c : x) if (c == '|' || c == '\n' || c == '\r') c = ' '; return x + "|"; };
    std::string s; for (auto& p : v) s += std::to_string(p.guid) + "|" + hex8(p.key) + "|" + f(p.car) + f(p.from) + f(p.to) + f(p.oldModel) + f(p.newModel) + f(p.plate) + "\n";
    writeAtomic(dir + L"trocas.txt", s);
}
// ---- as mudancas ja feitas (mudancas.txt), da mais velha para a mais nova. Uma por linha; campos entre |, com \p no lugar de | e \n no lugar da quebra de linha
struct Change {
    std::string id, when; int kind = 0; bool ok = false, told = false;  // kind: 0 troca, 1 placa, 2 restauracao. told: o menu ja avisou
    std::string from, to, oldModel, newModel, car, plate, why, save; int64_t guid = 0; uint32_t key = 0;  // why: o motivo, em portugues (passe por T). guid e key: do carro que esta no save agora
    std::string original; bool restored = false;  // original: o arquivo originais\<original>.txt; vazio se nao houver
};
constexpr size_t kMaxChanges = 200;
inline std::vector<Change> readChanges(const std::wstring& dir, bool* broken = nullptr) {  // broken: o arquivo existe, mas nao abriu (nao grave por cima)
    std::vector<Change> o; const std::wstring p = dir + L"mudancas.txt"; if (broken) *broken = false;
    Bytes t; try { t = readFile(p); } catch (const std::exception&) { if (broken) *broken = GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; return o; }
    for (auto l : split(t, '\n')) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        auto f = split(l, '|'); if (f.size() < 17 || f[0].empty() || f[2].size() != 1 || f[2][0] < '0' || f[2][0] > '2') continue;
        for (auto& x : f) x = unescField(x);
        Change c; c.id = f[0]; c.when = f[1]; c.kind = f[2][0] - '0'; c.ok = f[3] == "1"; c.told = f[4] == "1"; c.from = f[5]; c.to = f[6]; c.oldModel = f[7]; c.newModel = f[8]; c.car = f[9]; c.plate = f[10]; c.why = f[11]; c.save = f[12];
        c.guid = strtoll(f[13].c_str(), nullptr, 10); c.key = hx(f[14]); c.original = f[15]; c.restored = f[16] == "1"; o.push_back(std::move(c));
    }
    return o;
}
inline void writeChanges(const std::wstring& dir, const std::vector<Change>& v) {
    std::string s; for (size_t i = v.size() > kMaxChanges ? v.size() - kMaxChanges : 0; i < v.size(); ++i) { const Change& c = v[i];
        for (const std::string& x : {c.id, c.when, std::to_string(c.kind), std::string(c.ok ? "1" : "0"), std::string(c.told ? "1" : "0"), c.from, c.to, c.oldModel, c.newModel, c.car, c.plate, c.why, c.save, std::to_string(c.guid), hex8(c.key), c.original, std::string(c.restored ? "1" : "0")}) s += escField(x) + "|";
        s += "\n"; }
    writeAtomic(dir + L"mudancas.txt", s);
}
// ---- os carros originais, um arquivo cada: originais\<id>.txt
inline bool originalId(const std::string& s) { if (s.empty() || s.size() > 64) return false; for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_')) return false; return true; }
inline std::wstring originalPath(const std::wstring& dir, const std::string& id) { need(originalId(id), "o carro original guardado nao foi encontrado"); return dir + L"originais\\" + wide(id) + L".txt"; }
inline Original loadOriginal(const std::wstring& dir, const std::string& id) { const std::wstring p = originalPath(dir, id); need(GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES, "o carro original guardado nao foi encontrado"); return unpackOriginal(readFile(p)); }
inline void saveOriginal(const std::wstring& dir, const std::string& id, const Original& o) {
    const std::wstring p = originalPath(dir, id); const std::string t = packOriginal(o); bool ok = false; CreateDirectoryW((dir + L"originais").c_str(), nullptr);
    try { need(GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES, "nao consegui guardar o carro original, entao ele nao foi trocado"); writeAtomic(p, t); ok = readFile(p) == t && packOriginal(unpackOriginal(t)) == t; } catch (const std::exception&) {}
    need(ok, "nao consegui guardar o carro original, entao ele nao foi trocado");
}
inline std::wstring mutexName(std::wstring dir) { if (!dir.compare(0, 4, L"\\\\?\\")) dir.erase(0, 4); uint32_t h = 2166136261u; for (wchar_t c : dir) h = (h ^ uint32_t(towlower(c))) * 16777619u; return L"GDGarageAplicar-" + std::to_wstring(h); }  // um por instalacao
inline bool helperAlive(const std::wstring& dir) { HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, mutexName(dir).c_str()); if (!h) return false; CloseHandle(h); return true; }
}  // namespace gd
