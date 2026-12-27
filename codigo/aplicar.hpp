// GD Garage - o trabalho do GDGarage-Aplicar.exe, sem janela nenhuma: os testes chamam aplicar() direto. So Windows. GPL-3.0.
// Ordem: ler o save > cada mudanca (o carro que sai vai antes para originais\) > montar > backup > gravar > conferir > historico.
// Se algo falhar ate a conferencia, o save volta a ser como era e as mudancas continuam marcadas (menos as recusadas uma a uma).
#pragma once
#include "saves.hpp"
#include "registro.hpp"
#include "idioma.hpp"
#include <tlhelp32.h>
#include <functional>
namespace gd {
// ---- codigos das falhas: iguais em todos os idiomas, aparecem na mensagem e no log. Nunca reaproveite um numero
// Uma mudanca recusada (as outras seguem):
//   TROCA-01 o carro nao esta mais no save, ou mudou    TROCA-02 nao esta guardado numa garagem      TROCA-03 opcao fora do catalogo
//   TROCA-04 placa invalida                             TROCA-05 nao deu para guardar o original     TROCA-06 original guardado sumiu ou estragou
//   TROCA-07 o original ainda existe neste save         TROCA-08 o carro esta em uso no jogo         TROCA-09 inventario cheio ou carro com algo desconhecido
//   TROCA-10 a conferencia da mudanca falhou            TROCA-19 outro motivo
// Depois de gravar: TROCA-11 a mudanca foi feita, mas o historico nao foi gravado
// O save inteiro (nada muda):
//   SAVE-10 catalogo nao abriu      SAVE-11 nenhum save deste emulador   SAVE-12 save ilegivel ou de formato desconhecido
//   SAVE-13 nao montei o save novo  SAVE-14 backup falhou                SAVE-15 o jogo foi aberto antes do fim
//   SAVE-16 o save mudou no meio    SAVE-17 a gravacao falhou e o save voltou a ser como era
//   SAVE-18 a gravacao falhou e NAO deu para voltar: usar o backup       SAVE-19 falha inesperada
inline const char* failCode(const std::string& why) {
    static const struct { const char* why; const char* code; } k[] = {
        {"este veiculo nao esta mais no save", "TROCA-01"}, {"este veiculo mudou no save", "TROCA-01"}, {"veiculo sem ficha", "TROCA-01"},
        {"o veiculo precisa estar guardado numa garagem", "TROCA-02"}, {"garagem inesperada", "TROCA-02"}, {"carro novo nao existe no catalogo", "TROCA-03"},
        {"a placa so aceita letras sem acento, numeros e espaco", "TROCA-04"}, {"essa placa o jogo usa como vazia. Escolha outra", "TROCA-04"}, {"a placa esta vazia", "TROCA-04"}, {"a placa aceita ate 8 letras", "TROCA-04"},
        {"use so um espaco, no meio da placa", "TROCA-04"}, {"com espaco, sao ate 3 letras de cada lado", "TROCA-04"}, {"nao sei mexer na placa deste veiculo", "TROCA-04"},
        {"nao consegui guardar o carro original, entao ele nao foi trocado", "TROCA-05"}, {"o carro original guardado nao foi encontrado", "TROCA-06"}, {"o carro original guardado esta danificado", "TROCA-06"},
        {"o carro original ainda existe neste save, entao nao ha o que restaurar", "TROCA-07"}, {"este veiculo esta em uso no jogo", "TROCA-08"}, {"este veiculo e o ultimo que voce usou. Dirija outro carro, salve e tente de novo", "TROCA-08"},
        {"inventario cheio", "TROCA-09"}, {"este veiculo tem algo que nao sei mover", "TROCA-09"}, {"a ficha deste veiculo e usada por outro", "TROCA-09"}, {"sem numeros livres no inventario", "TROCA-09"},
        {"conferencia falhou", "TROCA-10"}, {"conferencia falhou: outro carro mudou", "TROCA-10"}, {"ficha nova invalida", "TROCA-10"}};
    for (auto& q : k) if (why == q.why) return q.code;
    return "TROCA-19";
}
// o motivo que pode ir para a tela: os nossos (Err) tem traducao; os outros vem em ingles, do C++
inline std::string reason(const std::exception& e) { return dynamic_cast<const Err*>(&e) ? e.what() : N_("o save tem algo inesperado"); }

inline bool isGame(const wchar_t* exe) {  // o jogo ou o emulador que o carrega. Os lancadores podem ficar abertos
    if (!_wcsicmp(exe, L"larp-launcher.exe") || !_wcsicmp(exe, L"vodka-launcher.exe")) return false;
    const size_t n = wcslen(exe); return !_wcsicmp(exe, L"vodka.exe") || !_wcsnicmp(exe, L"larp", 4) || (!_wcsnicmp(exe, L"game_scarlett", 13) && n > 4 && !_wcsicmp(exe + n - 4, L".exe"));
}
inline bool gameRunning() {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return true;
    PROCESSENTRY32W e; e.dwSize = sizeof e; bool r = false;
    for (BOOL k = Process32FirstW(s, &e); k; k = Process32NextW(s, &e)) r = r || isGame(e.szExeFile);
    CloseHandle(s); return r;
}
// a lingua escolhida no menu: GDGarage.ini, [idioma] atual
inline std::string loadLanguage(const std::wstring& dir) {
    wchar_t b[32] = {}; GetPrivateProfileStringW(L"idioma", L"atual", L"pt", b, 32, (dir + L"GDGarage.ini").c_str()); std::string c = utf8(b); if (idioma::porCodigo(c) < 0) c = "pt";
    auto le = [&](const std::string& q) { try { return idioma::ler(readFile(dir + L"idiomas\\" + wide(q) + L".txt")); } catch (const std::exception&) { return idioma::Textos(); } };
    idioma::atual() = le(c); idioma::reserva() = c == "pt" ? idioma::Textos() : le("en"); return c;
}

struct Result { bool nothing = false, ok = false; int done = 0, refused = 0; std::string code, msg; };  // nothing: nao havia mudanca marcada. ok: o save foi trocado. code: a falha do save inteiro
struct Hooks { std::function<bool()> running = gameRunning; std::function<void(const char*)> stage = [](const char*) {}; };  // para os testes: stage pode lancar Err no meio
inline std::string stampNow(const char* f) { SYSTEMTIME t; GetLocalTime(&t); char b[64]; snprintf(b, sizeof b, f, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); return b; }

inline Result aplicar(const std::wstring& dir, const Hooks& h = Hooks()) {
    using reg::Info; using reg::Erro; using reg::Aviso;
    auto say = [](reg::Nivel n, const char* area, const char* code, const std::string& m) { reg::linha(n, area, code, m); };
    Result r; const auto todo = readPending(dir); if (todo.empty()) { r.nothing = true; say(Info, "troca", "", "nenhuma mudanca marcada"); return r; }
    say(Info, "troca", "", std::to_string(todo.size()) + " mudanca(s) marcada(s)");
    const std::string id0 = stampNow("%04d%02d%02d-%02d%02d%02d"), when = stampNow("%04d-%02d-%02d %02d:%02d"); std::string msg, no; std::vector<Pending> refused; std::vector<Change> news; std::vector<std::string> made, restored; std::wstring bk;
    const char* code = "SAVE-19"; bool halfway = false;
    try {
        code = "SAVE-10"; h.stage("catalogo"); const Catalog cat = loadCatalog(readFile(dir + L"catalogo.txt"));
        Fit fit; try { fit = loadFit(readFile(dir + L"encaixes.txt")); } catch (const std::exception& e) { fit = Fit(); say(Aviso, "troca", "", std::string("encaixes.txt: ") + e.what() + ". A tunagem nao vai junto"); }
        code = "SAVE-11"; const auto saves = findSaves(dir); need(!saves.empty(), "nao achei os saves deste emulador");
        code = "SAVE-12"; h.stage("ler"); const SaveFile& s = saves[0]; say(Info, "save", "", "save escolhido: " + utf8(s.dir.substr(upDir(upDir(s.dir)).size())) + " (" + s.title + "), de " + std::to_string(saves.size()));
        const Bytes raw = readFile(s.dir + L"0"), hdr = readFile(s.dir + L"1"); need(saveGameHeader(raw) == hdr, "o save nao esta no formato esperado");
        Bytes now = decodeAsav(raw); listStored(now, cat);
        bool broken = false; std::vector<Change> hist = readChanges(dir, &broken); if (broken) say(Aviso, "troca", "TROCA-11", "mudancas.txt existe, mas nao abriu");
        code = "SAVE-19"; int nth = 0;
        for (auto& p : todo) {
            Change c; do { char n[16]; snprintf(n, sizeof n, "-%02d", ++nth); c.id = id0 + n; } while (std::any_of(hist.begin(), hist.end(), [&](const Change& q) { return q.id == c.id; })); c.when = when; c.from = p.from; c.to = p.to; c.oldModel = p.oldModel; c.newModel = p.newModel; c.car = p.car; c.plate = p.plate; c.save = s.title; c.guid = p.guid; c.key = p.key;
            const bool back = !p.car.compare(0, 2, "o:"); c.kind = p.car.empty() ? 1 : back ? 2 : 0; const std::string what = p.car.empty() ? p.from + ": placa" : p.from + " -> " + p.to + " (" + p.car + ")"; bool mine = false;
            try {
                h.stage("mudanca"); if (!p.plate.empty()) plateLayout(p.plate);
                if (c.kind == 1) { now = setPlate(now, cat, {p.guid, p.key, "", p.plate}); msg += T("{0}: placa {1}", p.from, plateShown(p.plate)) + "\n"; }
                else if (back) {
                    const std::string o = p.car.substr(2); now = restoreCar(now, cat, {p.guid, p.key, "", p.plate}, loadOriginal(dir, o), &c.guid, &c.key); restored.push_back(o);
                    msg += (p.plate.empty() ? T("{0} voltou a ser {1}", p.from, p.to) : T("{0} voltou a ser {1}, placa {2}", p.from, p.to, plateShown(p.plate))) + "\n";
                } else {
                    need(cat.byId(p.car), "carro novo nao existe no catalogo");
                    // trocas seguidas (A vira B, B vira C): o original continua sendo o A
                    for (size_t i = hist.size() + news.size(); i-- && c.original.empty();) { const Change& q = i < hist.size() ? hist[i] : news[i - hist.size()]; if (q.ok && q.kind == 0 && q.guid == p.guid && q.key == p.key && !q.original.empty()) { try { loadOriginal(dir, q.original); c.original = q.original; } catch (const std::exception& e) { say(Aviso, "troca", "TROCA-06", q.original + ": " + e.what()); } break; } }
                    if (c.original.empty()) { const Original o = takeOriginal(now, cat, p.guid, p.key); c.original = c.id; for (int k = 2; GetFileAttributesW(originalPath(dir, c.original).c_str()) != INVALID_FILE_ATTRIBUTES; ++k) c.original = c.id + "-" + std::to_string(k); h.stage("original"); saveOriginal(dir, c.original, o); made.push_back(c.original); mine = true; say(Info, "troca", "", "original guardado: " + c.original); }
                    Carried got; now = swapCar(now, cat, {p.guid, p.key, p.car, p.plate}, &c.guid, &c.key, fit.parts.empty() ? nullptr : &fit, &got); say(Info, "troca", "", "tunagem do carro antigo: " + std::to_string(got.in) + " pecas foram, " + std::to_string(got.out) + " sairam, " + std::to_string(got.left) + " nao servem");
                    msg += (p.plate.empty() ? T("{0} virou {1}", p.from, p.to) : T("{0} virou {1}, placa {2}", p.from, p.to, plateShown(p.plate))) + "\n";
                    if (fit.parts.empty()) msg += T("Falta o arquivo encaixes.txt na pasta GD Garage, ent\u00E3o a tunagem n\u00E3o foi junto.") + "\n"; else if (got.left) msg += T("Foi junto a tunagem que serve neste carro.") + "\n"; else if (got.in || got.out) msg += T("A tunagem e as cores do carro antigo foram junto.") + "\n";
                }
                c.ok = true; ++r.done; say(Info, "troca", "", "pronta: " + what);
            } catch (const std::exception& e) {
                if (mine) { DeleteFileW(originalPath(dir, c.original).c_str()); made.pop_back(); }
                c.why = reason(e); c.original.clear(); c.guid = p.guid; c.key = p.key; const char* q = failCode(c.why); refused.push_back(p); ++r.refused;
                say(Erro, "troca", q, "recusada: " + what + ": " + e.what()); const std::string l = T("N\u00C3O mudou: {0} ({1}) [{2}]", p.from, T(c.why), q) + "\n"; msg += l; no += l;
            }
            news.push_back(c);
        }
        if (r.done) {
            code = "SAVE-13"; h.stage("montar"); const Bytes out = encodeAsav(now, raw), oh = saveGameHeader(out); say(Info, "save", "", "save novo montado: " + std::to_string(out.size()) + " bytes");
            code = "SAVE-14"; h.stage("backup"); const std::wstring all = dir + L"backups\\"; CreateDirectoryW(all.c_str(), nullptr); const std::wstring b0 = all + wide(stampNow("%04d-%02d-%02d_%02d-%02d-%02d")); bk = b0; for (int k = 2; !CreateDirectoryW(bk.c_str(), nullptr); ++k) { need(GetLastError() == ERROR_ALREADY_EXISTS && k < 100, "nao consegui gravar um arquivo"); bk = b0 + L"-" + std::to_wstring(k); } bk += L"\\";
            for (const wchar_t* f : {L"0", L"1", L"blobs", L"manifest"}) { if (wcslen(f) > 1 && GetFileAttributesW((s.dir + f).c_str()) == INVALID_FILE_ATTRIBUTES) continue;  // o VODKA tem "blobs", o larp nao
                const Bytes b = readFile(s.dir + f); writeFile(bk + f, b); need(readFile(bk + f) == b, "o backup nao confere"); }
            writeFile(bk + L"de-onde.txt", utf8(s.dir) + "\r\n" + s.title + "\r\n"); need(readFile(bk + L"0") == raw && readFile(bk + L"1") == hdr, "o save mudou no meio da troca"); say(Info, "save", "", "backup conferido: " + utf8(bk));
            code = "SAVE-15"; need(!h.running(), "o jogo foi aberto antes da troca terminar"); code = "SAVE-16"; need(readFile(s.dir + L"0") == raw && readFile(s.dir + L"1") == hdr, "o save mudou no meio da troca");
            code = "SAVE-17"; try { h.stage("gravar"); writeAtomic(s.dir + L"0", out); h.stage("gravar-1"); writeAtomic(s.dir + L"1", oh); h.stage("conferir"); need(decodeAsav(readFile(s.dir + L"0")) == now && readFile(s.dir + L"1") == oh, "a conferencia final falhou"); }
            catch (const std::exception& e) {
                say(Erro, "save", code, std::string("a gravacao falhou, voltando: ") + e.what());
                try { h.stage("voltar"); writeAtomic(s.dir + L"0", raw); writeAtomic(s.dir + L"1", hdr); need(readFile(s.dir + L"0") == raw && readFile(s.dir + L"1") == hdr, "a conferencia final falhou"); } catch (const std::exception& e2) { halfway = true; code = "SAVE-18"; say(Erro, "save", code, std::string("nao voltou: ") + e2.what()); }
                throw;
            }
            say(Info, "save", "", "save gravado e conferido"); r.ok = true;
        }
        // daqui para baixo o save ja esta certo: nada pode desfazer isso nem parecer que falhou
        for (auto& c : hist) if (!c.original.empty()) for (auto& o : restored) if (c.original == o) c.restored = true;
        hist.insert(hist.end(), news.begin(), news.end());
        try { need(!broken, "nao consegui abrir um arquivo"); h.stage("historico"); writeChanges(dir, hist); }
        catch (const std::exception& e) { say(Erro, "troca", "TROCA-11", std::string("historico nao gravado: ") + e.what()); if (r.ok) msg += "\n" + T("A mudan\u00E7a foi feita, mas n\u00E3o entrou na lista de mudan\u00E7as do menu ({0}).", "TROCA-11") + "\n"; }
        if (r.ok) msg += "\n" + T("Save: {0}", s.title) + "\n" + T("J\u00E1 pode abrir o jogo.");
    } catch (const std::exception& e) {
        r.ok = false; r.done = 0; r.code = code; say(Erro, "save", code, e.what());
        if (halfway) msg = T("O save pode ter ficado pela metade. Antes de jogar, copie de volta os arquivos desta pasta:\n{0}\n\nMotivo: {1} ({2})", utf8(bk), T(reason(e)), code);
        else { msg = T("Nada foi mudado no seu save.\n\nMotivo: {0} ({1})", T(reason(e)), code); for (auto& o : made) DeleteFileW(originalPath(dir, o).c_str()); }
        if (!no.empty()) msg += "\n\n" + no;
    }
    try {  // uma troca recusada nao fica tentando para sempre
        std::vector<Pending> left; if (!r.code.empty()) for (auto& p : todo) { bool no = false; for (auto& q : refused) no = no || (q.guid == p.guid && q.key == p.key && q.car == p.car && q.plate == p.plate); if (!no) left.push_back(p); }
        if (left.size() != todo.size()) writePending(dir, left);
    } catch (const std::exception& e) { say(Erro, "troca", "TROCA-19", std::string("trocas.txt: ") + e.what()); }
    r.msg = msg; try { writeFile(dir + L"resultado.txt", msg); } catch (const std::exception& e) { say(Aviso, "troca", "", std::string("resultado.txt: ") + e.what()); }
    say(r.ok ? Info : Erro, "troca", r.code.c_str(), "fim: " + std::to_string(r.done) + " feita(s), " + std::to_string(r.refused) + " recusada(s)" + (r.ok ? "" : ", save sem mudanca")); return r;
}
}  // namespace gd
