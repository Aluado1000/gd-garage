// GD Garage - os testes. Sem dependencias: codigo/build.sh testes. GPL-3.0.
// Nenhum save de verdade entra aqui: o save destes testes e montado pelo codigo (SaveFalso).
// So com a variavel GD_SAVE_REAL (uma pasta igual a do mod: <emulador>\mods\GD Garage) um save de verdade e LIDO; nada e gravado nele.
#include "../codigo/aplicar.hpp"
#include "../codigo/pacote.hpp"
#include "../codigo/tunagem.hpp"
#include "../codigo/perf.hpp"
#include <iostream>
using namespace gd;

// ---------------------------------------------------------------- o corredor
static int g_checks = 0, g_fails = 0, g_skips = 0; static std::string g_group;
static bool check(bool ok, const std::string& what, int line) { ++g_checks; if (!ok) { ++g_fails; if (g_fails <= 200) printf("  FALHOU [%s] linha %d: %s\n", g_group.c_str(), line, what.c_str()); } return ok; }
#define CHECK(x) check(!!(x), #x, __LINE__)
#define CHECKM(x, m) check(!!(x), std::string(#x) + ": " + (m), __LINE__)
template <class F> static std::string erro(F f) { try { f(); } catch (const Err& e) { return e.what(); } catch (const std::exception& e) { return std::string("(nao e Err) ") + e.what(); } return ""; }
#define RECUSA(f, m) do { const std::string e_ = erro([&] { f; }); check(e_ == (m), std::string(#f) + " deu \"" + e_ + "\", esperado \"" + (m) + "\"", __LINE__); } while (0)
static void skip(const std::string& m) { ++g_skips; printf("  PULADO [%s]: %s\n", g_group.c_str(), m.c_str()); }
template <class F> static void group(const char* n, F f) { g_group = n; const int c = g_checks, x = g_fails; const ULONGLONG t = GetTickCount64(); try { f(); } catch (const std::exception& e) { check(false, std::string("erro solto: ") + e.what(), 0); } printf("%-42s %6d conferencias, %d falhas, %llu ms\n", n, g_checks - c, g_fails - x, (unsigned long long)(GetTickCount64() - t)); fflush(stdout); }
static std::wstring g_root, g_tmp; static Catalog g_cat; static Fit g_fit;

// ---------------------------------------------------------------- um save falso, minimo e valido
constexpr uint64_t kHi = 0x12345678ull;
static int64_t G(uint32_t n) { return int64_t(kHi << 32 | n); }
static Bytes comPlaca(Bytes r, const char* p, uint32_t numero) { memcpy(&r[size_t(plateAt(r))], p, 8); r[24] = char(numero); r[25] = char(numero >> 8); return r; }
struct SaveFalso {
    struct L { int list; int64_t guid, parent; std::vector<std::string> col; };
    std::vector<L> rows; std::vector<std::pair<uint32_t, Bytes>> recs; std::vector<uint32_t> tracked; std::string title = "Miss\u00E3o de teste"; uint64_t time = 1700000000;
    static const std::vector<std::string>& colunas(int li) { static std::vector<std::string> k[5]; if (k[li].empty()) { for (int c = 0; c < (li == 1 ? 19 : 6); ++c) k[li].push_back(kCols[c]); if (li > 1) k[li].push_back("$0x0000abcd"); } return k[li]; }
    void row(int li, int64_t g, int64_t p, uint32_t item, uint32_t slot, const std::string& n = "1", const char* eq = "false") { L l{li, g, p, {std::to_string(item), std::to_string(slot), n, eq}}; while (l.col.size() + 2 < colunas(li).size()) l.col.push_back("0"); rows.push_back(l); }
    void car(int64_t g, int64_t p, uint32_t slot, uint32_t serial, uint32_t key, uint32_t prop, const Bytes& raw, uint32_t item, int bits = 32) {
        row(1, g, p, item, slot); auto& c = rows.back().col; auto s = [](uint32_t x) { return std::to_string(int32_t(x)); };
        c[5] = s(slot); c[6] = s(serial); c[9] = s(key); c[10] = std::to_string(bits); c[12] = s(prop); c[14] = s(0xCAFE0001u + key); c[15] = "true"; c[16] = s(0x98765432u); if (key) recs.push_back({key, raw});
    }
    Bytes inventory() const {
        std::string o = "{\"" GD_CODE "\":{\"$0xd3f59a5e\":{\"$0x789bdd41\":[{\"$0x3e226822\":-1073741822"; std::vector<int64_t> par; std::vector<std::string> items; std::vector<std::vector<std::string>> t[5];
        for (int li = 0; li < 5; ++li) t[li].resize(colunas(li).size());
        for (auto& r : rows) { size_t p = size_t(std::find(par.begin(), par.end(), r.parent) - par.begin()); if (p == par.size()) par.push_back(r.parent); items.push_back(std::to_string(t[r.list][0].size() << 4 | size_t(r.list + 1))); t[r.list][0].push_back(std::to_string(r.guid)); t[r.list][1].push_back(std::to_string(p)); for (size_t c = 0; c < r.col.size(); ++c) t[r.list][c + 2].push_back(r.col[c]); }
        for (int li = 0; li < 5; ++li) { o += std::string(",\"") + kLists[li] + "\":{"; for (size_t c = 0; c < t[li].size(); ++c) o += (c ? ",\"" : "\"") + colunas(li)[c] + "\":{\"$content\":\"int_array\",\"$data\":[" + join(t[li][c]) + "]}"; o += "}"; }
        std::vector<std::string> ps; for (int64_t p : par) ps.push_back(std::to_string(p));
        o += ",\"$0xabb1e011\":{\"$content\":\"int_array\",\"$data\":[" + join(items) + "]},\"$0xd558e4da\":{\"$content\":\"int64_array\",\"$data\":[" + join(ps) + "]}}";
        return o + ",{\"$0x3e226822\":-1073741821,\"$0xfc8f2620\":{\"$0xb4bfeab1\":{\"$content\":\"int64_array\",\"$data\":[" + std::to_string(G(5)) + "]}},\"$0x6ebbccb1\":{\"$0xb4bfeab1\":{\"$content\":\"int64_array\"}}}]}}}";
    }
    Bytes vehicles() const { std::string o = "{\"" GD_CODE "\":{\"$0x7e56d644\":{\"$0x74b31be3\":["; for (size_t i = 0; i < recs.size(); ++i) { auto& r = recs[i]; std::vector<std::string> d; for (char c : r.second) d.push_back(std::to_string(int(uint8_t(c)))); o += (i ? "," : "") + std::string("{\"$0x1b60404d\":") + std::to_string(r.first) + ",\"$0x68c27e33\":1,\"$0x5405a4f4\":" + std::to_string(crc32(r.second)) + ",\"$0x08ccb621\":{\"$content\":\"char_array\",\"$data\":[" + join(d) + "]}}"; } return o + "]}}}"; }
    Bytes tracking() const {
        std::string a, w, l; for (uint32_t s : tracked) { const std::string n = std::to_string(int32_t(s)), v = a.empty() ? "" : ","; a += v + "{\"$0x220584c0\":{\"$content\":\"int_array\"},\"$0xc91de2ed\":{\"$x\":0.000000,\"$y\":0.000000,\"$z\":0.000000},\"$0xfc9de891\":" + n + ",\"$0xa3d2e6fe\":false}"; w += v + "{\"$0x0c928991\":{\"$x\":-487.250000,\"$y\":1212.500000,\"$z\":3.000000},\"$0xe8abc762\":5.503185,\"$0xfc9de891\":" + n + "}"; l += v + "{\"$0xfc9de891\":" + n + ",\"$0x24757f18\":77}"; }
        return "{\"$0x24d043f2\":{\"$0x39f9d084\":{\"$0x45a134ec\":{\"$0x0e889caa\":[" + a + "],\"$0x464def97\":[{\"$0xfb5833a9\":{\"$data\":\"0x0000000000000000\"},\"$0xfc9de891\":0,\"$0xe84872f9\":false}],\"$0xe2508dec\":[" + w + "],\"$0xdc7073fc\":[{\"$0xfc9de891\":0,\"$0x285cceca\":0}],\"$0x7babc747\":[" + l + "]}}}}";
    }
    Bytes jsav() const {
        const std::pair<uint32_t, Bytes> s[] = {{0x029bbf82, "{\"$0x00000001\":\"primeira {[\\\" secao\"}"}, {kSecInv, inventory()}, {0x11223344, "{\"$0x00000002\":[1,2.500000,-3]}"}, {kSecVeh, vehicles()}, {kSecTrack, tracking()}, {0x55667788, "{}"}};
        const uint32_t n = uint32_t(sizeof s / sizeof s[0]); Bytes o = "JSAV"; auto u = [&](uint32_t v) { o.append(reinterpret_cast<const char*>(&v), 4); }; u(3); u(n - 1); u(1); size_t at = 16 + n * 20 + 4;
        for (auto& q : s) { u(q.first); u(1); u(0); u(uint32_t(at)); u(uint32_t(q.second.size())); at += q.second.size() + 3; }
        o += "HEAD"; for (uint32_t i = 0; i < n; ++i) { o += s[i].second; if (i + 1 < n) o += Bytes("\n\0\0", 3); } o += "FIM!"; o.append(64, 0); return o;
    }
    Bytes head() const { Bytes h(HDR, 0); memcpy(&h[0], "ASAV", 4); wr32(h, 4, 2); wr32(h, 8, 1); wr32(h, 0xC, 3); wr32(h, 0x10, 0x180); wr32(h, 0x14, HDR); memcpy(&h[0x20], &time, 8); const std::wstring w = wide(title); memcpy(&h[0x28], w.data(), w.size() * 2); memcpy(&h[0x128], "SARC0001", 8); return h; }
    Bytes asav() const { return encodeAsav(jsav(), head()); }
};
constexpr uint32_t kP1 = 0x82398b06, kP2 = 0x7223969a, kKeyA = 0xF0000A01, kKeyB = 0x10000B02, kKeyC = 0x20000C03, kKeyD = 0x30000D04, kSolta = 0x40000E05, kSerA = 0x91000001;
static const int64_t A = G(100), B = G(120), C = G(140), D = G(160), X = G(180);
static SaveFalso falso() {  // A (com porta-malas) e B (roubado) na garagem 1; C na 2, mas na rua; D fora de garagem; X ainda nao entregue
    SaveFalso s; auto& c = g_cat.cars; const int64_t root = G(1), st = G(2);
    s.row(0, st, root, 0xbad2e902u, 0x111); s.row(2, G(3), root, 0x222, 0x333); s.row(3, G(4), root, 0x444, 0x555, "250"); s.row(4, G(6), root, 0x666, 0x777);
    s.row(0, G(10), st, kP1, 0x888); s.row(0, G(11), G(10), 0x999, 0xAAA); s.row(0, G(12), G(11), 0x87d55cde, kGarageSlot); s.row(0, G(20), st, kP2, 0x889); s.row(0, G(21), G(20), 0x99A, 0xAAB); s.row(0, G(22), G(21), 0x87d55cde, kGarageSlot);
    auto com = [&](size_t i, const char* p, uint32_t n) { return comPlaca(c[i].raw, p, n); };
    s.car(A, G(12), kSpot[0], kSerA, kKeyA, kP1, com(0, "ABC  123", 0x1111), c[0].item); s.rows.back().col[13] = "3185"; s.row(0, G(101), A, 0xd9f82267, 0x23c538be); s.row(0, G(102), A, 0x7521f812, 0x14a65a74, "1", "true");
    s.row(0, G(103), G(101), 0xB0150001, 0xB0150002, "7"); s.row(0, G(104), G(101), 0xB0150003, 0xB0150004, "2", "true"); s.row(0, G(105), G(103), 0xB0150005, 0xB0150006, "31");
    s.car(B, G(12), kSpot[1], 0x12000002, kKeyB, kP1, com(1, "PARTYGRL", 0x2222), c[1].item); s.rows.back().col[15] = "false"; s.recs.push_back({kSolta, com(5, "EMUSO  1", 0x5555)}); s.row(0, G(121), B, 0xd9f82267, 0x23c538be); s.row(0, G(122), G(121), 0xB0150007, 0xB0150008, "9");
    s.car(C, G(22), kSpot[0], 0x13000003, kKeyC, kP2, com(2, "XYZ  789", 0x3333), c[2].item, 0x430); s.rows.back().col[11] = "120274932"; s.rows.back().col[13] = "576059957"; s.rows.back().col[4] = "-1163204303"; s.row(0, G(141), C, 0xd9f82267, 0x23c538be);
    s.car(D, root, 0x0808, 0x14000004, kKeyD, 0, com(3, "RUA  001", 0x4444), c[3].item, 2048); s.car(X, root, 0x0809, 0x15000005, 0, 0, "", c[4].item); s.tracked = {kSerA, 0x14000004, 0x13000003}; return s;
}

