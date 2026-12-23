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
struct Pending { int64_t guid = 0; uint32_t key = 0; std::string car, from, to, oldModel, newModel, plate; };  // car vazio: so a placa
inline std::vector<Pending> readPending(const std::wstring& dir) {
    std::vector<Pending> o; Bytes t; try { t = readFile(dir + L"trocas.txt"); } catch (const std::exception&) { return o; }
    for (auto& l : split(t, '\n')) { auto f = split(l, '|'); if (f.size() < 7) continue; Pending p; p.guid = strtoll(f[0].c_str(), nullptr, 10); p.key = hx(f[1]); p.car = f[2]; p.from = f[3]; p.to = f[4]; p.oldModel = f[5]; p.newModel = f[6]; if (f.size() > 7) p.plate = f[7]; if (p.key && (!p.car.empty() || !p.plate.empty())) o.push_back(p); }
    return o;
}
inline void writePending(const std::wstring& dir, const std::vector<Pending>& v) {
    if (v.empty()) { DeleteFileW((dir + L"trocas.txt").c_str()); return; }
    std::string s; for (auto& p : v) s += std::to_string(p.guid) + "|" + hex8(p.key) + "|" + p.car + "|" + p.from + "|" + p.to + "|" + p.oldModel + "|" + p.newModel + "|" + p.plate + "|\n";
    writeFile(dir + L"trocas.txt", s);
}
inline std::wstring mutexName(std::wstring dir) { if (!dir.compare(0, 4, L"\\\\?\\")) dir.erase(0, 4); uint32_t h = 2166136261u; for (wchar_t c : dir) h = (h ^ uint32_t(towlower(c))) * 16777619u; return L"GDGarageAplicar-" + std::to_wstring(h); }  // um por instalacao
inline bool helperAlive(const std::wstring& dir) { HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, mutexName(dir).c_str()); if (!h) return false; CloseHandle(h); return true; }
}  // namespace gd
