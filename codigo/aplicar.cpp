// GDGarage-Aplicar.exe - faz as trocas marcadas no menu, com o jogo fechado. GPL-3.0.
// Espera o jogo fechar, faz backup, troca, confere, e avisa. Se algo falhar, o save fica como estava.
#include "saves.hpp"
#include <tlhelp32.h>
using namespace gd;
static bool gameRunning() {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return true;
    PROCESSENTRY32W e; e.dwSize = sizeof e; bool r = false;
    for (BOOL k = Process32FirstW(s, &e); k; k = Process32NextW(s, &e)) if (!_wcsicmp(e.szExeFile, L"vodka.exe") || (!_wcsnicmp(e.szExeFile, L"larp", 4) && _wcsicmp(e.szExeFile, L"larp-launcher.exe"))) r = true;
    CloseHandle(s); return r;
}
static void replace(const std::wstring& to, const Bytes& b) {
    const std::wstring tmp = to + L".gdtmp"; writeFile(tmp, b); need(readFile(tmp) == b, "a copia gravada nao confere");
    if (!MoveFileExW(tmp.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { DeleteFileW(tmp.c_str()); throw Err("nao consegui trocar o arquivo do save"); }
}
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR cmd, int) {
    wchar_t me[MAX_PATH] = {}; GetModuleFileNameW(nullptr, me, MAX_PATH); std::wstring dir = me; dir.resize(dir.find_last_of(L"\\/") + 1);
    HANDLE one = CreateMutexW(nullptr, TRUE, mutexName(dir).c_str()); if (!one || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    if (DWORD pid = strtoul(cmd, nullptr, 10)) if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid)) { WaitForSingleObject(p, INFINITE); CloseHandle(p); }
    while (gameRunning()) Sleep(1500);
    Sleep(2500);  // o emulador termina de gravar
    auto todo = readPending(dir); if (todo.empty()) return 0;
    std::string msg; int done = 0; bool ok = false; std::vector<Pending> left;
    try {
        Catalog cat = loadCatalog(readFile(dir + L"catalogo.txt")); auto saves = findSaves(dir); need(!saves.empty(), "nao achei os saves deste emulador");
        const SaveFile& s = saves[0]; const Bytes raw = readFile(s.dir + L"0"), hdr = readFile(s.dir + L"1");
        need(saveGameHeader(raw) == hdr, "o save nao esta no formato esperado");
        const Bytes before = decodeAsav(raw); Bytes now = before;
        for (auto& p : todo) try {
                if (p.car.empty()) { now = setPlate(now, cat, {p.guid, p.key, "", p.plate}); msg += p.from + ": placa " + plateLayout(p.plate) + "\n"; } else { now = swapCar(now, cat, {p.guid, p.key, p.car, p.plate}); msg += p.from + " virou " + p.to + (p.plate.empty() ? "" : ", placa " + plateLayout(p.plate)) + "\n"; }
                ++done; }
            catch (const std::exception& e) { msg += "N\xC3\x83O mudou: " + p.from + " (" + e.what() + ")\n"; left.push_back(p); }
        if (done) {
            const Bytes out = encodeAsav(now, raw), oh = saveGameHeader(out);
            SYSTEMTIME t; GetLocalTime(&t); wchar_t st[64]; swprintf(st, 64, L"%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            std::wstring bk = dir + L"backups\\"; CreateDirectoryW(bk.c_str(), nullptr); bk += st; bk += L"\\"; CreateDirectoryW(bk.c_str(), nullptr);
            for (const wchar_t* f : {L"0", L"1", L"blobs", L"manifest"}) { if (wcslen(f) > 1 && GetFileAttributesW((s.dir + f).c_str()) == INVALID_FILE_ATTRIBUTES) continue;  // o VODKA tem "blobs", o larp nao
                Bytes b = readFile(s.dir + f); writeFile(bk + f, b); need(readFile(bk + f) == b, "o backup nao confere"); }
            writeFile(bk + L"de-onde.txt", utf8(s.dir) + "\r\n" + s.title + "\r\n");
            need(!gameRunning(), "o jogo foi aberto antes da troca terminar"); need(readFile(s.dir + L"0") == raw, "o save mudou no meio da troca");
            try { replace(s.dir + L"0", out); replace(s.dir + L"1", oh); need(decodeAsav(readFile(s.dir + L"0")) == now && readFile(s.dir + L"1") == oh, "a conferencia final falhou"); }
            catch (const std::exception&) { replace(s.dir + L"0", raw); replace(s.dir + L"1", hdr); throw; }
            msg += "\nSave: " + s.title + "\nJ\xC3\xA1 pode abrir o jogo."; ok = true;
        }
    } catch (const std::exception& e) { msg = std::string("Nada foi mudado no seu save.\n\nMotivo: ") + e.what(); }
    if (ok || !left.empty()) writePending(dir, {});  // uma troca recusada nao fica tentando para sempre
    try { writeFile(dir + L"resultado.txt", msg); } catch (const std::exception&) {}
    if (!GetEnvironmentVariableW(L"GDGARAGE_QUIETO", me, MAX_PATH)) MessageBoxW(nullptr, wide(msg).c_str(), L"GD Garage", MB_OK | MB_TOPMOST | MB_SETFOREGROUND | (ok ? MB_ICONINFORMATION : MB_ICONWARNING));
    return ok ? 0 : 1;
}