// ---------------------------------------------------------------- comparar saves sem usar a conferencia do proprio nucleo
struct Foto { std::map<int64_t, std::string> rows; std::map<int64_t, std::vector<int64_t>> kids; std::map<uint32_t, Bytes> recs; std::map<int64_t, std::vector<std::string>> cars; std::vector<Bytes> other; };
static Foto foto(const Bytes& js) {
    Jsav j(js); Foto f; const Inv v = readInv(j.sec[size_t(j.find(kSecInv))]); f.rows = rowTexts(v); for (auto& r : v.rows) { f.kids[r.parent].push_back(r.guid); if (r.list == 1) for (int c = 2; c < 19; ++c) f.cars[r.guid].push_back(v.list[1][size_t(c)].tok[size_t(r.pos)]); }
    Span a; for (auto& r : readRecs(j.sec[size_t(j.find(kSecVeh))], &a)) f.recs[r.id] = r.raw;
    for (size_t i = 0; i < j.sec.size(); ++i) if (j.ent[i*5] != kSecInv && j.ent[i*5] != kSecVeh && j.ent[i*5] != kSecTrack) f.other.push_back(j.sec[i]);
    return f;
}
static std::set<int64_t> debaixo(const Foto& f, int64_t g) { std::set<int64_t> o{g}; auto k = f.kids.find(g); if (k != f.kids.end()) for (int64_t x : k->second) { auto q = debaixo(f, x); o.insert(q.begin(), q.end()); } return o; }
static std::string arvore(const Foto& f, int64_t g) {  // tudo que esta debaixo de um carro, sem os numeros das linhas
    std::vector<std::string> v; auto k = f.kids.find(g); if (k != f.kids.end()) for (int64_t x : k->second) { const std::string& t = f.rows.at(x); v.push_back(t.substr(0, 2) + t.substr(t.find(',')) + "(" + arvore(f, x) + ")"); } std::sort(v.begin(), v.end()); std::string o; for (auto& s : v) o += s + ";"; return o;
}
static bool restoIgual(const Foto& a, const Foto& b, int64_t ga, uint32_t ka, int64_t gb, uint32_t kb) {  // tirando um carro de cada lado, os dois saves sao iguais
    auto limpa = [](const Foto& f, int64_t g, uint32_t k) { Foto o; const auto x = debaixo(f, g); for (auto& r : f.rows) if (!x.count(r.first)) o.rows.insert(r); for (auto& r : f.recs) if (r.first != k) o.recs.insert(r); return o; };
    const Foto x = limpa(a, ga, ka), y = limpa(b, gb, kb); return x.rows == y.rows && x.recs == y.recs && a.other == b.other;
}
static Bytes semNumero(Bytes r) { if (r.size() > 26) r[24] = r[25] = 0; return r; }
static const Stored* acha(const std::vector<Stored>& v, int64_t g) { for (auto& s : v) if (s.guid == g) return &s; return nullptr; }
static std::string outro(size_t i) { return g_cat.cars[i].id; }

