// GD Garage - o registro (log) proprio do mod e do Aplicar. So Windows. GPL-3.0.
// Um arquivo por sessao em GD Garage\logs. Linha: hora | nivel | area | codigo | mensagem.
// Cada linha vai para o Windows na hora, entao sobrevive se o jogo fechar sozinho. Se nao der para gravar, o mod segue normal.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>
namespace reg {
enum Nivel { Erro, Aviso, Info, Detalhe };
constexpr size_t kMaxBytes = 2u << 20; constexpr size_t kGuardar = 10;  // tamanho de cada arquivo e quantas sessoes ficam
struct Estado { std::mutex m; HANDLE h = INVALID_HANDLE_VALUE; size_t bytes = 0; bool detalhe = false; std::string ultima, usuario; int repetida = 0; std::wstring arquivo; };
inline Estado& estado() { static Estado* e = new Estado; return *e; }  // nunca destruido: outra thread pode escrever na saida
inline std::string paraUtf8(const std::wstring& w) { if (w.empty()) return {}; const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(size_t(n), 0); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), &s[0], n, nullptr, nullptr); return s; }
// o caminho das pastas mostra o nome de quem joga: troca por %USERPROFILE% (e tira quebras de linha)
inline std::string limpar(std::string s, const std::string& usuario) {
    auto low = [](std::string x) { for (char& c : x) if (c >= 'A' && c <= 'Z') c = char(c + 32); return x; };
    if (usuario.size() > 3) { const std::string u = low(usuario); for (size_t a = 0; (a = low(s).find(u, a)) != std::string::npos;) { s.replace(a, usuario.size(), "%USERPROFILE%"); a += 13; } }
    for (char& c : s) if (c == '\n' || c == '\r') c = ' ';
    return s;
}
inline void cru(Estado& e, const std::string& s) { if (e.h == INVALID_HANDLE_VALUE || e.bytes > kMaxBytes) return; DWORD n = 0; WriteFile(e.h, s.data(), DWORD(s.size()), &n, nullptr); e.bytes += s.size(); if (e.bytes > kMaxBytes) { static const char fim[] = "(o arquivo chegou ao limite de tamanho)\r\n"; WriteFile(e.h, fim, DWORD(sizeof fim - 1), &n, nullptr); } }
inline std::string hora() { SYSTEMTIME t; GetLocalTime(&t); char b[24]; snprintf(b, sizeof b, "%02d:%02d:%02d.%03d", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds); return b; }
inline void linha(Nivel n, const char* area, const char* codigo, const std::string& msg) {
    static const char* const nome[] = {"ERRO", "AVISO", "INFO", "DETALHE"}; Estado& e = estado(); std::lock_guard<std::mutex> l(e.m); if (n == Detalhe && !e.detalhe) return;
    const std::string corpo = std::string(nome[n]) + " | " + area + " | " + (codigo && *codigo ? codigo : "-") + " | " + limpar(msg, e.usuario);
    if (corpo == e.ultima) { ++e.repetida; return; }
    if (e.repetida) cru(e, hora() + " | INFO | log | - | a linha anterior se repetiu " + std::to_string(e.repetida) + "x\r\n");
    e.repetida = 0; e.ultima = corpo; cru(e, hora() + " | " + corpo + "\r\n");
}
inline void escreve(Nivel n, const char* area, const char* codigo, const char* f, ...) { char b[1900]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); linha(n, area, codigo, b); }
// abre logs\<prefixo>-AAAA-MM-DD_HH-MM-SS.log e apaga os mais velhos do mesmo prefixo
inline bool iniciar(const std::wstring& dir, const std::wstring& prefixo, const std::string& cabecalho) {
    Estado& e = estado(); std::lock_guard<std::mutex> l(e.m); if (e.h != INVALID_HANDLE_VALUE) CloseHandle(e.h);
    wchar_t u[MAX_PATH] = {}; if (GetEnvironmentVariableW(L"USERPROFILE", u, MAX_PATH)) e.usuario = paraUtf8(u);
    const std::wstring d = dir + L"logs\\"; CreateDirectoryW(d.c_str(), nullptr); std::vector<std::wstring> v; WIN32_FIND_DATAW f; HANDLE q = FindFirstFileW((d + prefixo + L"-*.log").c_str(), &f);
    if (q != INVALID_HANDLE_VALUE) { do v.push_back(f.cFileName); while (FindNextFileW(q, &f)); FindClose(q); }
    std::sort(v.begin(), v.end()); for (size_t i = 0; i + kGuardar - 1 < v.size(); ++i) DeleteFileW((d + v[i]).c_str());
    SYSTEMTIME t; GetLocalTime(&t); wchar_t b[48]; swprintf(b, 48, L"-%04d-%02d-%02d_%02d-%02d-%02d.log", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    e.arquivo = d + prefixo + b; e.bytes = 0; e.ultima.clear(); e.repetida = 0; e.h = CreateFileW(e.arquivo.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (e.h == INVALID_HANDLE_VALUE) return false;
    cru(e, "\xEF\xBB\xBF" + limpar(cabecalho, e.usuario) + "\r\nhora | nivel | area | codigo | mensagem\r\n"); return true;
}
inline void detalhe(bool ligado) { Estado& e = estado(); std::lock_guard<std::mutex> l(e.m); e.detalhe = ligado; }
}  // namespace reg
