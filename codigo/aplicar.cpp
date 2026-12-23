// GDGarage-Aplicar.exe - faz as mudancas marcadas no menu, com o jogo fechado. GPL-3.0.
// Espera o jogo fechar, chama aplicar() (aplicar.hpp: backup, troca, conferencia, historico) e avisa.
#include "aplicar.hpp"
#ifndef GD_VERSAO
#define GD_VERSAO "?"  // o build.sh tira de GDGarage.cpp
#endif
using namespace gd;
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR cmd, int) {
    wchar_t me[MAX_PATH] = {}; GetModuleFileNameW(nullptr, me, MAX_PATH); std::wstring dir = me; dir.resize(dir.find_last_of(L"\\/") + 1);
    HANDLE one = CreateMutexW(nullptr, TRUE, mutexName(dir).c_str()); if (!one || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    reg::iniciar(dir, L"aplicar", "GD Garage Aplicar " GD_VERSAO " | " + utf8(dir)); reg::linha(reg::Info, "troca", "", "esperando o jogo fechar");
    if (DWORD pid = strtoul(cmd, nullptr, 10)) if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid)) { WaitForSingleObject(p, INFINITE); CloseHandle(p); }
    for (int quiet = 0; quiet < 2;) { while (gameRunning()) { quiet = 0; Sleep(1500); } ++quiet; Sleep(1250); }  // o emulador termina de gravar
    reg::linha(reg::Info, "troca", "", "jogo fechado"); const std::string lang = loadLanguage(dir); reg::linha(reg::Info, "troca", "", "idioma " + lang + ", " + std::to_string(idioma::atual().size()) + " textos");
    const Result r = aplicar(dir); ReleaseMutex(one); CloseHandle(one);  // com a janela ainda aberta, a proxima troca ja pode ser esperada por outro
    if (r.nothing) return 0;
    if (!GetEnvironmentVariableW(L"GDGARAGE_QUIETO", me, MAX_PATH)) MessageBoxW(nullptr, wide(r.msg).c_str(), L"GD Garage", MB_OK | MB_TOPMOST | MB_SETFOREGROUND | (r.ok ? MB_ICONINFORMATION : MB_ICONWARNING));
    return r.ok ? 0 : 1;
}