// ---------------------------------------------------------------- pastas de teste
static void apaga(const std::wstring& d) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { const std::wstring n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) apaga(d + n + L"\\"); else DeleteFileW((d + n).c_str()); } while (FindNextFileW(h, &f)); FindClose(h); } RemoveDirectoryW(d.c_str()); }
static void pasta(const std::wstring& p) { for (size_t a = p.find(L'\\', 3); a != std::wstring::npos; a = p.find(L'\\', a + 1)) CreateDirectoryW(p.substr(0, a).c_str(), nullptr); }
static bool existe(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
struct Jogo {  // <tmp>\nome\mods\GD Garage\ e <tmp>\nome\data\...
    std::wstring dir, save; Bytes raw, hdr;
    explicit Jogo(const wchar_t* n, const Bytes& asav = falso().asav()) { const std::wstring b = g_tmp + n + L"\\"; apaga(b); dir = b + L"mods\\GD Garage\\"; save = b + L"data\\PERFIL01\\saves\\0009\\usuario\\SARC0001~abc\\v7\\"; pasta(dir); pasta(save); writeFile(dir + L"catalogo.txt", readFile(g_root + L"pronto\\catalogo.txt")); writeFile(dir + L"encaixes.txt", readFile(g_root + L"pronto\\encaixes.txt")); grava(asav); writeFile(save + L"manifest", "manifesto"); }
    void grava(const Bytes& a) { raw = a; hdr = saveGameHeader(a); writeFile(save + L"0", raw); writeFile(save + L"1", hdr); }
    Bytes js() const { return decodeAsav(readFile(save + L"0")); }
    bool intacto() const { return readFile(save + L"0") == raw && readFile(save + L"1") == hdr && !existe(save + L"0.gdtmp") && !existe(save + L"1.gdtmp"); }
    static Hooks fechado() { Hooks h; h.running = [] { return false; }; return h; }
    Result roda(const char* quebra = nullptr, const char* quebra2 = nullptr) const { Hooks h = fechado(); h.stage = [=](const char* s) { if ((quebra && !strcmp(s, quebra)) || (quebra2 && !strcmp(s, quebra2))) throw Err("falha de teste"); }; return aplicar(dir, h); }
};
static Pending troca(int64_t g, uint32_t k, const std::string& car, const std::string& plate = "") { const Car* c = g_cat.byId(car); return {g, k, car, "Carro antigo", c ? c->label : "Original", "velho", c ? c->model : "orig", plate}; }

// ================================================================ os testes do nucleo
static void tNucleo() {
    group("save: ida e volta", [] {
        const SaveFalso s = falso(); const Bytes js = s.jsav(), a = s.asav(); CHECK(decodeAsav(a) == js); CHECK(parseHead(a).title == s.title); CHECK(parseHead(a).slot == "SARC0001"); CHECK(parseHead(a).time == s.time); CHECK(saveGameHeader(a).size() == 0x128);
        Jsav j(js); const Bytes b = j.build(); Jsav k(b); CHECK(k.sec == j.sec && k.ent == j.ent && k.gap == j.gap); CHECK(encodeAsav(js, a) == a);
        uint32_t r = 12345; for (size_t n : {0u, 1u, 12u, 13u, 14u, 300u, 70000u, 200000u}) { Bytes q; for (size_t i = 0; i < n; ++i) { r = r * 1103515245u + 12345u; q += char((r >> 16) % (n % 2 ? 3 : 250)); } CHECKM(lz4Decompress(lz4Compress(q), n) == q, std::to_string(n)); CHECKM(lz4Decompress(lz4Compress(Bytes(n, 'x')), n) == Bytes(n, 'x'), std::to_string(n)); }
        const auto v = listStored(js, g_cat); CHECK(v.size() == 4); const Stored* sa = acha(v, A); CHECK(sa && sa->parked && !sa->out && sa->spot == 0 && sa->plate == "ABC  123" && sa->property == kP1); const Stored* sc = acha(v, C); CHECK(sc && sc->parked && sc->out); const Stored* sd = acha(v, D); CHECK(sd && !sd->parked && sd->hasPos); CHECK(listPlaces(js, v).size() == 2);
    });
    group("save danificado e recusado", [] {
        const Bytes a = falso().asav(); for (size_t p : {size_t(0), size_t(0x30), size_t(0x160), size_t(HDR + 5), a.size() / 2, a.size() - 1}) { Bytes b = a; b[p] = char(b[p] ^ 0x40); CHECKM(!erro([&] { decodeAsav(b); }).empty(), std::to_string(p)); }
        for (size_t n : {size_t(0), size_t(3), size_t(HDR), a.size() - 16, a.size() - 1}) CHECKM(!erro([&] { decodeAsav(a.substr(0, n)); }).empty(), std::to_string(n));
        auto quebra = [](std::function<void(SaveFalso&)> f) { SaveFalso s = falso(); f(s); return s.jsav(); }; const Swap sw{A, kKeyA, outro(9), ""};
        RECUSA(swapCar(quebra([](SaveFalso& s) { s.rows[1].guid = A; }), g_cat, sw), "inventario danificado"); RECUSA(swapCar(quebra([](SaveFalso& s) { s.recs.erase(s.recs.begin()); }), g_cat, sw), "veiculo sem ficha"); RECUSA(swapCar(quebra([](SaveFalso& s) { s.recs.push_back(s.recs[0]); }), g_cat, sw), "ficha repetida");
        RECUSA(swapCar(quebra([](SaveFalso& s) { s.rows[0].col[0] = "1"; }), g_cat, sw), "save sem lista de propriedades"); RECUSA(swapCar(quebra([](SaveFalso& s) { for (auto& r : s.rows) if (r.guid == B) r.col[9] = std::to_string(int32_t(kKeyA)); }), g_cat, sw), "a ficha deste veiculo e usada por outro");
        RECUSA(swapCar(quebra([](SaveFalso& s) { s.row(3, G(190), G(101), 1, 2); }), g_cat, sw), "este veiculo tem algo que nao sei mover"); RECUSA(swapCar(quebra([](SaveFalso& s) { s.tracked = {kSerA}; }), g_cat, sw), "este veiculo e o ultimo que voce usou. Dirija outro carro, salve e tente de novo");
        RECUSA(swapCar("JSON", g_cat, sw), "conteudo do save desconhecido");
    });
}
static void confereTroca(const Bytes& js, const Bytes& out, int64_t g0, uint32_t k0, int64_t g, uint32_t k, const Car& c) {
    const Foto a = foto(js), b = foto(out); CHECKM(restoIgual(a, b, g0, k0, g, k), c.id); CHECKM(!b.rows.count(g0) && !b.recs.count(k0) && b.recs.count(k), c.id); const auto v = listStored(out, g_cat); const Stored* s = acha(v, g); size_t kids = 0; for (auto& q : c.kids) kids += !q.skip;
    CHECKM(s && s->key == k && s->model == rd32(c.raw, 20) && s->parked && !s->out, c.id); CHECKM(debaixo(b, g).size() == 1 + kids, c.id);
}
// a tunagem que foi junto: a ficha continua valida, cada encaixe inteiro e de um dos dois carros, e o que o dono mudou esta no carro novo
typedef std::map<uint32_t, std::set<uint32_t>> Enc;
static Enc encaixes(const std::vector<uint32_t>& w) { std::set<uint32_t> placa; for (uint32_t x : g_cat.plateWords) if (g_fit.slot(x)) placa.insert(g_fit.slot(x)); Enc o; for (uint32_t x : w) if (const uint32_t s = g_fit.slot(x)) if (!placa.count(s) && !g_cat.plateWords.count(x)) o[s].insert(x); return o; }
static void confereTunagem(const Stored& a, const Stored& b, const Car& novo, const std::string& n) {
    const Car *f = nullptr, *p = nullptr; for (auto& c : g_cat.cars) if (c.hash == a.model) { if (c.preset == a.preset) f = &c; if (!c.preset) p = &c; } if (!f) f = p;
    const Enc velho = encaixes(a.parts), agora = encaixes(b.parts), fab = encaixes(f ? words(f->raw) : std::vector<uint32_t>()), dele = encaixes(words(novo.raw)); auto em = [](const Enc& e, uint32_t s) { auto q = e.find(s); return q == e.end() ? std::set<uint32_t>() : q->second; };
    CHECKM(std::set<uint32_t>(b.parts.begin(), b.parts.end()).size() == b.parts.size(), n + ": peca repetida");
    for (auto& q : agora) CHECKM(em(velho, q.first) == q.second || em(dele, q.first) == q.second, n + ": o encaixe " + hex8(q.first) + " nao e de nenhum dos dois");
    if (a.model == novo.hash) { std::set<uint32_t> s; for (const Enc* e : {&velho, &fab, &dele, &agora}) for (auto& q : *e) s.insert(q.first); for (uint32_t x : s) { const bool mudou = em(velho, x) != em(fab, x); CHECKM(em(agora, x) == em(mudou ? velho : dele, x), n + (mudou ? ": ficou para tras " : ": o que era so de fabrica foi junto ") + hex8(x)); } }
}
static void tLeva() {
    group("a tunagem vai junto na troca", [] {
        const Car *base = g_cat.byId("m440851d8"), *dura = g_cat.byId("s440851d825fd8a86"); CHECK(base && dura); constexpr uint32_t kCor = 0xfdb508cb, kTeto = 0xbc96a7e5; auto em = [&](const Bytes& r, uint32_t s) { for (uint32_t w : words(r)) if (g_fit.slot(w) == s) return w; return 0u; };
        uint32_t cor = 0; for (auto& q : g_fit.parts) if (q.second.slot == kCor && q.first != em(base->raw, kCor) && q.first != em(dura->raw, kCor) && g_fit.lists(q.first, "comet7")) cor = q.first; CHECK(cor);
        std::vector<uint32_t> w; for (uint32_t x : words(base->raw)) w.push_back(g_fit.slot(x) == kCor ? cor : x); const Bytes velho = setWords(base->raw, w); CHECK(plateAt(velho) > 0 && words(velho) == w && setWords(base->raw, words(base->raw)) == base->raw);
        Carried n; const Bytes novo = carryTuning(dura->raw, velho, 0, g_cat, *dura, g_fit, &n); CHECK(n.in == 1 && !n.out && !n.left && em(novo, kCor) == cor && em(novo, kTeto) == em(dura->raw, kTeto) && plateAt(novo) > 0); CHECK(em(dura->raw, kTeto) != em(base->raw, kTeto));
        CHECK(carryTuning(dura->raw, base->raw, 0, g_cat, *dura, g_fit, &n) == dura->raw && !n.in && !n.out && !n.left);  // sem tunagem nada muda
        CHECK(carryTuning(base->raw, dura->raw, dura->preset, g_cat, *base, g_fit, &n) == base->raw);
        size_t i = 0; for (auto& c : g_cat.cars) { const Car& d = g_cat.cars[(i * 131 + 7) % g_cat.cars.size()]; ++i; const Bytes x = carryTuning(c.raw, d.raw, d.preset ^ 1, g_cat, c, g_fit, &n); CHECKM(plateAt(x) > 0 && rd32(x, 20) == c.hash, c.id); std::vector<uint32_t> y = words(x); CHECKM(std::set<uint32_t>(y.begin(), y.end()).size() == y.size(), c.id); }
        RECUSA(loadFit("nada"), "arquivo de encaixes danificado"); RECUSA(loadFit("M|a,b\nS|00000001|0|00000002:5\n"), "arquivo de encaixes danificado"); RECUSA(loadFit("M|a\nS|00000001|0|00000002,00000002\n"), "arquivo de encaixes danificado");
    });
}
static void tTroca() {
    const Bytes js = falso().jsav();
    group("troca muda so o carro escolhido", [&] {
        for (auto q : {std::make_pair(A, kKeyA), std::make_pair(B, kKeyB), std::make_pair(C, kKeyC)}) { int64_t g = 0; uint32_t k = 0; const auto v0 = listStored(js, g_cat); const Bytes out = swapCar(js, g_cat, {q.first, q.second, outro(10), ""}, &g, &k); confereTroca(js, out, q.first, q.second, g, k, g_cat.cars[10]); const auto v = listStored(out, g_cat); CHECK(acha(v, g)->plate == acha(v0, q.first)->plate); CHECK(acha(v, g)->spot == acha(v0, q.first)->spot && acha(v, g)->property == acha(v0, q.first)->property); }
        int64_t g = 0; const Bytes out = swapCar(js, g_cat, {A, kKeyA, outro(10), "NOV 1"}, &g); CHECK(acha(listStored(out, g_cat), g)->plate == "NOV    1");
    });
    group("carro que ainda nao e do jogador", [&] {
        const auto v = listStored(js, g_cat); for (auto& s : v) CHECKM(s.owned == (s.guid != B), hex8(s.key)); const Original o = unpackOriginal(packOriginal(takeOriginal(js, g_cat, B, kKeyB))), oa = takeOriginal(js, g_cat, A, kKeyA); CHECK(o.col[15] == "false" && oa.col[15] == "true"); int64_t g = 0, g2 = 0; uint32_t k = 0, k2 = 0;
        const Bytes t = swapCar(js, g_cat, {B, kKeyB, outro(20), ""}, &g, &k), r = restoreCar(t, g_cat, {g, k, "", ""}, o, &g2, &k2), p = setPlate(js, g_cat, {B, kKeyB, "", "ABC"}); CHECK(acha(listStored(t, g_cat), g)->owned); CHECK(!acha(listStored(r, g_cat), g2)->owned && foto(r).cars.at(g2)[15] == "false"); CHECK(!acha(listStored(p, g_cat), B)->owned);
        // a ficha sem dono no inventario (a do carro em uso) fica como estava
        const Bytes solta = foto(js).recs.at(kSolta); for (const Bytes& b : {t, r, p}) { const Foto f = foto(b); CHECK(f.recs.count(kSolta) && f.recs.at(kSolta) == solta); CHECK(!readInv(Jsav(b).sec[1]).refs.count(kSolta)); }
    });
    group("carro que nao pode ser trocado", [&] {
        RECUSA(swapCar(js, g_cat, {D, kKeyD, outro(1), ""}), "o veiculo precisa estar guardado numa garagem"); RECUSA(swapCar(js, g_cat, {A, kKeyB, outro(1), ""}), "este veiculo mudou no save"); RECUSA(swapCar(js, g_cat, {G(999), 1, outro(1), ""}), "este veiculo nao esta mais no save"); RECUSA(swapCar(js, g_cat, {G(12), 1, outro(1), ""}), "este veiculo nao esta mais no save");
        RECUSA(swapCar(js, g_cat, {A, kKeyA, "nao-existe", ""}), "carro novo nao existe no catalogo"); RECUSA(swapCar(js, g_cat, {A, kKeyA, outro(1), "A-B"}), "a placa so aceita letras sem acento, numeros e espaco"); RECUSA(setPlate(js, g_cat, {D, kKeyD, "", "ABC"}), "o veiculo precisa estar guardado numa garagem"); RECUSA(takeOriginal(js, g_cat, D, kKeyD), "o veiculo precisa estar guardado numa garagem"); RECUSA(takeOriginal(js, g_cat, X, 0), "este veiculo mudou no save");
    });
    group("a placa muda so a placa", [&] {
        const Bytes out = setPlate(js, g_cat, {A, kKeyA, "", "novas1"}); const Foto a = foto(js), b = foto(out); CHECK(a.rows == b.rows && a.other == b.other); CHECK(restoIgual(a, b, A, kKeyA, A, kKeyA)); CHECK(acha(listStored(out, g_cat), A)->plate == "NOV  AS1");
        Bytes r = b.recs.at(kKeyA); const Bytes want = dropWords(a.recs.at(kKeyA), g_cat.plateWords); memcpy(&r[size_t(plateAt(r))], "ABC  123", 8); CHECK(r == want); Jsav ja(js), jb(out); CHECK(ja.sec[size_t(ja.find(kSecTrack))] == jb.sec[size_t(jb.find(kSecTrack))]);
    });
    group("regras da placa", [] {
        for (auto q : std::vector<std::pair<std::string, std::string>>{{"abc123", "ABC  123"}, {"ab 12", "AB    12"}, {"A", "       A"}, {"ABC", "     ABC"}, {"ABCD", "A    BCD"}, {"PARTYGR", " PARTYGR"}, {"partygrl", "PARTYGRL"}, {"ABC  123", "ABC  123"}, {"  X1  ", "      X1"}, {"1 2", "1      2"}}) CHECKM(erro([&] { plateLayout(q.first); }).empty() && plateLayout(q.first) == q.second, q.first + " -> " + plateLayout(q.first));
        RECUSA(plateLayout(""), "a placa esta vazia"); RECUSA(plateLayout("   "), "a placa esta vazia"); RECUSA(plateLayout("ABCDEFGHI"), "a placa aceita ate 8 letras"); RECUSA(plateLayout("A B C"), "use so um espaco, no meio da placa"); RECUSA(plateLayout("ABCD 12"), "com espaco, sao ate 3 letras de cada lado"); RECUSA(plateLayout("\xC3\x87" "A"), "a placa so aceita letras sem acento, numeros e espaco"); RECUSA(plateLayout("bob ru"), "essa placa o jogo usa como vazia. Escolha outra"); RECUSA(plateLayout("BOB   RU"), "essa placa o jogo usa como vazia. Escolha outra");
    });
}
static void volta(const Bytes& js, const Bytes& trocado, int64_t g0, uint32_t k0, int64_t g, uint32_t k, const Original& o, const std::string& nota) {
    int64_t g2 = 0; uint32_t k2 = 0; Bytes out; const std::string e = erro([&] { out = restoreCar(trocado, g_cat, {g, k, "", ""}, o, &g2, &k2); }); if (!CHECKM(e.empty(), nota + e)) return;
    const Foto a = foto(js), b = foto(out); CHECKM(restoIgual(a, b, g0, k0, g2, k2), nota); CHECKM(arvore(a, g0) == arvore(b, g2), nota); CHECKM(semNumero(a.recs.at(k0)) == semNumero(b.recs.at(k2)), nota); const auto v0 = listStored(js, g_cat), v = listStored(out, g_cat); const Stored *s0 = acha(v0, g0), *s = acha(v, g2);
    CHECKM(s && s->parts == s0->parts && s->plate == s0->plate && s->model == s0->model && s->spot == s0->spot && s->property == s0->property && s->preset == s0->preset && s->parked && !s->out, nota);
    auto x = a.cars.at(g0), y = b.cars.at(g2); const bool rua = s0->out; for (size_t c : {6, 9}) x[c] = y[c] = ""; if (rua) { for (size_t c : {4, 11, 13}) { CHECKM(y[c] == "0", nota); x[c] = y[c] = ""; } x[10] = std::to_string(num(x[10]) & ~int64_t(0x1C00)); } CHECKM(x == y, nota);
}
static void tOriginal() {
    const Bytes js = falso().jsav();
    group("trocar e restaurar devolve o original", [&] {
        for (auto q : {std::make_pair(A, kKeyA), std::make_pair(B, kKeyB), std::make_pair(C, kKeyC)}) { const Original o = takeOriginal(js, g_cat, q.first, q.second); int64_t g = 0; uint32_t k = 0; const Bytes t = swapCar(js, g_cat, {q.first, q.second, outro(20), ""}, &g, &k); volta(js, t, q.first, q.second, g, k, unpackOriginal(packOriginal(o)), hex8(q.second)); }
        const Original o = takeOriginal(js, g_cat, A, kKeyA); CHECK(o.parts.size() == 5 && o.plate == "ABC  123" && o.item == g_cat.cars[0].item && o.hash == g_cat.cars[0].hash && !o.label.empty() && o.modelName == g_cat.cars[0].model);
        int64_t g = 0, g2 = 0; uint32_t k = 0, k2 = 0; const Bytes t = swapCar(js, g_cat, {A, kKeyA, outro(20), ""}, &g, &k), n = restoreCar(t, g_cat, {g, k, "", "xyz 9"}, o, &g2, &k2); CHECK(acha(listStored(n, g_cat), g2)->plate == "XYZ    9"); CHECK(arvore(foto(n), g2) == arvore(foto(js), A));
    });
    group("trocas seguidas", [&] {
        const Original o = takeOriginal(js, g_cat, A, kKeyA); Bytes t = js; int64_t g = A; uint32_t k = kKeyA; std::set<int64_t> vistos{A}; for (size_t i = 30; i < 42; ++i) { t = swapCar(t, g_cat, {g, k, outro(i), ""}, &g, &k); CHECKM(vistos.insert(g).second, "numero repetido na troca " + std::to_string(i)); } volta(js, t, A, kKeyA, g, k, o, "depois de 12 trocas");
        const Bytes r = restoreCar(t, g_cat, {g, k, "", ""}, o, &g, &k); const Original o2 = takeOriginal(r, g_cat, g, k); int64_t g3 = 0; uint32_t k3 = 0; const Bytes r2 = swapCar(r, g_cat, {g, k, outro(50), ""}, &g3, &k3); volta(r, r2, g, k, g3, k3, o2, "original de um original");
    });
    group("nunca duplica o original", [&] {
        const Original o = takeOriginal(js, g_cat, A, kKeyA); const std::string m = "o carro original ainda existe neste save, entao nao ha o que restaurar"; RECUSA(restoreCar(js, g_cat, {B, kKeyB, "", ""}, o, nullptr, nullptr), m); RECUSA(restoreCar(js, g_cat, {A, kKeyA, "", ""}, o, nullptr, nullptr), m);
        const Bytes t = swapCar(js, g_cat, {B, kKeyB, outro(20), ""}); RECUSA(restoreCar(t, g_cat, {C, kKeyC, "", ""}, o, nullptr, nullptr), m); RECUSA(restoreCar(swapCar(js, g_cat, {A, kKeyA, outro(20), ""}), g_cat, {G(999), 5, "", ""}, o, nullptr, nullptr), "este veiculo nao esta mais no save");
    });
    group("arquivo do original", [&] {
        Original o = takeOriginal(js, g_cat, A, kKeyA); o.label = "Nome | com \\ e\nquebra \u00E7"; const std::string t = packOriginal(o); const Original u = unpackOriginal(t); CHECK(packOriginal(u) == t && u.label == o.label && u.raw == o.raw && u.col == o.col && u.parts.size() == o.parts.size()); std::string crlf; for (char c : t) { if (c == '\n') crlf += '\r'; crlf += c; } CHECK(packOriginal(unpackOriginal(crlf)) == t);
        const std::string m = "o carro original guardado esta danificado"; int passou = 0; for (size_t i = 0; i < t.size(); i += 7) { std::string b = t; b[i] = char(b[i] ^ 1); passou += erro([&] { unpackOriginal(b); }) != m; } CHECK(!passou); for (size_t n : {size_t(0), size_t(5), t.size() / 2, t.size() - 1}) RECUSA(unpackOriginal(t.substr(0, n)), m);
        auto refaz = [&](const std::string& de, const std::string& para) { std::string b = t.substr(0, t.rfind("S|")); const size_t p = b.find(de); need(p != std::string::npos, "teste errado"); b.replace(p, de.size(), para); return b + "S|" + hex8(crc32(b)) + "\n"; };
        RECUSA(unpackOriginal(refaz("P|-1|", "P|9|")), m); RECUSA(unpackOriginal(refaz(",false", ",]}\"")), m); RECUSA(unpackOriginal(refaz("GDORIGINAL|1", "GDORIGINAL|2")), m);
    });
}
static void tCatalogo() {
    group("os carros do catalogo", [] {
        CHECKM(g_cat.cars.size() == 593, std::to_string(g_cat.cars.size())); std::set<std::string> ids; const Bytes js = falso().jsav(); const Original o = takeOriginal(js, g_cat, A, kKeyA);
        for (auto& c : g_cat.cars) { CHECKM(ids.insert(c.id).second, c.id); CHECKM(c.cat >= 0 && c.cat < int(g_cat.cats.size()) && !c.label.empty() && !c.model.empty(), c.id); int64_t g = 0; uint32_t k = 0; Bytes t; const std::string e = erro([&] { t = swapCar(js, g_cat, {A, kKeyA, c.id, ""}, &g, &k); }); if (!CHECKM(e.empty(), c.id + ": " + e)) continue; confereTroca(js, t, A, kKeyA, g, k, c); volta(js, t, A, kKeyA, g, k, o, c.id); }
    });
}

// ================================================================ arquivos e Aplicar
static void tArquivos() {
    group("lista de mudancas (mudancas.txt)", [] {
        const std::wstring d = g_tmp + L"mudancas\\"; apaga(d); pasta(d); CHECK(readChanges(d).empty()); std::vector<Change> v; for (int i = 0; i < 230; ++i) { Change c; c.id = "id" + std::to_string(i); c.when = "2026-01-02 03:04"; c.kind = i % 3; c.ok = i % 2; c.told = i % 5 == 0; c.from = "a|b\\c\nd\\p"; c.to = "\u00C7\u00E3o"; c.oldModel = "x"; c.newModel = "y"; c.car = i % 3 == 2 ? "o:id1" : "m1"; c.plate = "ABC  123"; c.why = "por que"; c.save = "Miss\u00E3o"; c.guid = -5 - i; c.key = 0xF0000000u + uint32_t(i); c.original = "id1"; c.restored = i % 7 == 0; v.push_back(c); }
        writeChanges(d, v); auto r = readChanges(d); CHECK(r.size() == 200 && r[0].id == "id30" && r.back().id == "id229"); bool eq = r.size() == 200; for (size_t i = 0; i < r.size(); ++i) { const Change &a = r[i], &b = v[i + 30]; eq = eq && a.id == b.id && a.when == b.when && a.kind == b.kind && a.ok == b.ok && a.told == b.told && a.from == b.from && a.to == b.to && a.oldModel == b.oldModel && a.newModel == b.newModel && a.car == b.car && a.plate == b.plate && a.why == b.why && a.save == b.save && a.guid == b.guid && a.key == b.key && a.original == b.original && a.restored == b.restored; } CHECK(eq);
        CHECK(!existe(d + L"mudancas.txt.gdtmp")); Bytes t = readFile(d + L"mudancas.txt"); writeFile(d + L"mudancas.txt", "lixo\n|||\nx|y|9|1|1\n" + t + "cortada|2026"); CHECK(readChanges(d).size() == 200);
        HANDLE h = CreateFileW((d + L"mudancas.txt").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr); bool broken = false; CHECK(readChanges(d, &broken).empty() && broken); CHECK(!erro([&] { writeChanges(d, v); }).empty()); CloseHandle(h); CHECK(readChanges(d, &broken).size() == 200 && !broken); CHECK(!existe(d + L"mudancas.txt.gdtmp"));
    });
    group("trocas marcadas (trocas.txt)", [] {
        const std::wstring d = g_tmp + L"trocas\\"; apaga(d); pasta(d); writePending(d, {{-7, 0xF0000001, "m1", "a|b", "c", "d", "e", ""}, {8, 2, "", "p", "", "", "", "ABC"}, {9, 3, "o:20260102-030405-01", "C", "A", "c", "a", ""}}); auto v = readPending(d); CHECK(v.size() == 3); CHECK(v.size() == 3 && v[0].guid == -7 && v[0].key == 0xF0000001 && v[0].from == "a b" && v[1].plate == "ABC" && v[2].car == "o:20260102-030405-01"); writePending(d, {}); CHECK(!existe(d + L"trocas.txt"));
        CHECK(originalId("20260102-030405-01") && !originalId("") && !originalId("..\\x") && !originalId("a/b") && !originalId("a.b"));
    });
    group("hora do ultimo save e jogo aberto", [] {
        Jogo j(L"hora"); const uint64_t a = saveStamp(j.dir); CHECK(a > 0); HANDLE h = CreateFileW((j.save + L"0").c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); const uint64_t n = a + 50000000; FILETIME f{DWORD(n), DWORD(n >> 32)}; SetFileTime(h, nullptr, nullptr, &f); CloseHandle(h); CHECK(saveStamp(j.dir) == n); CHECK(saveStamp(g_tmp + L"nada\\mods\\GD Garage\\") == 0);
        for (const wchar_t* e : {L"vodka.exe", L"VODKA.EXE", L"larp.exe", L"larp-more-better.exe", L"game_scarlett.exe", L"Game_Scarlett_ship.exe"}) CHECKM(isGame(e), utf8(e)); for (const wchar_t* e : {L"vodka-launcher.exe", L"larp-launcher.exe", L"LARP-Launcher.exe", L"game_scarlett.txt", L"explorer.exe", L"GDGarage-Aplicar.exe", L""}) CHECKM(!isGame(e), utf8(e));
    });
}
static void tAplicar() {
    group("Aplicar: troca, placa e restauracao", [] {
        Jogo j(L"aplicar"); const Bytes js0 = j.js(); CHECK(reg::iniciar(j.dir, L"aplicar", "teste")); CHECK(j.roda().nothing); writePending(j.dir, {troca(A, kKeyA, outro(5)), troca(D, kKeyD, outro(6)), {B, kKeyB, "", "Carro B", "", "b", "", "nova1"}});
        Result r = j.roda(); CHECK(r.ok && r.done == 2 && r.refused == 1 && r.code.empty()); CHECK(r.msg.find("[TROCA-02]") != std::string::npos && r.msg.find(g_cat.cars[5].label) != std::string::npos && r.msg.find("NOV   A1") == std::string::npos); CHECK(!existe(j.dir + L"trocas.txt")); CHECK(readFile(j.dir + L"resultado.txt") == r.msg);
        auto bs = std::vector<std::wstring>(); eachDir(j.dir + L"backups\\", L"*", [&](const std::wstring& n) { bs.push_back(n); }); CHECK(bs.size() == 1); const std::wstring b = j.dir + L"backups\\" + bs.at(0) + L"\\"; CHECK(readFile(b + L"0") == j.raw && readFile(b + L"1") == j.hdr && readFile(b + L"manifest") == "manifesto" && existe(b + L"de-onde.txt")); CHECK(readFile(j.save + L"1") == saveGameHeader(readFile(j.save + L"0")));
        auto h = readChanges(j.dir); CHECK(h.size() == 3); if (h.size() != 3) return; CHECK(h[0].ok && h[0].kind == 0 && h[0].original == h[0].id && h[0].car == outro(5) && h[0].save == "Miss\u00E3o de teste" && h[0].guid != A && !h[0].told); CHECK(!h[1].ok && h[1].why == "o veiculo precisa estar guardado numa garagem" && h[1].original.empty() && h[1].guid == D && h[1].key == kKeyD); CHECK(h[2].ok && h[2].kind == 1 && h[2].guid == B && h[2].key == kKeyB && h[2].original.empty());
        CHECK(acha(listStored(j.js(), g_cat), h[0].guid)->key == h[0].key); CHECK(listFiles(j.dir + L"originais\\*").size() == 1); CHECK(loadOriginal(j.dir, h[0].original).guid == A);
        // B vira C: o original continua sendo o A
        writePending(j.dir, {troca(h[0].guid, h[0].key, outro(7), "xyz9")}); r = j.roda(); CHECK(r.ok && r.done == 1); h = readChanges(j.dir); CHECK(h.size() == 4 && h[3].original == h[0].original && h[3].id != h[0].id); CHECK(listFiles(j.dir + L"originais\\*").size() == 1); const Bytes antes = j.js();
        writePending(j.dir, {troca(h[3].guid, h[3].key, "o:" + h[0].original)}); r = j.roda(); CHECK(r.ok && r.done == 1); h = readChanges(j.dir); CHECK(h.size() == 5 && h[4].kind == 2 && h[4].ok && h[0].restored && h[3].restored && !h[1].restored && !h[2].restored); CHECK(existe(originalPath(j.dir, h[0].original)));
        const Foto x = foto(js0), y = foto(j.js()); CHECK(arvore(x, A) == arvore(y, h[4].guid)); CHECK(semNumero(x.recs.at(kKeyA)) == semNumero(y.recs.at(h[4].key))); CHECK(restoIgual(foto(antes), y, h[3].guid, h[3].key, h[4].guid, h[4].key));
        // o original que voltou sai de novo: ganha um arquivo proprio
        writePending(j.dir, {troca(h[4].guid, h[4].key, outro(8))}); r = j.roda(); h = readChanges(j.dir); CHECK(r.ok && h.size() == 6 && h[5].original == h[5].id && !h[5].restored); CHECK(listFiles(j.dir + L"originais\\*").size() == 2);
        // save antigo de volta: o original ainda existe
        j.grava(j.raw); writePending(j.dir, {troca(B, kKeyB, "o:" + h[0].original)}); r = j.roda(); CHECK(!r.ok && r.refused == 1 && r.msg.find("[TROCA-07]") != std::string::npos && j.intacto()); CHECK(!existe(j.dir + L"trocas.txt")); h = readChanges(j.dir); CHECK(h.size() == 7 && !h[6].ok);
        writePending(j.dir, {troca(B, kKeyB, "o:nao-existe"), troca(B, kKeyB, "o:..\\..\\x")}); r = j.roda(); CHECK(r.refused == 2 && r.msg.find("[TROCA-06]") != std::string::npos && j.intacto());
        const Bytes log = readFile(reg::estado().arquivo); for (const char* p : {"save escolhido", "backup conferido", "save gravado e conferido", "TROCA-02", "TROCA-07", "| troca |", "| save |"}) CHECKM(log.find(p) != Bytes::npos, p); CloseHandle(reg::estado().h); reg::estado().h = INVALID_HANDLE_VALUE;
    });
    group("Aplicar: falha no meio deixa tudo como era", [] {
        Jogo j(L"falhas"); const std::vector<std::pair<const char*, const char*>> k{{"catalogo", "SAVE-10"}, {"ler", "SAVE-12"}, {"montar", "SAVE-13"}, {"backup", "SAVE-14"}, {"gravar", "SAVE-17"}, {"gravar-1", "SAVE-17"}, {"conferir", "SAVE-17"}};
        for (auto& q : k) { writePending(j.dir, {troca(A, kKeyA, outro(5)), troca(D, kKeyD, outro(5))}); const Result r = j.roda(q.first); CHECKM(!r.ok && r.code == q.second && r.done == 0, q.first + (" " + r.code)); CHECKM(j.intacto(), q.first); const auto p = readPending(j.dir); const bool cedo = !strcmp(q.first, "catalogo") || !strcmp(q.first, "ler"); CHECKM(p.size() == (cedo ? 2u : 1u) && p[0].guid == A, q.first); CHECKM(readChanges(j.dir).empty(), q.first); CHECKM(listFiles(j.dir + L"originais\\*").empty(), q.first); CHECKM(r.msg.find(q.second) != std::string::npos, q.first); }
        writePending(j.dir, {troca(A, kKeyA, outro(5))}); Hooks h = Jogo::fechado(); h.running = [] { return true; }; Result r = aplicar(j.dir, h); CHECK(r.code == "SAVE-15" && j.intacto() && readPending(j.dir).size() == 1);
        h = Jogo::fechado(); h.stage = [&](const char* s) { if (!strcmp(s, "backup")) { Bytes b = j.raw; b[HDR + 3] ^= 1; writeFile(j.save + L"0", b); } }; r = aplicar(j.dir, h); CHECK(!r.ok && r.code == "SAVE-14"); j.grava(j.raw);
        r = j.roda("conferir", "voltar"); CHECK(r.code == "SAVE-18" && r.msg.find("backups") != std::string::npos && !listFiles(j.dir + L"originais\\*").empty()); j.grava(j.raw); apaga(j.dir + L"originais\\");
        writeFile(j.dir + L"originais", "um arquivo no lugar da pasta"); r = j.roda(); CHECK(!r.ok && r.refused == 1 && r.msg.find("[TROCA-05]") != std::string::npos && j.intacto() && readPending(j.dir).empty()); DeleteFileW((j.dir + L"originais").c_str());
        writePending(j.dir, {troca(A, kKeyA, outro(5))}); r = j.roda("historico"); CHECK(r.ok && r.done == 1 && r.msg.find("TROCA-11") != std::string::npos && !j.intacto() && readPending(j.dir).empty()); j.grava(j.raw);
        Bytes b = j.raw; b[HDR + 9] ^= 1; writeFile(j.save + L"0", b); writePending(j.dir, {troca(A, kKeyA, outro(5))}); r = j.roda(); CHECK(!r.ok && r.code == "SAVE-12" && readFile(j.save + L"0") == b); b = j.raw; b[2] = '?'; writeFile(j.save + L"0", b); r = j.roda(); CHECK(r.code == "SAVE-11");
    });
    group("Aplicar: idioma", [] {
        Jogo j(L"idioma"); pasta(j.dir + L"idiomas\\"); writeFile(j.dir + L"idiomas\\en.txt", "{0} virou {1}\t{0} became {1}\nSave: {0}\tSave file: {0}\n"); writeFile(j.dir + L"idiomas\\de.txt", "{0} virou {1}\t{1} statt {0}\n"); CHECK(loadLanguage(j.dir) == "pt"); WritePrivateProfileStringW(L"idioma", L"atual", L"de", (j.dir + L"GDGarage.ini").c_str()); CHECK(loadLanguage(j.dir) == "de");
        writePending(j.dir, {troca(A, kKeyA, outro(5))}); const Result r = j.roda(); CHECK(r.msg.find(g_cat.cars[5].label + " statt Carro antigo") != std::string::npos && r.msg.find("Save file: ") != std::string::npos); WritePrivateProfileStringW(L"idioma", L"atual", L"..\\x", (j.dir + L"GDGarage.ini").c_str()); CHECK(loadLanguage(j.dir) == "pt" && idioma::reserva().empty()); idioma::atual().clear();
    });
}
static void tPacotes() {
    group("pacotes de fotos", [] {
        const auto v = listFiles(g_root + L"pronto\\*.pak"); if (v.empty()) return skip("nenhum .pak em pronto"); std::set<std::string> nomes; for (auto& w : v) { const Bytes b = readFile(g_root + L"pronto\\" + w); CHECKM(!b.compare(0, 8, "GDFOTOS1"), utf8(w)); size_t at = 8; int n = 0; bool ok = true; while (at < b.size() && ok) { const size_t k = uint8_t(b[at]); if (at + 5 + k > b.size()) { ok = false; break; } const std::string name = b.substr(at + 1, k); const uint32_t s = rd32(b, at + 1 + k); at += 5 + k; ok = photoName(name) && s > 100 && s <= b.size() - at && !b.compare(at, 2, "\xFF\xD8"); CHECKM(ok, utf8(w) + " " + name); if (ok) CHECKM(nomes.insert(name).second, "repetida: " + name); at += s; ++n; } CHECKM(ok && at == b.size() && n > 0, utf8(w)); } printf("  %zu fotos em %zu pacotes\n", nomes.size(), v.size());
        CHECK(photoName("m0d4e5f4d.jpg") && !photoName("..\\a.jpg") && !photoName("m.jpg") && !photoName("x12.jpg") && !photoName("m12.png"));
    });
}

// ================================================================ a tunagem: o arquivo de pecas e a conferencia do save
static void tTunagem() {
    group("arquivo de pecas (tunagem.txt)", [] {
        const Tuning t = loadTuning(readFile(g_root + L"pronto\\tunagem.txt")); std::set<uint32_t> slots; for (auto& s : kTuneSlots) { CHECKM(slots.insert(s.id).second, s.name); CHECK(s.group >= 0 && s.group < int(sizeof kTuneGroups / sizeof kTuneGroups[0])); } std::set<uint32_t> usados; for (auto& p : t.parts) { usados.insert(p.slot); CHECK(slots.count(p.slot)); } CHECK(usados == slots);
        std::map<std::string, std::string> low; for (auto& m : g_cat.models) { std::string n = m.second.first; for (char& c : n) if (c >= 'A' && c <= 'Z') c += 32; low[n] = m.second.second; } int com = 0; for (auto& m : low) com += t.models.count(m.first); CHECKM(com > 250, std::to_string(com)); printf("  %zu pecas, %d de %zu modelos do catalogo com pecas proprias\n", t.parts.size(), com, low.size());
        // o Marshall, que nenhuma oficina do jogo aceita, tem de ter o que por
        CHECK(low.count("marshall")); auto n = [&](const char* m, uint32_t slot) { for (auto& s : kTuneSlots) if (s.id == slot) return t.options(m, s).size(); return size_t(0); }; CHECK(n("marshall", 0x5fbd8e4d) == 1); { size_t com = 0, pagas = 0; for (auto& s : kTuneSlots) if (s.id == 0x5fbd8e4d) com = t.options("marshall", s, true).size(); CHECK(com == 5); for (auto& p : t.parts) pagas += p.paid; CHECK(pagas > 500); for (auto& m : t.models) for (auto& s : kTuneSlots) for (auto* p : t.options(m.first, s)) if (p->paid) CHECKM(false, m.first); }  /* as outras 4 so com a Ultimate */ CHECK(n("marshall", 0x805d8f10) == 15); CHECK(n("marshall", 0x253270ab) == 32); CHECK(n("marshall", 0xfdb508cb) == 250); CHECK(n("nao existe", 0x5fbd8e4d) == 0); CHECK(t.find(0x752077dc)->name == "@E2"); CHECK(t.find(0xabafccff)->name == "@S1"); CHECK(t.find(0xefeb79a3)->name == "@N2"); for (auto& q : kPerf) for (uint32_t w : {q.engine, q.gearbox, q.turbo, q.boost}) CHECK(!w || t.find(w)); CHECK(n("nao existe", 0xfdb508cb) == 250);
        CHECK(!erro([] { loadTuning("M|x|1\n"); }).empty()); CHECK(!erro([] { loadTuning("P|00000001|00000002|0|a|\nM|x|5\n"); }).empty()); CHECK(!erro([] { loadTuning(""); }).empty());
    });
    group("tunagem gravada no save", [] {
        const std::set<uint32_t> a{1, 2, 3}, b{1, 4, 5}; const TuneCheck c = tuneDiff(a, b); CHECK((c.in == std::set<uint32_t>{4, 5})); CHECK((c.out == std::set<uint32_t>{2, 3})); CHECK(tuneSaved(c, {1, 4, 5, 9})); CHECK(!tuneSaved(c, {1, 4})); CHECK(!tuneSaved(c, {1, 2, 4, 5})); CHECK(!tuneSaved(c, {1, 2, 3}));
        const TuneCheck d = tuneJoin(c, tuneDiff(b, {1, 2, 5, 7})); CHECK((d.in == std::set<uint32_t>{5, 7})); CHECK((d.out == std::set<uint32_t>{3})); const TuneCheck z = tuneJoin(c, tuneDiff(b, a)); CHECK(z.in.empty() && z.out.empty());
        const Tuning t = loadTuning("P|00000010|000000aa|0|a|\nP|00000011|000000aa|0|b|0.5\nP|00000012|000000bb|0|c|\nM|x|0,2\n"); CHECK(t.fitted({0x11, 0x99}, 0xaa) == 0x11); CHECK(t.fitted({0x12}, 0xaa) == 0); CHECK(t.find(0x11)->sized && t.find(0x11)->value == 0.5f && !t.find(0x10)->sized); CHECK(t.options("x", {0xaa, 0, "", 0}).size() == 1); CHECK(t.options("x", {0xaa, 0, "", S_ANY}).size() == 2);
    });
}

// ================================================================ os textos: tudo que o codigo mostra tem de estar nos idiomas
struct Literal { std::string text, where; };
static std::string utf(uint32_t c) { std::string o; if (c < 0x80) o += char(c); else if (c < 0x800) { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); } else if (c < 0x10000) { o += char(0xE0 | c >> 12); o += char(0x80 | ((c >> 6) & 63)); o += char(0x80 | (c & 63)); } else { o += char(0xF0 | c >> 18); o += char(0x80 | ((c >> 12) & 63)); o += char(0x80 | ((c >> 6) & 63)); o += char(0x80 | (c & 63)); } return o; }
static std::string semComentarios(const std::string& s) {
    std::string o; for (size_t i = 0; i < s.size();) { if (s[i] == '"' || (s[i] == '\'' && !(i && isalnum(uint8_t(s[i - 1]))))) { const char q = s[i]; size_t e = i + 1; while (e < s.size() && s[e] != q && s[e] != '\n') e += s[e] == '\\' ? 2 : 1; o.append(s, i, e + 1 - i); i = e + 1; } else if (!s.compare(i, 2, "//")) while (i < s.size() && s[i] != '\n') ++i; else if (!s.compare(i, 2, "/*")) { const size_t e = s.find("*/", i); i = e == std::string::npos ? s.size() : e + 2; } else o += s[i++]; } return o;
}
static std::string literal(const std::string& s, size_t& i) {  // le "..." "..." (emendadas) a partir de i, com os escapes de C
    std::string o; while (i < s.size() && s[i] == '"') { for (++i; i < s.size() && s[i] != '"';) { if (s[i] != '\\') { o += s[i++]; continue; } const char c = s[i + 1]; i += 2; if (c == 'u' || c == 'U') { const size_t n = c == 'u' ? 4 : 8; o += utf(uint32_t(strtoul(s.substr(i, n).c_str(), nullptr, 16))); i += n; } else if (c == 'x') { size_t n = 0; while (isxdigit(uint8_t(s[i + n]))) ++n; o += char(strtoul(s.substr(i, n).c_str(), nullptr, 16)); i += n; } else if (c >= '0' && c <= '7') { size_t n = 1; while (n < 3 && s[i - 1 + n] >= '0' && s[i - 1 + n] <= '7') ++n; o += char(strtoul(s.substr(i - 1, n).c_str(), nullptr, 8)); i += n - 1; } else o += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c; } ++i; const size_t a = i; while (i < s.size() && isspace(uint8_t(s[i]))) ++i; if (i >= s.size() || s[i] != '"') { i = a; break; } } return o;
}
static void literais(const std::string& fonte, const std::string& nome, std::vector<Literal>& out) {
    const std::string s = semComentarios(fonte); size_t linha = 1, ate = 0; for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '"') { literal(s, i); --i; continue; }
        if (s[i] == '\'' && !(i && isalnum(uint8_t(s[i - 1])))) { for (++i; i < s.size() && s[i] != '\''; ++i) i += s[i] == '\\'; continue; }
        if (!(isalpha(uint8_t(s[i])) || s[i] == '_') || (i && (isalnum(uint8_t(s[i - 1])) || s[i - 1] == '_'))) continue;
        size_t e = i; while (e < s.size() && (isalnum(uint8_t(s[e])) || s[e] == '_')) ++e; const std::string w = s.substr(i, e - i); if (e >= s.size() || s[e] != '(' || (w != "T" && w != "N_" && w != "need" && w != "Err")) { i = e - 1; continue; }
        for (; ate < i; ++ate) linha += s[ate] == '\n'; int d = 0; int arg = 0; bool vale = true; std::string ult; bool tem = false;  // vale: estamos no comeco de um valor (inicio do argumento, ou depois de ? ou :)
        for (size_t p = e; p < s.size(); ++p) { const char c = s[p]; if (c == '(' || c == '{' || c == '[') { ++d; vale = d == 1; continue; } if (c == ')' || c == '}' || c == ']') { if (!--d) break; vale = false; continue; } if (isspace(uint8_t(c))) continue;
            if (c == ',' && d == 1) { ++arg; vale = true; tem = false; continue; } if ((c == '?' || c == ':') && d == 1) { vale = true; continue; }
            if (c == '\'') { ++p; while (p < s.size() && s[p] != '\'') p += s[p] == '\\' ? 2 : 1; vale = false; continue; }
            if (c == '"') { const std::string t = literal(s, p); --p; if (d == 1 && vale) { if (w == "need") { ult = t; tem = true; } else if (!arg) out.push_back({t, nome + ":" + std::to_string(linha)}); } vale = false; continue; } vale = false; }
        if (w == "need" && tem && arg) out.push_back({ult, nome + ":" + std::to_string(linha)});
        i = e;
    }
}
static std::vector<Literal> todosLiterais() { std::vector<Literal> v; for (const wchar_t* m : {L"*.cpp", L"*.hpp"}) for (auto& f : listFiles(g_root + L"codigo\\" + m)) literais(readFile(g_root + L"codigo\\" + f), utf8(f), v); return v; }
static std::multiset<std::string> lacunas(const std::string& s) { std::multiset<std::string> o; for (size_t i = 0; i + 2 < s.size(); ++i) if (s[i] == '{' && isdigit(uint8_t(s[i + 1])) && s[i + 2] == '}') o.insert(s.substr(i, 3)); return o; }
static std::string umaLinha(std::string s) { for (size_t a = 0; (a = s.find('\n', a)) != std::string::npos; a += 2) s.replace(a, 1, "\\n"); return s; }
static void tTextos() {
    group("leitor de textos do codigo", [] {
        std::vector<Literal> v; literais("T(\"a\\u00E3 \\\"x\\\" \" \"b\", y); // T(\"nao\")\nneed(f(\"nao\") && a, \"motivo\"); throw Err(\"erro\"); T(e.what()); xT(\"nao\"); T(k ? \"sim\" : \"talvez\"); T(\"\\xC3\\x89\"); N_(\"marca\"); T(std::string(\"nao\")); T(\"t\", \"nao\"); if (a == '\"') need(a == '\"', \"m2\"); /* T(\"nao\") */", "x", v);
        std::string o; for (auto& l : v) o += l.text + ";"; CHECKM(o == "a\u00E3 \"x\" b;motivo;erro;sim;talvez;\u00C9;marca;t;m2;", o);
        std::set<std::string> t; for (auto& l : todosLiterais()) t.insert(l.text); CHECK(t.size() > 60); printf("  %zu textos no codigo\n", t.size());
        // a tabela dos codigos usa as mesmas frases do nucleo: se uma mudar la, o codigo da falha se perde
        const std::string a = readFile(g_root + L"codigo\\aplicar.hpp"); int n = 0; for (size_t p = 0; (p = a.find("\", \"TROCA-", p)) != std::string::npos; ++p) { const size_t q = a.rfind('"', p - 1); const std::string w = a.substr(q + 1, p - q - 1); if (a[q - 1] != '{') continue; ++n; CHECKM(t.count(w), "frase da tabela que ninguem usa: " + w); CHECK(std::string(failCode(w)) == a.substr(p + 4, 8)); } CHECK(n > 20);
    });
    group("idiomas", [] {
        const std::wstring d = g_root + L"pronto\\idiomas\\"; if (!isDir(d)) return skip("a pasta pronto/idiomas ainda nao existe: nenhuma traducao foi conferida");
        std::map<std::string, idioma::Textos> k; for (auto& f : listFiles(d + L"*.txt")) {
            const Bytes b = readFile(d + f); const std::string n = utf8(f); CHECKM(b.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, b.data(), int(b.size()), nullptr, 0) > 0, n + ": nao e UTF-8 valido"); const std::string c = n.substr(0, n.size() - 4); CHECKM(idioma::porCodigo(c) >= 0, n + ": codigo desconhecido"); k[c] = idioma::ler(b);
            std::set<std::string> v; int ln = 0; for (auto l : split(b.compare(0, 3, "\xEF\xBB\xBF") ? b : b.substr(3), '\n')) { ++ln; if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.empty() || l[0] == '#') continue; const size_t t = l.find('\t'); CHECKM(t != std::string::npos && t > 0 && t + 1 < l.size() && l.find('\t', t + 1) == std::string::npos, n + ":" + std::to_string(ln) + ": a linha precisa de chave, um TAB e a traducao"); if (t != std::string::npos) CHECKM(v.insert(l.substr(0, t)).second, n + ":" + std::to_string(ln) + ": chave repetida"); }
            for (auto& q : k[c]) CHECKM(lacunas(q.first) == lacunas(q.second), n + ": {n} diferente em: " + umaLinha(q.first));
        }
        for (auto& l : idioma::kLinguas) if (std::string(l.codigo) != "pt") CHECKM(k.count(l.codigo), std::string("falta o arquivo ") + l.codigo + ".txt");
        if (!k.count("en")) return; const auto& en = k["en"]; std::set<std::string> usados; for (auto& l : todosLiterais()) { if (l.text.empty() || !usados.insert(l.text).second) continue; CHECKM(en.count(l.text), l.where + ": falta em en.txt: " + umaLinha(l.text)); }
        for (auto& q : k) if (q.first != "en" && q.first != "pt") { for (auto& e : en) CHECKM(q.second.count(e.first), q.first + ".txt: falta: " + umaLinha(e.first)); for (auto& e : q.second) CHECKM(en.count(e.first), q.first + ".txt: sobra (nao esta em en.txt): " + umaLinha(e.first)); }
        if (k.count("pt")) for (auto& e : k["pt"]) CHECKM(en.count(e.first), "pt.txt: sobra (nao esta em en.txt): " + umaLinha(e.first));
        int extra = 0; for (auto& e : en) extra += !usados.count(e.first); if (extra) printf("  aviso: %d chaves de en.txt nao aparecem como T(\"...\") no codigo\n", extra);
    });
}

// ================================================================ um save de verdade, so se pedirem
static void tReal() {
    wchar_t e[MAX_PATH] = {}; group("save de verdade (GD_SAVE_REAL)", [&] {
        if (!GetEnvironmentVariableW(L"GD_SAVE_REAL", e, MAX_PATH)) return skip("sem a variavel GD_SAVE_REAL"); std::wstring d = e; if (d.back() != L'\\') d += L'\\'; const auto s = findSaves(d); CHECK(!s.empty()); int carros = 0, trocas = 0, uso = 0, placas = 0; std::map<std::string, int> outros;
        for (size_t i = 0; i < s.size(); ++i) { const Bytes raw = readFile(s[i].dir + L"0"), js = decodeAsav(raw); CHECK(saveGameHeader(raw) == readFile(s[i].dir + L"1")); CHECK(decodeAsav(encodeAsav(js, raw)) == js);
            for (auto& c : listStored(js, g_cat)) if (c.parked) { ++carros; const std::string n = "save " + std::to_string(i) + " carro " + std::to_string(carros); int64_t g = 0; uint32_t k = 0; Bytes t; const Car& novo = g_cat.cars[size_t(carros * 37) % g_cat.cars.size()];
                const std::string m = erro([&] { t = swapCar(js, g_cat, {c.guid, c.key, novo.id, ""}, &g, &k); }); if (!m.empty()) { if (!strcmp(failCode(m), "TROCA-08")) ++uso; else { ++outros[m]; CHECKM(false, n + ": " + m); } continue; } ++trocas;
                const Original o = unpackOriginal(packOriginal(takeOriginal(js, g_cat, c.guid, c.key))); confereTroca(js, t, c.guid, c.key, g, k, novo); volta(js, t, c.guid, c.key, g, k, o, n);
                std::vector<const Car*> alvos{&novo}; for (auto& q : g_cat.cars) if (q.hash == c.model) alvos.push_back(&q); for (const Car* q : alvos) { int64_t g3 = 0; uint32_t k3 = 0; Carried got; const Bytes u = swapCar(js, g_cat, {c.guid, c.key, q->id, ""}, &g3, &k3, &g_fit, &got); confereTroca(js, u, c.guid, c.key, g3, k3, *q); const auto lu = listStored(u, g_cat); const Stored* b = acha(lu, g3); CHECK(b != nullptr); if (b) confereTunagem(c, *b, *q, n + " -> " + q->label); volta(js, u, c.guid, c.key, g3, k3, o, n + " com tunagem"); if (!i) printf("  %s -> %s: %d foram, %d sairam, %d nao servem\n", c.name.c_str(), q->label.c_str(), got.in, got.out, got.left); }
                int64_t g2 = 0; uint32_t k2 = 0; const Bytes t2 = swapCar(t, g_cat, {g, k, g_cat.cars[3].id, ""}, &g2, &k2); volta(js, t2, c.guid, c.key, g2, k2, o, n + " (duas trocas)");
                if (erro([&] { setPlate(js, g_cat, {c.guid, c.key, "", "TESTE1"}); }).empty()) ++placas; } }
        printf("  %zu saves, %d carros em garagem, %d trocados e restaurados, %d recusados por estarem em uso, %d placas\n", s.size(), carros, trocas, uso, placas);
        if (s.empty()) return; Jogo j(L"real", readFile(s[0].dir + L"0")); const Bytes js = j.js(); std::vector<Pending> p; for (auto& c : listStored(js, g_cat)) if (c.parked) p.push_back(troca(c.guid, c.key, outro(11))); if (p.empty()) return; writePending(j.dir, p); Result r = j.roda(); CHECK(r.ok); const auto h = readChanges(j.dir); std::vector<Pending> b; for (auto& c : h) if (c.ok) b.push_back(troca(c.guid, c.key, "o:" + c.original)); writePending(j.dir, b); r = j.roda(); CHECK(r.ok && r.refused == 0 && r.done == int(b.size()));
        const Foto x = foto(js), y = foto(j.js()); const auto h2 = readChanges(j.dir); size_t n = h.size(); for (size_t i = 0; i < h.size(); ++i) if (h[i].ok) { CHECK(arvore(x, p[i].guid) == arvore(y, h2[n].guid)); CHECK(semNumero(x.recs.at(p[i].key)) == semNumero(y.recs.at(h2[n].key))); ++n; } printf("  Aplicar de ponta a ponta: %zu trocas e %zu restauracoes numa copia\n", b.size(), b.size()); apaga(g_tmp + L"real\\");
    });
}
int main() {
    SetConsoleOutputCP(CP_UTF8); wchar_t b[MAX_PATH] = {}; GetCurrentDirectoryW(MAX_PATH, b); g_root = std::wstring(b) + L"\\"; if (!existe(g_root + L"pronto\\catalogo.txt")) { fprintf(stderr, "rode na raiz do repositorio (codigo/build.sh testes)\n"); return 2; }
    g_tmp = g_root + L"build\\teste-tmp\\"; apaga(g_tmp); pasta(g_tmp); try { g_cat = loadCatalog(readFile(g_root + L"pronto\\catalogo.txt")); g_fit = loadFit(readFile(g_root + L"pronto\\encaixes.txt")); } catch (const std::exception& e) { fprintf(stderr, "catalogo.txt: %s\n", e.what()); return 1; }
    tNucleo(); tLeva(); tTroca(); tOriginal(); tCatalogo(); tArquivos(); tAplicar(); tPacotes(); tTunagem(); tTextos(); tReal(); apaga(g_tmp);
    printf("\n%s: %d conferencias, %d falhas, %d grupo(s) pulado(s)\n", g_fails ? "FALHOU" : "PASSOU", g_checks, g_fails, g_skips); return g_fails ? 1 : 0;
}
