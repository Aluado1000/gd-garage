// GD Garage - nucleo: le e grava o save (ASAV/JSAV) e troca um veiculo guardado por outro.
// Logica da troca portada do Save Garage, (C) 2026 NotHGM, GPL-3.0 (github.com/NotHGM). Formato do container:
// gta6-ps5-to-victory (MIT, Noamb15) e GTA-6-Save-decrypt (alfizari). Este arquivo tambem e GPL-3.0.
// Regra de ouro: qualquer coisa fora do esperado lanca Err e nada e gravado.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace gd {
using Bytes = std::string;
struct Err : std::runtime_error { using std::runtime_error::runtime_error; };
inline void need(bool ok, const char* why) { if (!ok) throw Err(why); }

inline uint32_t rd32(const Bytes& b, size_t o) { need(o + 4 <= b.size(), "arquivo curto"); uint32_t v; memcpy(&v, b.data() + o, 4); return v; }
inline uint64_t rd64(const Bytes& b, size_t o) { need(o + 8 <= b.size(), "arquivo curto"); uint64_t v; memcpy(&v, b.data() + o, 8); return v; }
inline void wr32(Bytes& b, size_t o, uint32_t v) { need(o + 4 <= b.size(), "arquivo curto"); memcpy(&b[o], &v, 4); }
inline std::string hex8(uint32_t v) { char s[12]; snprintf(s, sizeof s, "%08x", v); return s; }

// ---------------------------------------------------------------- hashes
inline uint32_t joaat(const std::string& s) {
    uint32_t h = 0;
    for (char ch : s) { uint8_t c = uint8_t(ch); if (c >= 'A' && c <= 'Z') c += 32; h += c; h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; h += h << 15; return h;
}
inline uint32_t joaatSigned(const char* p, size_t n, uint32_t x) {
    for (size_t i = 0; i < n; ++i) { x += uint32_t(int32_t(int8_t(p[i]))); x += x << 10; x ^= x >> 6; }
    x += x << 3; x ^= x >> 11; x += x << 15; return x;
}
inline uint32_t crc32(const Bytes& b) {
    static uint32_t t[256]; static bool init = false;
    if (!init) { for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; } init = true; }
    uint32_t c = 0xFFFFFFFFu;
    for (char ch : b) c = t[(c ^ uint8_t(ch)) & 255] ^ (c >> 8);
    return ~c;
}
inline uint32_t ror(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
inline void sha256Blocks(uint32_t st[8], const uint8_t* p, size_t blocks) {
    static const uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    while (blocks--) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = uint32_t(p[i*4]) << 24 | uint32_t(p[i*4+1]) << 16 | uint32_t(p[i*4+2]) << 8 | p[i*4+3];
        for (int i = 16; i < 64; ++i) {
            uint32_t a = w[i-15], b = w[i-2];
            w[i] = w[i-16] + (ror(a,7) ^ ror(a,18) ^ (a >> 3)) + w[i-7] + (ror(b,17) ^ ror(b,19) ^ (b >> 10));
        }
        uint32_t s[8]; memcpy(s, st, 32);
        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = s[7] + (ror(s[4],6) ^ ror(s[4],11) ^ ror(s[4],25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
            uint32_t t2 = (ror(s[0],2) ^ ror(s[0],13) ^ ror(s[0],22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s[7]=s[6]; s[6]=s[5]; s[5]=s[4]; s[4]=s[3]+t1; s[3]=s[2]; s[2]=s[1]; s[1]=s[0]; s[0]=t1+t2;
        }
        for (int i = 0; i < 8; ++i) st[i] += s[i];
        p += 64;
    }
}
inline Bytes sha256Resume(const uint32_t state[8], const Bytes& msg) {
    uint32_t st[8]; memcpy(st, state, 32);
    uint64_t total = 64 + msg.size();
    Bytes m = msg; m.push_back(char(0x80));
    while ((m.size() + 8) % 64) m.push_back(0);
    for (int i = 7; i >= 0; --i) m.push_back(char((total * 8) >> (i * 8)));
    sha256Blocks(st, reinterpret_cast<const uint8_t*>(m.data()), m.size() / 64);
    Bytes o(32, 0);
    for (int i = 0; i < 8; ++i) for (int k = 0; k < 4; ++k) o[i*4+k] = char(st[i] >> (24 - 8*k));
    return o;
}

// ---------------------------------------------------------------- AES-256-CTR
struct Aes256 {
    uint8_t sbox[256], rk[240];
    static uint8_t xt(uint8_t x) { return uint8_t((x << 1) ^ (x >> 7) * 0x1b); }
    explicit Aes256(const uint8_t key[32]) {
        uint8_t p = 1, q = 1;
        do {
            p = uint8_t(p ^ (p << 1) ^ (p & 0x80 ? 0x1b : 0));
            q ^= uint8_t(q << 1); q ^= uint8_t(q << 2); q ^= uint8_t(q << 4); if (q & 0x80) q ^= 0x09;
            auto rl = [](uint8_t v, int s) { return uint8_t(v << s | v >> (8 - s)); };
            sbox[p] = uint8_t(q ^ rl(q,1) ^ rl(q,2) ^ rl(q,3) ^ rl(q,4) ^ 0x63);
        } while (p != 1);
        sbox[0] = 0x63;
        memcpy(rk, key, 32);
        uint8_t rc = 1;
        for (int i = 8; i < 60; ++i) {
            uint8_t t[4]; memcpy(t, rk + (i-1)*4, 4);
            if (i % 8 == 0) { uint8_t a = t[0]; t[0] = uint8_t(sbox[t[1]] ^ rc); t[1] = sbox[t[2]]; t[2] = sbox[t[3]]; t[3] = sbox[a]; rc = xt(rc); }
            else if (i % 8 == 4) for (auto& x : t) x = sbox[x];
            for (int k = 0; k < 4; ++k) rk[i*4+k] = rk[(i-8)*4+k] ^ t[k];
        }
    }
    void block(const uint8_t in[16], uint8_t s[16]) const {
        for (int i = 0; i < 16; ++i) s[i] = in[i] ^ rk[i];
        for (int r = 1; r <= 14; ++r) {
            uint8_t t[16];
            for (int c = 0; c < 4; ++c) for (int w = 0; w < 4; ++w) t[c*4+w] = sbox[s[((c+w)%4)*4+w]];
            if (r < 14) for (int c = 0; c < 4; ++c) {
                uint8_t* a = t + c*4; uint8_t e = a[0]^a[1]^a[2]^a[3], f = a[0];
                a[0] ^= e ^ xt(a[0]^a[1]); a[1] ^= e ^ xt(a[1]^a[2]); a[2] ^= e ^ xt(a[2]^a[3]); a[3] ^= e ^ xt(a[3]^f);
            }
            for (int i = 0; i < 16; ++i) s[i] = t[i] ^ rk[r*16+i];
        }
    }
};
// Valores publicados por alfizari (GTA-6-Save-decrypt), como estao em gta6-ps5-to-victory/src/params.rs.
static const uint8_t kKey[32] = {0x76,0xa1,0x50,0x74,0xd1,0xda,0xee,0xa8,0x7a,0x1d,0x19,0xef,0xac,0x61,0xe8,0xba,0xb3,0xcc,0xe5,0xa1,0x96,0x58,0xc5,0xf5,0xcb,0x99,0x8d,0x22,0x61,0x91,0x9e,0xb2};
static const uint8_t kCtr[16] = {0x63,0x70,0xed,0xc3,0xc5,0x8a,0xa5,0x6e,0xaa,0xc4,0x55,0x0b,0x68,0x55,0x6e,0x06};
static const uint32_t kInner[8] = {0x4710eaaa,0x037ccc2c,0x6f0951e4,0xf47e5cab,0x4336b48a,0xd406ccbd,0xffb06142,0x3ab12b69};
static const uint32_t kOuter[8] = {0x249f1d72,0x38af7fb4,0xfb751a8b,0x18cc9974,0x1983ca88,0x9600194a,0x1f423665,0x81b17751};
inline void ctr(Bytes& d) {
    static const Aes256 aes(kKey);
    uint8_t c[16], k[16]; memcpy(c, kCtr, 16);
    for (size_t i = 0; i < d.size(); i += 16) {
        aes.block(c, k);
        for (size_t j = 0; j < 16 && i + j < d.size(); ++j) d[i+j] = char(uint8_t(d[i+j]) ^ k[j]);
        for (int j = 15; j >= 0 && ++c[j] == 0; --j) {}
    }
}

// ---------------------------------------------------------------- LZ4 (bloco puro)
inline Bytes lz4Decompress(const Bytes& s, size_t want) {
    Bytes o; o.reserve(want); size_t i = 0, n = s.size();
    auto u = [&](size_t k) { need(k < n, "LZ4 cortado"); return uint8_t(s[k]); };
    while (i < n) {
        uint8_t t = u(i++); size_t lit = t >> 4;
        if (lit == 15) { uint8_t x; do { x = u(i++); lit += x; } while (x == 255); }
        need(i + lit <= n && o.size() + lit <= want, "LZ4 invalido");
        o.append(s, i, lit); i += lit;
        if (i == n) break;
        size_t off = u(i) | size_t(u(i+1)) << 8; i += 2;
        size_t len = t & 15;
        if (len == 15) { uint8_t x; do { x = u(i++); len += x; } while (x == 255); }
        len += 4;
        need(off && off <= o.size() && o.size() + len <= want, "LZ4 invalido");
        for (size_t p = o.size() - off; len--; ++p) o.push_back(o[p]);
    }
    need(o.size() == want, "LZ4 tamanho errado");
    return o;
}
inline Bytes lz4Compress(const Bytes& s) {
    Bytes o; o.reserve(s.size() / 2); const size_t n = s.size();
    std::vector<int32_t> tab(1 << 16, -1);
    auto h = [&](size_t i) { uint32_t v; memcpy(&v, &s[i], 4); return (v * 2654435761u) >> 16; };
    auto len = [&](size_t v) { for (; v >= 255; v -= 255) o.push_back(char(255)); o.push_back(char(v)); };
    size_t a = 0, i = 0;
    while (n >= 13 && i + 12 < n) {
        uint32_t k = h(i); int32_t c = tab[k]; tab[k] = int32_t(i);
        if (c < 0 || i - size_t(c) > 65535 || memcmp(&s[size_t(c)], &s[i], 4)) { ++i; continue; }
        size_t m = 4; while (i + m < n - 5 && s[size_t(c)+m] == s[i+m]) ++m;
        size_t lit = i - a, ml = m - 4;
        o.push_back(char((lit < 15 ? lit : 15) << 4 | (ml < 15 ? ml : 15)));
        if (lit >= 15) len(lit - 15);
        o.append(s, a, lit); size_t off = i - size_t(c);
        o.push_back(char(off)); o.push_back(char(off >> 8));
        if (ml >= 15) len(ml - 15);
        i += m; a = i;
    }
    size_t lit = n - a;
    o.push_back(char((lit < 15 ? lit : 15) << 4)); if (lit >= 15) len(lit - 15);
    o.append(s, a, lit);
    return o;
}

// ---------------------------------------------------------------- container ASAV (Xbox)
constexpr size_t HDR = 0x170, TAG = 32;
inline uint32_t headerSum(const Bytes& raw) { Bytes h = raw.substr(0, HDR); wr32(h, 0x160, 0); return joaatSigned(h.data(), HDR, 0x4BF672EDu); }
inline Bytes saveTag(const Bytes& covered) { return sha256Resume(kOuter, sha256Resume(kInner, covered)); }
struct Head { std::string slot, title; uint64_t time = 0; };
inline Head parseHead(const Bytes& raw) {
    need(raw.size() >= HDR && raw.compare(0, 4, "ASAV") == 0, "nao e um save do jogo");
    need(rd32(raw, 4) == 2 && rd32(raw, 8) == 1 && rd32(raw, 0xC) == 3 && rd32(raw, 0x10) == 0x180 && rd32(raw, 0x14) == HDR, "tipo de save desconhecido");
    need(rd32(raw, 0x160) == headerSum(raw), "cabecalho do save danificado");
    Head h; h.time = rd64(raw, 0x20);
    h.slot = std::string(raw.c_str() + 0x128, strnlen(raw.c_str() + 0x128, 0x28));
    for (size_t i = 0x28; i + 1 < 0x128; i += 2) {
        uint32_t c = uint8_t(raw[i]) | uint32_t(uint8_t(raw[i+1])) << 8; if (!c) break;
        if (c < 0x80) h.title += char(c);
        else if (c < 0x800) { h.title += char(0xC0 | c >> 6); h.title += char(0x80 | (c & 63)); }
        else { h.title += char(0xE0 | c >> 12); h.title += char(0x80 | ((c >> 6) & 63)); h.title += char(0x80 | (c & 63)); }
    }
    return h;
}
inline Bytes decodeAsav(const Bytes& raw) {
    parseHead(raw);
    size_t end = rd32(raw, 0x168);
    need(end == raw.size() && end >= HDR + 16 + TAG && (end - HDR - TAG) % 16 == 0, "tamanho do save errado");
    need(saveTag(raw.substr(0, end - TAG)) == raw.substr(end - TAG), "assinatura do save nao confere");
    Bytes c = raw.substr(HDR, end - TAG - HDR); ctr(c);
    size_t p = uint8_t(c.back()); need(p >= 1 && p <= 16, "preenchimento invalido");
    for (size_t i = c.size() - p; i < c.size(); ++i) need(uint8_t(c[i]) == p, "preenchimento invalido");
    c.resize(c.size() - p);
    need(c.size() + HDR == rd32(raw, 0x18), "tamanho interno errado");
    size_t want = rd32(raw, 0x1C); need(want > HDR && want < HDR + (64u << 20), "tamanho interno errado");
    return lz4Decompress(c, want - HDR);
}
inline Bytes encodeAsav(const Bytes& jsav, const Bytes& tmpl) {
    Bytes c = lz4Compress(jsav), head = tmpl.substr(0, HDR);
    wr32(head, 0x18, uint32_t(HDR + c.size())); wr32(head, 0x1C, uint32_t(HDR + jsav.size()));
    size_t p = 16 - c.size() % 16; c.append(p, char(p)); ctr(c);
    wr32(head, 0x168, uint32_t(HDR + c.size() + TAG)); wr32(head, 0x160, headerSum(head));
    Bytes out = head + c; out += saveTag(out);
    need(decodeAsav(out) == jsav, "conferencia do save novo falhou");
    return out;
}
inline Bytes saveGameHeader(const Bytes& d) {
    Bytes b(0x128, 0);
    wr32(b, 0, 6); wr32(b, 4, uint32_t(d.size())); wr32(b, 8, joaatSigned(d.data(), d.size(), 0));
    memcpy(&b[0x10], &d[0x20], 8); memcpy(&b[0x18], &d[0x154], 4); memcpy(&b[0x1C], &d[0x18], 8); memcpy(&b[0x24], &d[0x28], 0x100);
    uint32_t x = 0; const size_t r[6][2] = {{0x10,0x18},{0x24,0x124},{0x18,0x1C},{0x1C,0x20},{0x20,0x24},{0x08,0x0C}};
    for (auto& q : r) x = joaatSigned(&b[q[0]], q[1] - q[0], x);
    wr32(b, 0xC, x); return b;
}

// ---------------------------------------------------------------- JSAV: secoes de JSON
struct Jsav {
    Bytes head, tail; std::vector<uint32_t> ent; std::vector<Bytes> sec, gap; size_t minLen = 0;
    explicit Jsav(const Bytes& b) {
        need(b.compare(0, 4, "JSAV") == 0, "conteudo do save desconhecido");
        size_t n = size_t(rd32(b, 8)) + rd32(b, 12); need(n && n < 4096, "save com secoes demais");
        for (size_t i = 0; i < n * 5; ++i) ent.push_back(rd32(b, 16 + 4*i));
        size_t at = ent[3]; head = b.substr(0, at);
        for (size_t i = 0; i < n; ++i) {
            size_t o = ent[i*5+3], s = ent[i*5+4]; need(o >= at && o + s <= b.size(), "secao fora do lugar");
            if (i) gap.push_back(b.substr(at, o - at));
            sec.push_back(b.substr(o, s)); at = o + s;
        }
        tail = b.substr(at, 4); minLen = b.size();
    }
    int find(uint32_t h) const { for (size_t i = 0; i < sec.size(); ++i) if (ent[i*5] == h) return int(i); return -1; }
    Bytes build() {
        Bytes o = head;
        for (size_t i = 0; i < sec.size(); ++i) {
            ent[i*5+3] = uint32_t(o.size()); ent[i*5+4] = uint32_t(sec[i].size()); o += sec[i]; if (i + 1 < sec.size()) o += gap[i];
        }
        o += tail; memcpy(&o[16], ent.data(), ent.size() * 4);
        o.append(2 + (16 - (o.size() + 2) % 16) % 16, 0);
        if (o.size() < minLen) o.resize(minLen, 0);
        return o;
    }
};

// ---------------------------------------------------------------- JSON lido no lugar (o texto do jogo fica igual)
struct Span { size_t a = 0, z = 0; };
inline size_t strEnd(const Bytes& t, size_t i) {
    for (++i; i < t.size(); ++i) { if (t[i] == '\\') ++i; else if (t[i] == '"') return i + 1; }
    throw Err("JSON cortado");
}
inline size_t valEnd(const Bytes& t, size_t i) {
    need(i < t.size(), "JSON cortado");
    if (t[i] == '"') return strEnd(t, i);
    if (t[i] == '{' || t[i] == '[') {
        int d = 0;
        while (i < t.size()) {
            char c = t[i];
            if (c == '"') { i = strEnd(t, i); continue; }
            if (c == '{' || c == '[') ++d; else if (c == '}' || c == ']') { if (!--d) return i + 1; }
            ++i;
        }
        throw Err("JSON cortado");
    }
    while (i < t.size() && t[i] != ',' && t[i] != '}' && t[i] != ']') ++i;
    return i;
}
using Members = std::vector<std::pair<std::string, Span>>;
inline Members members(const Bytes& t, size_t i) {
    Members o; need(i < t.size() && t[i] == '{', "JSON inesperado"); ++i;
    while (t.at(i) != '}') {
        need(t[i] == '"', "JSON inesperado"); size_t e = strEnd(t, i); std::string k = t.substr(i + 1, e - i - 2);
        need(t.at(e) == ':', "JSON inesperado"); size_t z = valEnd(t, e + 1); o.push_back({k, {e + 1, z}});
        i = z; if (t.at(i) == ',') ++i; else need(t[i] == '}', "JSON inesperado");
    }
    return o;
}
inline std::vector<Span> elements(const Bytes& t, size_t i) {
    std::vector<Span> o; need(i < t.size() && t[i] == '[', "JSON inesperado"); ++i;
    while (t.at(i) != ']') { size_t z = valEnd(t, i); o.push_back({i, z}); i = z; if (t.at(i) == ',') ++i; else need(t[i] == ']', "JSON inesperado"); }
    return o;
}
inline bool member(const Bytes& t, size_t i, const std::string& k, Span* s) { for (auto& m : members(t, i)) if (m.first == k) { *s = m.second; return true; } return false; }
inline Span walk(const Bytes& t, std::initializer_list<const char*> ks) { Span s{0, t.size()}; for (auto k : ks) need(member(t, s.a, k, &s), "parte do save nao encontrada"); return s; }

// uma coluna: {"$content":..,"$data":[..]} ou [..]
struct Col { std::string key; Span inner; std::vector<std::string> tok; bool has = true; };
inline Col readCol(const Bytes& t, const std::string& k, Span v) {
    Col c; c.key = k; Span d = v;
    if (t[v.a] == '{' && !member(t, v.a, "$data", &d)) { c.has = false; return c; }
    need(t[d.a] == '[', "coluna inesperada");
    c.inner = {d.a + 1, d.z - 1};
    for (auto& e : elements(t, d.a)) c.tok.push_back(t.substr(e.a, e.z - e.a));
    return c;
}
inline int64_t num(const std::string& s) {
    if (s == "true") return 1;
    if (s == "false") return 0;
    need(!s.empty() && (isdigit(uint8_t(s[0])) || (s[0] == '-' && s.size() > 1)), "numero inesperado");
    char* e = nullptr; int64_t v = s[0] == '-' ? strtoll(s.c_str(), &e, 10) : int64_t(strtoull(s.c_str(), &e, 10));
    need(e && !*e, "numero inesperado"); return v;
}
inline std::string join(const std::vector<std::string>& v) { std::string o; for (size_t i = 0; i < v.size(); ++i) { if (i) o += ','; o += v[i]; } return o; }

#define GD_CODE "$0x7a47cb05"
static const char* const kLists[5] = {"$0xfc8f2620", "$0x6ebbccb1", "$0xc500ddf4", "$0x9098d12e", "$0x1085013f"};
// colunas: 0 guid, 1 pai, 2 item, 3 encaixe, 4 quantidade, 5 equipado | veiculos: 6 apreendido, 7 vaga, 8 serie, 9/10 nome, 11 ficha,
// 12 bits, 13 dono, 14 propriedade, 15 conserto, 16 visual, 17 e do jogador, 18 radio
static const char* const kCols[19] = {"$0xb4bfeab1","$0xc5730137","$0xbe8e255c","$0x12ae4287","$0xe3fead7a","$0x63b44f39","$0x3ac987de","$0xc63eb2eb","$0x851442d9","$0xb3d46c50",
    "$0xa5a2cfed","$0xd65b1f97","$0x28ce0fff","$0xfb1eff6a","$0xb4ca9f4d","$0xa0481ea1","$0xcba9e511","$0x953769aa","$0x6a775761"};
constexpr uint32_t kSecInv = 0xd3f59a5e, kSecVeh = 0x7e56d644, kSecTrack = 0x39f9d084;

struct Row { int list, pos; int64_t guid, parent; uint32_t item, slot; };
struct Inv {
    std::vector<Col> list[5]; Col items, parents; std::vector<Row> rows;
    std::set<uint64_t> guids; std::set<uint32_t> serials, keys;  // de todos os inventarios
    std::map<uint32_t, int> refs;                                 // quantas vezes cada ficha e usada
};
inline Inv readInv(const Bytes& t) {
    Inv v; Span invs = walk(t, {GD_CODE, "$0xd3f59a5e", "$0x789bdd41"}); auto all = elements(t, invs.a); need(!all.empty(), "inventario vazio");
    for (size_t n = 0; n < all.size(); ++n) {
        if (t[all[n].a] != '{') continue;
        auto top = members(t, all[n].a);
        for (auto& m : top) {
            if (n == 0 && m.first == "$0x3e226822") need(uint32_t(num(t.substr(m.second.a, m.second.z - m.second.a))) == 0xc0000002u, "inventario de outro personagem");
            if (n == 0 && m.first == "$0xabb1e011") v.items = readCol(t, m.first, m.second);
            if (m.first == "$0xd558e4da") { Col p = readCol(t, m.first, m.second); for (auto& s : p.tok) v.guids.insert(uint64_t(num(s))); if (!n) v.parents = p; }
            for (int li = 0; li < 5; ++li) if (m.first == kLists[li]) {
                auto cs = members(t, m.second.a);
                for (size_t c = 0; c < cs.size(); ++c) {
                    bool g = cs[c].first == kCols[0], s = li == 1 && cs[c].first == kCols[8], k = li == 1 && cs[c].first == kCols[11];
                    if (n && !g && !s && !k) continue;
                    Col col = readCol(t, cs[c].first, cs[c].second);
                    for (auto& x : col.tok) {
                        if (g) v.guids.insert(uint64_t(num(x)));
                        if (s) v.serials.insert(uint32_t(num(x)));
                        if (k) { uint32_t q = uint32_t(num(x)); v.keys.insert(q); if (q) ++v.refs[q]; }
                    }
                    if (!n) v.list[li].push_back(std::move(col));
                }
            }
        }
    }
    need(v.list[0].size() == 6 && v.list[1].size() == 19 && !v.items.tok.empty() && !v.parents.tok.empty(), "formato do inventario mudou");
    for (int li = 0; li < 5; ++li) {
        auto& L = v.list[li]; need(L.size() >= 6, "formato do inventario mudou");
        for (size_t c = 0; c < L.size(); ++c) { if (c < 6 || li == 1) need(L[c].key == kCols[c], "formato do inventario mudou"); need(L[c].tok.size() == L[0].tok.size(), "colunas desiguais"); }
        for (size_t i = 0; i < L[0].tok.size(); ++i) {
            size_t p = size_t(num(L[1].tok[i])); need(p < v.parents.tok.size(), "inventario danificado");
            v.rows.push_back({li, int(i), num(L[0].tok[i]), num(v.parents.tok[p]), uint32_t(num(L[2].tok[i])), uint32_t(num(L[3].tok[i]))});
        }
    }
    need(v.rows.size() == v.items.tok.size(), "indice do inventario nao confere");
    std::set<int64_t> have, want;
    for (auto& r : v.rows) have.insert(int64_t(r.pos) << 4 | (r.list + 1));
    for (auto& s : v.items.tok) want.insert(num(s));
    need(have == want && have.size() == v.rows.size(), "indice do inventario nao confere");
    return v;
}

// ---------------------------------------------------------------- fichas dos veiculos
struct Rec { Span at; uint32_t id; Bytes raw; };
inline std::vector<Rec> readRecs(const Bytes& t, Span* arr) {
    std::vector<Rec> o; *arr = walk(t, {GD_CODE, "$0x7e56d644", "$0x74b31be3"});
    for (auto& e : elements(t, arr->a)) {
        Rec r; r.at = e; Span s; need(member(t, e.a, "$0x1b60404d", &s), "ficha sem numero"); r.id = uint32_t(num(t.substr(s.a, s.z - s.a)));
        need(member(t, e.a, "$0x08ccb621", &s), "ficha sem dados"); Col c = readCol(t, "", s); for (auto& x : c.tok) r.raw += char(num(x));
        o.push_back(std::move(r));
    }
    return o;
}
// posicao da placa numa ficha; -1 se nao der. garage: a placa e o unico bloco extra (carro estacionado)
inline long plateAt(const Bytes& r, bool* garage = nullptr) {
    if (r.size() < 54 || rd32(r,0) != r.size() || rd32(r,4) || rd32(r,8) != 10 || rd32(r,12) != 1) return -1;
    size_t p = 42 + 4 * size_t(uint8_t(r[38]) | uint8_t(r[39]) << 8); long at = -1; int n = 0;
    while (p + 12 <= r.size()) {
        uint32_t tag = rd32(r,p), len = rd32(r,p+4);
        if (tag == 0xFFFFFFFFu) { if (garage) *garage = n == 1; return p + 12 == r.size() ? at : -1; }
        if (tag < 1 || tag > 9 || len > r.size() || p + 12 + len > r.size()) return -1;
        if (tag == 7 && len == 8) at = long(p + 12);
        ++n; p += 12 + len;
    }
    return -1;
}
inline std::vector<uint32_t> words(const Bytes& r) {
    std::vector<uint32_t> o; if (r.size() < 54) return o;
    size_t n = size_t(uint8_t(r[38]) | uint8_t(r[39]) << 8); if (42 + 4*n > r.size()) return o;
    for (size_t i = 0; i < n; ++i) o.push_back(rd32(r, 42 + 4*i));
    return o;
}
inline Bytes dropWords(const Bytes& r, const std::set<uint32_t>& drop) {
    auto w = words(r); Bytes keep; uint32_t n = 0;
    for (uint32_t x : w) if (!drop.count(x)) { keep.append(reinterpret_cast<const char*>(&x), 4); ++n; }
    if (n == w.size()) return r;
    Bytes o = r.substr(0, 42) + keep + r.substr(42 + 4*w.size());
    wr32(o, 0, uint32_t(o.size())); wr32(o, 30, 4*n + 4); o[38] = char(n); o[39] = char(n >> 8);
    return o;
}

// ---------------------------------------------------------------- catalogo (catalogo.txt)
struct Child { uint32_t item, slot; bool eq, skip; };
struct Car { std::string id, label, model; int cat = 0; uint32_t hash = 0, item = 0, preset = 0; int flags = 0; std::vector<Child> kids; Bytes raw; };
enum { F_STOCK = 1, F_KEEPNUM0 = 2, F_KEEPPLATEWORDS = 4, F_CRASH = 8, F_UNUSUAL = 16 };
struct Catalog {
    std::vector<std::string> cats; std::vector<Car> cars; std::set<uint32_t> plateWords;
    std::map<uint32_t, std::pair<std::string, std::string>> models; std::map<uint32_t, std::string> garages;
    const Car* byId(const std::string& id) const { for (auto& c : cars) if (c.id == id) return &c; return nullptr; }
};
inline std::vector<std::string> split(const std::string& s, char c) {
    std::vector<std::string> o; size_t a = 0; for (;;) { size_t b = s.find(c, a); o.push_back(s.substr(a, b == std::string::npos ? b : b - a)); if (b == std::string::npos) return o; a = b + 1; }
}
inline uint32_t hx(const std::string& s) { return uint32_t(strtoul(s.c_str(), nullptr, 16)); }
inline Catalog loadCatalog(const Bytes& txt) {
    Catalog k; size_t a = 0;
    while (a < txt.size()) {
        size_t b = txt.find('\n', a); if (b == Bytes::npos) b = txt.size();
        std::string l = txt.substr(a, b - a); a = b + 1; if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.size() < 3 || l[1] != '|') continue;
        auto f = split(l, '|');
        if (l[0] == 'C') k.cats.push_back(f.at(2));
        else if (l[0] == 'W') { for (auto& w : split(f.at(1), ',')) k.plateWords.insert(hx(w)); }
        else if (l[0] == 'M') k.models[hx(f.at(1))] = {f.at(2), f.at(3)};
        else if (l[0] == 'G') k.garages[hx(f.at(1))] = f.at(2);
        else if (l[0] == 'V') {
            Car c; c.id = f.at(1); c.cat = atoi(f.at(2).c_str()); c.label = f.at(3); c.model = f.at(4); c.hash = hx(f.at(5)); c.item = hx(f.at(6)); c.preset = hx(f.at(7)); c.flags = atoi(f.at(8).c_str());
            if (!f.at(9).empty()) for (auto& q : split(f[9], ',')) { need(q.size() >= 19, "catalogo danificado"); c.kids.push_back({hx(q.substr(0,8)), hx(q.substr(9,8)), q[18] == '1', q.size() > 19}); }
            const std::string& h = f.at(10); for (size_t i = 0; i + 1 < h.size(); i += 2) c.raw += char(hx(h.substr(i, 2)));
            need(c.raw.size() > 54 && plateAt(c.raw) > 0, "catalogo danificado");
            k.cars.push_back(std::move(c));
        }
    }
    need(!k.cars.empty() && !k.cats.empty(), "catalogo vazio");
    return k;
}

// ---------------------------------------------------------------- a garagem do save
constexpr uint32_t kGarageSlot = 0x48c26615, kAmbient = 0xbbaa729f;
static const uint32_t kSpot[3] = {0x2255fa35, 0x1142580e, 0xa772847c};
struct Stored {
    int64_t guid = 0; uint32_t key = 0, model = 0, property = 0, preset = 0; int spot = -1; bool parked = false, out = false, hasPos = false, owned = true; uint32_t serial = 0; float x = 0, y = 0, z = 0;  // parked: numa vaga (pode trocar); out: a vaga e dele, mas ele esta na rua; owned: e do jogador (falso: roubado ou temporario, some do inventario ao sair da garagem)
    std::string name, modelName, where, plate; std::vector<uint32_t> parts;
};
inline std::string plateText(const Bytes& r) {
    long p = plateAt(r); if (p < 0) return "";
    std::string s; for (int i = 0; i < 8; ++i) { char c = r[size_t(p) + i]; if (!isalnum(uint8_t(c)) && c != ' ') return ""; s += c; }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s == "BOB  RU" || s == "BOB   RU" ? "" : s;  // e a placa vazia do jogo
}
// onde o jogo marcou cada carro que esta na rua (o ponto que aparece no mapa), pelo numero de serie
struct Spot3 { float x, y, z; };
inline std::map<uint32_t, Spot3> trackedPos(const Bytes& t) {
    std::map<uint32_t, Spot3> o; try {
        const Span l = walk(t, {"$0x24d043f2", "$0x39f9d084", "$0x45a134ec", "$0xe2508dec"}); if (t[l.a] != '[') return o;
        for (auto& e : elements(t, l.a)) { Span s, p, c[3]; if (t[e.a] != '{' || !member(t, e.a, "$0xfc9de891", &s) || !member(t, e.a, "$0x0c928991", &p) || !member(t, p.a, "$x", &c[0]) || !member(t, p.a, "$y", &c[1]) || !member(t, p.a, "$z", &c[2])) continue;
            float v[3]; for (int i = 0; i < 3; ++i) v[i] = strtof(t.substr(c[i].a, c[i].z - c[i].a).c_str(), nullptr); o[uint32_t(num(t.substr(s.a, s.z - s.a)))] = {v[0], v[1], v[2]}; }
    } catch (const std::exception&) {}
    return o;
}
inline std::vector<Stored> listStored(const Bytes& jsav, const Catalog& k) {
    Jsav j(jsav); int a = j.find(kSecInv), b = j.find(kSecVeh); need(a >= 0 && b >= 0, "save sem garagem");
    Inv v = readInv(j.sec[size_t(a)]); Span arr; auto recs = readRecs(j.sec[size_t(b)], &arr);
    std::map<int64_t, const Row*> by; for (auto& r : v.rows) by[r.guid] = &r;
    std::vector<Stored> o; auto& V = v.list[1]; const int tr = j.find(kSecTrack); const auto where3 = tr >= 0 ? trackedPos(j.sec[size_t(tr)]) : std::map<uint32_t, Spot3>();
    for (auto& r : v.rows) if (r.list == 1) {
        auto col = [&](int c) { return uint32_t(num(V[size_t(c)].tok[size_t(r.pos)])); };
        Stored s; s.guid = r.guid; s.key = col(11); s.preset = col(16); s.serial = col(8); s.owned = V[17].tok[size_t(r.pos)] == "true"; if (!s.key) continue;  // sem ficha: carro ainda nao entregue
        const Rec* rec = nullptr; for (auto& q : recs) if (q.id == s.key) rec = &q;
        if (!rec || rec->raw.size() < 54) continue;
        s.model = rd32(rec->raw, 20); s.parts = words(rec->raw); s.plate = plateText(rec->raw);
        auto m = k.models.find(s.model); s.name = m == k.models.end() ? "Modelo " + hex8(s.model) : m->second.second; s.modelName = m == k.models.end() ? "" : m->second.first;
        const Row* g = by.count(r.parent) ? by[r.parent] : nullptr;
        if (g && g->slot == kGarageSlot) {
            const Row* c = by.count(g->parent) ? by[g->parent] : nullptr; const Row* p = c && by.count(c->parent) ? by[c->parent] : nullptr;
            for (int i = 0; i < 3; ++i) if (r.slot == kSpot[i]) s.spot = i;
            if (p) { s.property = p->item; auto n = k.garages.find(p->item); s.where = n == k.garages.end() ? "Garagem" : n->second; if (c->slot == kAmbient) s.where = "Estacionado na rua"; }
            s.parked = p && s.spot >= 0 && col(14) == s.property; s.out = s.parked && (col(12) & 0x1C00);
        }
        if (s.where.empty()) s.where = col(6) ? "Apreendido" : "Fora da garagem";
        { auto w = where3.find(s.serial); if (w != where3.end()) { s.hasPos = true; s.x = w->second.x; s.y = w->second.y; s.z = w->second.z; } }
        o.push_back(std::move(s));
    }
    return o;
}

// ---------------------------------------------------------------- as garagens dele e onde fica a porta de cada uma (mapa do Save Garage)
struct Door { uint32_t id; float x, y, z, px, py, pz; const char* name; };  // x, y, z: a porta. px, py, pz: onde o carro para, no meio da rua ou do beco em frente (conferido no mapa de ruas e predios)
static const Door kDoors[] = {
    {0x72254fb4, 1655.f, 443.f, 4.f, 1653.3f, 454.5f, 1.9f, "Thompson Court"},
    {0x82398b06, 1951.f, 862.f, 5.f, 1957.f, 871.5f, 3.3f, "Shore Court"},
    {0x3ce76600, -5449.f, 3594.f, 68.f, -5457.f, 3601.5f, 67.f, "Mitchel Auto Center"},
    {0xd11302f8, -1407.f, -698.f, 4.f, -1401.f, -710.f, 2.2f, "7th Avenue"},
    {0x4035403b, -6836.f, 17.f, 9.f, -6825.f, 17.f, 8.7f, "Vela Rota Drive"},
    {0x846ae545, -1709.f, 2634.f, 14.f, -1690.5f, 2615.f, 13.1f, "Persistence Road"},
    {0x7223969a, -2681.f, 4033.f, 25.f, -2663.5f, 4033.f, 23.3f, "Wyatt Motors"},
    {0x1d2920c4, 1511.f, 2053.f, 6.f, 1519.f, 2045.f, 4.5f, "Bonita Court"},
    {0x25797657, 1825.f, 1021.f, 4.f, 1831.f, 1021.f, 3.f, "Atlantic Court"},
    {0x03a8c82a, -978.f, 1382.f, 5.f, -962.f, 1391.f, 2.1f, "Del Rio Boulevard"},
    {0x6a1e2fa5, -1411.f, -1281.f, 3.f, -1411.f, -1265.f, 2.2f, "Southside Storage"},
    {0x242f09fb, -1365.f, -378.f, 4.f, -1362.8f, -367.2f, 2.7f, "Diablo Roofing"},
    {0xa5e222d4, -671.f, 1386.f, 4.f, -677.7f, 1396.2f, 2.f, "Caledonia Boulevard"},
    {0x3a65e599, -3989.f, -3006.f, 5.f, -3975.5f, -3015.4f, 3.8f, "Paradise"},
    {0x6b73f22b, -6626.f, 3655.f, 5.f, -6617.f, 3636.5f, 4.5f, "Port Gellhorn Station"},
};
struct Place { const Door* door = nullptr; int spots = 0; std::vector<std::string> in; std::vector<uint32_t> outs; int free() const { return std::max(0, spots - int(in.size())); } };
inline std::vector<Place> listPlaces(const Bytes& jsav, const std::vector<Stored>& mine) {  // so garagens que ele tem e que tem porta conhecida
    Jsav j(jsav); const int a = j.find(kSecInv); need(a >= 0, "save sem garagem"); Inv v = readInv(j.sec[size_t(a)]);
    std::map<int64_t, const Row*> by; for (auto& r : v.rows) by[r.guid] = &r;
    std::vector<Place> o; constexpr uint32_t kSize[3] = {0xb614395b, 0x87d55cde, 0xfb904456};
    for (auto& r : v.rows) if (r.slot == kGarageSlot) {
        const Row* c = by.count(r.parent) ? by[r.parent] : nullptr; const Row* p = c && by.count(c->parent) ? by[c->parent] : nullptr; if (!p || c->slot == kAmbient) continue;
        Place q; for (auto& d : kDoors) if (d.id == p->item) q.door = &d;
        for (int i = 0; i < 3; ++i) if (r.item == kSize[i]) q.spots = i + 1;
        if (!q.door || !q.spots) continue;
        for (auto& s : mine) if (s.property == p->item && s.spot >= 0 && s.where != "Estacionado na rua") { if (s.out) q.outs.push_back(s.model); q.in.push_back(s.out ? s.name + " (na rua)" : s.name); }
        o.push_back(q);
    }
    return o;
}

// ---------------------------------------------------------------- a troca
struct Swap { int64_t guid; uint32_t key; std::string car, plate; };  // car vazio: so a placa; plate vazia: fica a de antes

// A escrita da placa: 8 posicoes, ate 3 de cada lado do emblema ("ABC  123"), ou 7 e 8 letras seguidas ("PARTYGRL"). Regras do Save Garage.
inline std::string plateShown(const std::string& t) { std::string o; for (char c : t) if (c != ' ' || (!o.empty() && o.back() != ' ')) o += c; while (!o.empty() && o.back() == ' ') o.pop_back(); return o; }  // para mostrar: sem os espacos do encaixe
inline std::string plateLayout(std::string t) {
    for (char& c : t) { if (c >= 'a' && c <= 'z') c = char(c - 32); need((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ', "a placa so aceita letras sem acento, numeros e espaco"); }
    if (t.size() == 8 && t[7] != ' ') { need(t.compare(0, 3, "BOB") || t.compare(6, 2, "RU"), "essa placa o jogo usa como vazia. Escolha outra"); return t; }  // 8 posicoes: exatamente como escrito
    while (!t.empty() && t[0] == ' ') t.erase(0, 1);
    while (!t.empty() && t.back() == ' ') t.pop_back();
    need(!t.empty(), "a placa esta vazia"); size_t sp = t.find(' '); std::string a = t, b;
    if (sp == std::string::npos) { need(t.size() <= 8, "a placa aceita ate 8 letras"); if (t.size() > 6) return std::string(8 - t.size(), ' ') + t; if (t.size() <= 3) return std::string(8 - t.size(), ' ') + t; a = t.substr(0, t.size() - 3); b = t.substr(t.size() - 3); }
    else { a = t.substr(0, sp); b = t.substr(t.find_first_not_of(' ', sp)); need(b.find(' ') == std::string::npos, "use so um espaco, no meio da placa"); need(a.size() <= 3 && b.size() <= 3, "com espaco, sao ate 3 letras de cada lado"); }
    a.resize(3, ' '); std::string o = a + "  " + std::string(3 - b.size(), ' ') + b; need(o != "BOB   RU", "essa placa o jogo usa como vazia. Escolha outra"); return o;
}

inline Bytes zeroed(const Bytes& t, Span s) {  // um registro vazio de rastreamento, como o jogo grava
    Bytes o = t.substr(s.a, s.z - s.a); auto ms = members(t, s.a);
    for (size_t i = ms.size(); i--;) {
        Span m = ms[i].second; std::string x = t.substr(m.a, m.z - m.a), n;
        if (x == "true" || x == "false") n = "false";
        else if (x[0] == '-' || isdigit(uint8_t(x[0]))) { need(x.find_first_not_of("-0123456789") == std::string::npos, "rastreamento inesperado"); n = "0"; }
        else { need(x.size() == 30 && x.compare(0, 12, "{\"$data\":\"0x") == 0, "rastreamento inesperado"); n = "{\"$data\":\"0x0000000000000000\"}"; }
        o.replace(m.a - s.a, m.z - m.a, n);
    }
    return o;
}
inline bool cleanTracking(Bytes& t, uint32_t serial) {
    Span w; try { w = walk(t, {"$0x24d043f2", "$0x39f9d084", "$0x45a134ec"}); } catch (const Err&) { return false; }
    std::vector<std::pair<Span, Bytes>> ed;
    for (auto& m : members(t, w.a)) {
        const std::string& k = m.first; bool pers = k == "$0x0e889caa", imp = k == "$0x464def97", one = k == "$0xdc7073fc", last = k == "$0x7babc747", world = k == "$0xe2508dec";
        if (!(pers || imp || one || last || world) || t[m.second.a] != '[') continue;
        auto els = elements(t, m.second.a); std::set<size_t> hit; std::map<size_t, Span> at;
        for (size_t i = 0; i < els.size(); ++i) { Span s; if (t[els[i].a] == '{' && member(t, els[i].a, "$0xfc9de891", &s)) { std::string x = t.substr(s.a, s.z - s.a); if (x.find_first_not_of("-0123456789") == std::string::npos && uint32_t(num(x)) == serial) { hit.insert(i); at[i] = s; } } }
        if (hit.empty()) continue;
        if (last) for (size_t i : hit) ed.push_back({at[i], "-1"});
        else if (one || (imp && hit.size() == els.size())) { need(els.size() == 1, "este veiculo esta em uso no jogo"); ed.push_back({els[0], zeroed(t, els[0])}); }
        else {
            need(hit.size() < els.size(), "este veiculo e o ultimo que voce usou. Dirija outro carro, salve e tente de novo");
            Bytes n; for (size_t i = 0; i < els.size(); ++i) if (!hit.count(i)) { if (!n.empty()) n += ','; n += t.substr(els[i].a, els[i].z - els[i].a); }
            ed.push_back({{m.second.a + 1, m.second.z - 1}, n});
        }
    }
    std::sort(ed.begin(), ed.end(), [](auto& x, auto& y) { return x.first.a > y.first.a; });
    for (auto& e : ed) t.replace(e.first.a, e.first.z - e.first.a, e.second);
    return !ed.empty();
}
inline void allInts(const Bytes& t, std::set<uint32_t>& o) {
    for (size_t i = 0; i < t.size();) {
        if (t[i] == '"') { i = strEnd(t, i); continue; }
        if (t[i] == '-' || isdigit(uint8_t(t[i]))) { size_t a = i; while (i < t.size() && (isdigit(uint8_t(t[i])) || strchr("-+.eE", t[i]))) ++i; std::string s = t.substr(a, i - a); if (s.find_first_of(".eE") == std::string::npos) o.insert(uint32_t(num(s))); continue; }
        ++i;
    }
}
inline uint32_t fresh(const std::string& seed, std::set<uint32_t>& taken) {
    for (int k = 0;; ++k) { uint32_t x = joaat(seed + ":" + std::to_string(k)); if (x && x != 0xFFFFFFFFu && taken.insert(x).second) return x; }
}

// ---------------------------------------------------------------- a tunagem que vai junto na troca (encaixes.txt)
// Cada peca de um carro ocupa um encaixe (o jogo poe duas em poucos deles: vao juntas). So vai o que o dono mudou: o que o carro antigo tinha de fabrica fica com ele,
// senao o carro novo perderia o que tem de proprio (a capota rigida do Comet S2, por exemplo).
struct Fit {
    std::vector<std::string> models; std::vector<std::vector<uint32_t>> groups{{}}; struct P { uint32_t slot, group; }; std::map<uint32_t, P> parts; std::set<uint32_t> common;  // common: encaixes de uso geral, com pecas que servem em varios modelos
    uint32_t slot(uint32_t w) const { auto f = parts.find(w); return f == parts.end() ? 0 : f->second.slot; }
    bool lists(uint32_t w, const std::string& model) const { auto f = parts.find(w); if (f != parts.end()) for (uint32_t m : groups[f->second.group]) if (models[m] == model) return true; return false; }
};
inline Fit loadFit(const Bytes& txt) {
    static const char* const bad = "arquivo de encaixes danificado"; Fit o; for (auto& l0 : split(txt, '\n')) {
        std::string l = l0; if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.size() < 3 || l[1] != '|') continue;
        if (l[0] == 'M') o.models = split(l.substr(2), ',');
        else if (l[0] == 'G') { o.groups.emplace_back(); for (auto& x : split(l.substr(2), ',')) { const uint32_t m = hx(x); need(m < o.models.size(), bad); o.groups.back().push_back(m); } }
        else if (l[0] == 'S') { auto f = split(l, '|'); need(f.size() == 4, bad); const uint32_t s = hx(f[1]); need(s, bad); if (f[2] == "1") o.common.insert(s); for (auto& x : split(f[3], ',')) { need(x.size() == 8 || (x.size() > 9 && x[8] == ':'), bad); const uint32_t w = hx(x.substr(0, 8)), g = x.size() > 9 ? hx(x.substr(9)) : 0; need(w && g < o.groups.size() && o.parts.insert({w, {s, g}}).second, bad); } }
    }
    need(!o.models.empty() && !o.parts.empty(), bad); return o;
}
inline Bytes setWords(const Bytes& r, const std::vector<uint32_t>& w) {
    const size_t was = words(r).size(); need(r.size() >= 54 && w.size() < 1000, "ficha nova invalida"); Bytes mid; for (uint32_t x : w) mid.append(reinterpret_cast<const char*>(&x), 4);
    Bytes o = r.substr(0, 42) + mid + r.substr(42 + 4*was); wr32(o, 0, uint32_t(o.size())); wr32(o, 30, uint32_t(4*w.size() + 4)); o[38] = char(w.size()); o[39] = char(w.size() >> 8); return o;
}
struct Carried { int in = 0, out = 0, left = 0; };  // pecas que foram, que sairam (o dono tinha tirado) e que nao servem no carro novo
inline Bytes carryTuning(const Bytes& fresh, const Bytes& old, uint32_t preset, const Catalog& k, const Car& car, const Fit& fit, Carried* n) {
    const uint32_t hash = rd32(old, 20); const Car *stock = nullptr, *plain = nullptr; for (auto& c : k.cars) if (c.hash == hash) { if (c.preset == preset) stock = &c; if (!c.preset) plain = &c; } if (!stock) stock = plain;
    std::set<uint32_t> skip; for (uint32_t w : k.plateWords) if (fit.slot(w)) skip.insert(fit.slot(w));  // a placa tem o proprio caminho, em putCar
    typedef std::set<uint32_t> Set; auto bySlot = [&](const std::vector<uint32_t>& v) { std::map<uint32_t, Set> o; for (uint32_t w : v) { const uint32_t s = fit.slot(w); if (s && !skip.count(s) && !k.plateWords.count(w)) o[s].insert(w); } return o; };
    const auto was = bySlot(stock ? words(stock->raw) : std::vector<uint32_t>()), now = bySlot(words(old)); const bool same = hash == car.hash;
    Set has; for (auto& c : k.cars) if (c.hash == car.hash) for (uint32_t w : words(c.raw)) has.insert(fit.slot(w));  // os encaixes que este modelo usa, em alguma versao
    auto fits = [&](uint32_t s, uint32_t w) { const auto& g = fit.groups[fit.parts.at(w).group]; return same || fit.lists(w, car.model) || (has.count(s) && fit.common.count(s) && (g.empty() || g.size() >= 5)); };
    std::map<uint32_t, Set> put; Set drop; Carried q;
    for (auto& p : now) { auto f = was.find(p.first); if (f != was.end() && f->second == p.second) continue; if (std::all_of(p.second.begin(), p.second.end(), [&](uint32_t w) { return fits(p.first, w); })) put[p.first] = p.second; else ++q.left; }
    if (same && stock) for (auto& p : was) if (!now.count(p.first)) drop.insert(p.first);
    std::vector<uint32_t> w; Set mine; for (uint32_t x : words(fresh)) { const uint32_t s = fit.slot(x); auto f = put.find(s); if (s && drop.count(s)) { ++q.out; continue; } if (s && f != put.end()) { if (f->second.count(x)) mine.insert(x); else continue; } w.push_back(x); }
    for (auto& p : put) { bool any = false; for (uint32_t x : p.second) if (!mine.count(x)) { w.push_back(x); any = true; } q.in += any; }
    if (n) *n = q; return q.in || q.out ? setWords(fresh, w) : fresh;
}

// O carro que entra na vaga: do catalogo (swapCar) ou o original guardado (restoreCar). A troca em si e uma so (putCar).
struct Part { int parent = -1; int num = 0; std::vector<std::string> col; };  // parent: -1 = o carro, ou o indice de outra peca (sempre anterior). num: ordem na numeracao. col: colunas 2 em diante, como no save
struct Entry { uint32_t hash = 0; Bytes raw; std::vector<std::string> col; std::vector<Part> parts; int flags = 0; bool original = false; };  // col: colunas 2 a 18 do veiculo (a vaga, a serie, a ficha e a garagem sao preenchidas na troca)
// Tudo o que e preciso para devolver um carro que saiu numa troca
struct Original { int64_t guid = 0; uint32_t key = 0, hash = 0, item = 0, preset = 0; std::string label, modelName, plate; Bytes raw; std::vector<std::string> col; std::vector<Part> parts; };

// um veiculo guardado, com tudo que esta debaixo dele. Lanca Err se nao der para mexer nele
struct Target { Jsav j; size_t si = 0, sv = 0; int st = -1; Inv v; Row old{}; int spot = -1; uint32_t prop = 0, serial = 0; std::vector<Row> under; std::vector<int> underPar; std::vector<Rec> recs; Span arr; int rec = -1; explicit Target(const Bytes& b) : j(b) {} };
inline Target openCar(const Bytes& jsav, int64_t guid, uint32_t key) {
    Target g(jsav); const int si = g.j.find(kSecInv), sv = g.j.find(kSecVeh); g.st = g.j.find(kSecTrack); need(si >= 0 && sv >= 0, "save sem garagem"); g.si = size_t(si); g.sv = size_t(sv);
    g.v = readInv(g.j.sec[g.si]); auto& v = g.v;
    std::map<int64_t, const Row*> by; std::map<int64_t, std::vector<const Row*>> kids;
    for (auto& r : v.rows) { need(!by.count(r.guid), "inventario danificado"); by[r.guid] = &r; kids[r.parent].push_back(&r); }
    need(by.count(guid) && by[guid]->list == 1, "este veiculo nao esta mais no save");
    const Row old = g.old = *by[guid]; auto col = [&](int c) { return uint32_t(num(v.list[1][size_t(c)].tok[size_t(old.pos)])); };
    need(col(11) == key && key, "este veiculo mudou no save");
    for (int i = 0; i < 3; ++i) if (old.slot == kSpot[i]) g.spot = i;
    need(g.spot >= 0 && by.count(old.parent) && by[old.parent]->slot == kGarageSlot, "o veiculo precisa estar guardado numa garagem");
    const int64_t box = by[old.parent]->parent; need(by.count(box) && by.count(by[box]->parent), "garagem inesperada");
    g.prop = by[by[box]->parent]->item; g.serial = col(8); need(v.refs[key] == 1, "a ficha deste veiculo e usada por outro");
    std::set<int64_t> seen{guid};
    for (int at = -1; at < int(g.under.size()); ++at) for (auto* r : kids[at < 0 ? guid : g.under[size_t(at)].guid]) if (seen.insert(r->guid).second) { need(r->list == 0, "este veiculo tem algo que nao sei mover"); g.under.push_back(*r); g.underPar.push_back(at); }
    g.recs = readRecs(g.j.sec[g.sv], &g.arr); for (size_t i = 0; i < g.recs.size(); ++i) if (g.recs[i].id == key) { need(g.rec < 0, "ficha repetida"); g.rec = int(i); }
    need(g.rec >= 0, "veiculo sem ficha"); return g;
}
inline std::map<int64_t, std::string> rowTexts(const Inv& v) {  // cada linha inteira do inventario, com o dono pelo numero dele: para conferir que nada mais mudou
    std::map<int64_t, std::string> o; for (auto& r : v.rows) { std::string s = std::to_string(r.list) + ":" + std::to_string(r.parent); for (size_t c = 2; c < v.list[r.list].size(); ++c) s += "," + v.list[r.list][c].tok[size_t(r.pos)]; o[r.guid] = s; } return o;
}
inline Bytes putCar(const Bytes& jsav, const Catalog& k, const Swap& sw, const Entry& car, int64_t* newGuid, uint32_t* newKey) {
    Target tg = openCar(jsav, sw.guid, sw.key); Jsav& j = tg.j; Inv& v = tg.v; const int st = tg.st, spot = tg.spot, gone = tg.rec; const Row old = tg.old; const uint32_t prop = tg.prop, serialOld = tg.serial; auto& V = v.list[1]; Bytes& t = j.sec[tg.si];
    const auto rowsBefore = rowTexts(v);
    // 1. tirar o veiculo antigo e tudo que esta debaixo dele
    std::set<int> drop[5]; std::set<int64_t> seen{sw.guid}; drop[1].insert(old.pos); for (auto& r : tg.under) { seen.insert(r.guid); drop[r.list].insert(r.pos); }
    std::set<int64_t> keepPar; for (auto& r : v.rows) if (!drop[r.list].count(r.pos)) keepPar.insert(r.parent);
    std::vector<std::string> par, items; std::map<int64_t, int> idx; std::vector<int> newIdx(v.parents.tok.size(), -1);
    for (size_t i = 0; i < v.parents.tok.size(); ++i) { int64_t g = num(v.parents.tok[i]); if (keepPar.count(g)) { newIdx[i] = int(par.size()); idx[g] = int(par.size()); par.push_back(v.parents.tok[i]); } }
    for (auto& s : v.items.tok) { int64_t x = num(s); int li = int(x & 15) - 1, p = int(x >> 4); if (drop[li].count(p)) continue; int np = p - int(std::distance(drop[li].begin(), drop[li].lower_bound(p))); items.push_back(std::to_string(int64_t(np) << 4 | (li + 1))); }
    for (int li = 0; li < 5; ++li) for (size_t c = 0; c < v.list[li].size(); ++c) {
        auto& tk = v.list[li][c].tok; std::vector<std::string> n;
        for (size_t i = 0; i < tk.size(); ++i) if (!drop[li].count(int(i))) n.push_back(c == 1 ? std::to_string(newIdx[size_t(num(tk[i]))]) : tk[i]);
        tk.swap(n);
    }
    // 2. as fichas: tirar a antiga, montar a nova
    Bytes& vt = j.sec[tg.sv]; auto& recs = tg.recs; Bytes plate; { long p = plateAt(recs[size_t(gone)].raw); if (p > 0) plate = recs[size_t(gone)].raw.substr(size_t(p), 8); }
#ifdef GD_TEST_NOPLATE
    plate.clear();
#endif
    uint32_t footer = 2; std::set<uint32_t> keyTaken, nums; std::string recText;
    for (size_t i = 0; i < recs.size(); ++i) if (int(i) != gone) {
        auto& r = recs[i]; keyTaken.insert(r.id); if (r.raw.size() >= 26) nums.insert(uint8_t(r.raw[24]) | uint8_t(r.raw[25]) << 8);
        if (plateAt(r.raw) > 0) footer = rd32(r.raw, r.raw.size() - 8);
        if (!recText.empty()) { recText += ","; }
        recText += vt.substr(r.at.a, r.at.z - r.at.a);
    }
    // 3. rastreamento
    if (st >= 0) { if (serialOld) cleanTracking(j.sec[size_t(st)], serialOld); allInts(j.sec[size_t(st)], keyTaken); }
    std::set<uint32_t> serials = v.serials, keys = v.keys; serials.erase(serialOld); keys.erase(sw.key);
    for (auto& x : V[8].tok) serials.insert(uint32_t(num(x)));
    keyTaken.insert(keys.begin(), keys.end()); std::set<uint32_t> serTaken = serials; if (st >= 0) allInts(j.sec[size_t(st)], serTaken);
    // 4. as linhas novas. Os numeros do carro que saiu continuam ocupados: assim um carro novo nunca repete o numero de um antigo
    int64_t store = 0; int nStore = 0; for (auto& r : v.rows) if (r.list == 0 && r.item == 0xbad2e902u) { store = r.guid; ++nStore; } need(nStore == 1, "save sem lista de propriedades");
    const uint64_t hi = uint64_t(store) >> 32; size_t n = 1; for (auto& p : car.parts) n = std::max(n, size_t(p.num) + 1); uint64_t low = 0;
    for (uint64_t g : v.guids) if (g >> 32 == hi) low = std::max<uint64_t>(low, g & 0xFFFFFFFFull);
    low += 1000; need(low + n < 0xFFFFFFFFull, "sem numeros livres no inventario");
    auto gid = [&](int i) { return int64_t(hi << 32 | (low + uint64_t(i))); };
    char seed[64]; snprintf(seed, sizeof seed, "sgarage/serial/%08x/%llu", car.hash, (unsigned long long)low); const uint32_t serial = fresh(seed, serTaken);
    snprintf(seed, sizeof seed, "sgarage/record/%08x/%llu", car.hash, (unsigned long long)low); const uint32_t key = fresh(seed, keyTaken);
    auto s32 = [](uint32_t x) { return std::to_string(int32_t(x)); };
    auto parent = [&](int64_t g) { auto f = idx.find(g); if (f != idx.end()) return f->second; int i = int(par.size()); idx[g] = i; par.push_back(std::to_string(g)); return i; };
    std::map<int64_t, std::string> rowsNew;
    auto put = [&](int li, int64_t g, int64_t dad, const std::vector<std::string>& vals) { auto& L = v.list[li]; need(vals.size() + 2 == L.size(), "ficha nova invalida"); items.push_back(std::to_string(int64_t(L[0].tok.size()) << 4 | (li + 1))); L[0].tok.push_back(std::to_string(g)); L[1].tok.push_back(std::to_string(parent(dad))); std::string s = std::to_string(li) + ":" + std::to_string(dad); for (size_t c = 2; c < L.size(); ++c) { L[c].tok.push_back(vals[c - 2]); s += "," + vals[c - 2]; } rowsNew[g] = s; };
    std::vector<std::string> own = car.col; need(own.size() == 17, "ficha nova invalida"); own[1] = std::to_string(kSpot[spot]); own[5] = s32(kSpot[spot]); own[6] = s32(serial); own[9] = s32(key); own[12] = s32(prop);
    put(1, gid(0), old.parent, own);
    for (size_t i = 0; i < car.parts.size(); ++i) { auto& c = car.parts[i]; need(c.parent < int(i) && c.num > 0, "ficha nova invalida"); put(0, gid(c.num), c.parent < 0 ? gid(0) : gid(car.parts[size_t(c.parent)].num), c.col); }
    need(items.size() < 5400 && V[0].tok.size() <= 40, "inventario cheio");
    // 5. escrever: de tras para frente, para as posicoes continuarem valendo
    std::vector<std::pair<Span, std::string>> ed;
    for (auto& L : v.list) for (auto& c : L) if (c.has) ed.push_back({c.inner, join(c.tok)});
    ed.push_back({v.items.inner, join(items)}); ed.push_back({v.parents.inner, join(par)});
    std::sort(ed.begin(), ed.end(), [](auto& x, auto& y) { return x.first.a > y.first.a; });
    for (auto& e : ed) t.replace(e.first.a, e.first.z - e.first.a, e.second);
    // 6. a ficha nova. A do original volta byte por byte: so muda o numero, se outro carro ja estiver com ele, e a placa, se pedirem outra
    Bytes raw = car.raw; if (car.flags & F_STOCK) wr32(raw, raw.size() - 8, footer);
    const uint32_t mine = uint8_t(raw[24]) | uint8_t(raw[25]) << 8;
    if (car.original ? mine && nums.count(mine) : !(car.flags & F_KEEPNUM0)) { uint32_t q = ((key >> 16) ^ key) & 0xFFFF; if (!q) q = 1; for (int i = 1; nums.count(q) || !q; ++i) { snprintf(seed, sizeof seed, "sgarage/number/%08x/%d", key, i); q = joaat(seed) & 0xFFFF; } raw[24] = char(q); raw[25] = char(q >> 8); }
    if (car.original) plate.clear();
    if (!sw.plate.empty()) plate = plateLayout(sw.plate);
    if (plate.size() == 8) { const long p = plateAt(raw); need(p > 0, "nao sei mexer na placa deste veiculo"); memcpy(&raw[size_t(p)], plate.data(), 8); if (!(car.flags & F_KEEPPLATEWORDS)) raw = dropWords(raw, k.plateWords); }
    need(plateAt(raw) > 0 || (car.original && plate.empty()), "ficha nova invalida");
    std::string data; for (size_t i = 0; i < raw.size(); ++i) { if (i) data += ','; data += std::to_string(int(uint8_t(raw[i]))); }
    if (!recText.empty()) recText += ',';
    recText += "{\"$0x1b60404d\":" + std::to_string(key) + ",\"$0x68c27e33\":1,\"$0x5405a4f4\":" + std::to_string(crc32(raw)) + ",\"$0x08ccb621\":{\"$content\":\"char_array\",\"$data\":[" + data + "]}}";
    vt.replace(tg.arr.a + 1, tg.arr.z - tg.arr.a - 2, recText);
    // 7. conferir lendo de novo: o carro novo esta la, com tudo dele, e todo o resto continua igual
    Bytes out = j.build(); auto before = listStored(jsav, k), after = listStored(out, k); need(after.size() == before.size(), "conferencia falhou");
    bool ok = false; for (auto& a : after) if (a.key == key) ok = a.guid == gid(0) && a.model == rd32(car.raw, 20) && a.property == prop && a.spot == spot && a.parts == words(raw) && a.plate == plateText(raw);
    need(ok, "conferencia falhou");
    for (auto& b : before) if (b.guid != sw.guid) { bool f = false; for (auto& a : after) f = f || (a.guid == b.guid && a.key == b.key && a.model == b.model && a.parts == b.parts && a.plate == b.plate && a.property == b.property && a.spot == b.spot); need(f, "conferencia falhou: outro carro mudou"); }
    { Jsav c(out); auto rows = rowTexts(readInv(c.sec[tg.si])); need(rows.size() == rowsBefore.size() - seen.size() + rowsNew.size(), "conferencia falhou");
      for (auto& r : rowsBefore) if (!seen.count(r.first)) { auto f = rows.find(r.first); need(f != rows.end() && f->second == r.second, "conferencia falhou: outro carro mudou"); }
      for (auto& r : rowsNew) { auto f = rows.find(r.first); need(f != rows.end() && f->second == r.second, "conferencia falhou"); }
      Span s; auto r2 = readRecs(c.sec[tg.sv], &s); need(r2.size() == recs.size(), "conferencia falhou"); size_t q = 0; for (size_t i = 0; i < recs.size(); ++i) if (int(i) != gone) { need(r2[q].id == recs[i].id && r2[q].raw == recs[i].raw, "conferencia falhou: outro carro mudou"); ++q; } need(r2[q].id == key && r2[q].raw == raw, "conferencia falhou"); }
    if (newGuid) *newGuid = gid(0);
    if (newKey) *newKey = key;
    return out;
}
// fit: leva junto a tunagem do carro que sai
inline Bytes swapCar(const Bytes& jsav, const Catalog& k, const Swap& sw, int64_t* newGuid = nullptr, uint32_t* newKey = nullptr, const Fit* fit = nullptr, Carried* n = nullptr) {
    const Car* car = k.byId(sw.car); need(car, "carro novo nao existe no catalogo"); Entry e; e.hash = car->hash; e.raw = car->raw; e.flags = car->flags;
    e.col = {std::to_string(car->item), "", "1", "false", "0", "", "", "0", "0", "", "32", "0", "", "0", std::to_string(int32_t(car->preset)), "true", "0"};
    if (fit) { const Target g = openCar(jsav, sw.guid, sw.key); const Bytes& old = g.recs[size_t(g.rec)].raw; need(old.size() >= 54, "veiculo sem ficha"); e.raw = carryTuning(car->raw, old, uint32_t(num(g.v.list[1][16].tok[size_t(g.old.pos)])), k, *car, *fit, n); }
    for (size_t i = 0; i < car->kids.size(); ++i) { auto& c = car->kids[i]; if (!c.skip) e.parts.push_back({-1, int(i) + 1, {std::to_string(c.item), std::to_string(c.slot), "1", c.eq ? "true" : "false"}}); }
    return putCar(jsav, k, sw, e, newGuid, newKey);
}

// ---------------------------------------------------------------- guardar o carro que sai e devolver depois
inline Original takeOriginal(const Bytes& jsav, const Catalog& k, int64_t guid, uint32_t key) {
    Target g = openCar(jsav, guid, key); Original o; o.guid = guid; o.key = key; o.raw = g.recs[size_t(g.rec)].raw; need(o.raw.size() >= 54, "veiculo sem ficha");
    o.hash = rd32(o.raw, 20); o.plate = plateText(o.raw); auto m = k.models.find(o.hash); o.label = m == k.models.end() ? "Modelo " + hex8(o.hash) : m->second.second; if (m != k.models.end()) o.modelName = m->second.first;
    for (size_t c = 2; c < g.v.list[1].size(); ++c) o.col.push_back(g.v.list[1][c].tok[size_t(g.old.pos)]);
    o.item = uint32_t(num(o.col[0])); o.preset = uint32_t(num(o.col[14]));
    for (size_t i = 0; i < g.under.size(); ++i) { Part p; p.parent = g.underPar[i]; p.num = int(i) + 1; for (size_t c = 2; c < g.v.list[0].size(); ++c) p.col.push_back(g.v.list[0][c].tok[size_t(g.under[i].pos)]); o.parts.push_back(std::move(p)); }
    return o;
}
inline Bytes restoreCar(const Bytes& jsav, const Catalog& k, const Swap& sw, const Original& o, int64_t* newGuid, uint32_t* newKey) {
    { Jsav j(jsav); const int a = j.find(kSecInv); need(a >= 0, "save sem garagem"); need(!readInv(j.sec[size_t(a)]).guids.count(uint64_t(o.guid)), "o carro original ainda existe neste save, entao nao ha o que restaurar"); }
    need(o.raw.size() >= 54 && o.col.size() == 17, "o carro original guardado esta danificado");
    Entry e; e.hash = o.hash; e.raw = o.raw; e.col = o.col; e.parts = o.parts; e.original = true;
    // ele volta estacionado: sai o que era de carro na rua ou apreendido
    const int64_t bits = num(e.col[10]); e.col[3] = "false"; e.col[4] = "0"; if (bits & 0x1C00) { e.col[10] = std::to_string(bits & ~int64_t(0x1C00)); e.col[11] = "0"; e.col[13] = "0"; }
    return putCar(jsav, k, sw, e, newGuid, newKey);
}
// texto: uma linha por dado, "letra|valor"; a ultima e a soma (crc32) de tudo que vem antes
inline std::string escField(const std::string& s) { std::string o; for (char c : s) if (c == '\\') o += "\\\\"; else if (c == '|') o += "\\p"; else if (c == '\n') o += "\\n"; else if (c != '\r') o += c; return o; }
inline std::string unescField(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); ++i) if (s[i] == '\\' && i + 1 < s.size()) { const char c = s[++i]; o += c == 'p' ? '|' : c == 'n' ? '\n' : c; } else o += s[i]; return o; }
inline std::string packOriginal(const Original& o) {
    std::string s = "GDORIGINAL|1\n", h; auto line = [&](char c, const std::string& v) { s += c; s += '|'; s += v; s += '\n'; };
    line('G', std::to_string(o.guid)); line('K', hex8(o.key)); line('H', hex8(o.hash)); line('I', hex8(o.item)); line('E', hex8(o.preset)); line('L', escField(o.label)); line('M', escField(o.modelName)); line('T', escField(o.plate)); line('C', join(o.col));
    for (auto& p : o.parts) line('P', std::to_string(p.parent) + "|" + join(p.col));
    for (char c : o.raw) { char b[4]; snprintf(b, sizeof b, "%02x", uint8_t(c)); h += b; } line('R', h);
    return s + "S|" + hex8(crc32(s)) + "\n";
}
inline Original unpackOriginal(const std::string& t0) {
    static const char* const bad = "o carro original guardado esta danificado"; std::string t; for (char c : t0) if (c != '\r') t += c;
    const size_t z = t.rfind("\nS|"); need(t.compare(0, 13, "GDORIGINAL|1\n") == 0 && z != std::string::npos && t.size() == z + 12 && t.back() == '\n' && t.substr(z + 3, 8) == hex8(crc32(t.substr(0, z + 1))), bad);
    auto tokens = [&](const std::string& s, size_t n) { auto v = split(s, ','); need(v.size() == n, bad); for (auto& x : v) need(x == "true" || x == "false" || (!x.empty() && x.find_first_not_of("-+.eE0123456789") == std::string::npos && x.find_first_of("0123456789") != std::string::npos), bad); return v; };
    Original o; const std::string body = t.substr(0, z); for (auto& l : split(body, '\n')) {
        if (l.size() < 2 || l[1] != '|') continue;
        const std::string v = l.substr(2);
        switch (l[0]) {
            case 'G': o.guid = strtoll(v.c_str(), nullptr, 10); break; case 'K': o.key = hx(v); break; case 'H': o.hash = hx(v); break; case 'I': o.item = hx(v); break; case 'E': o.preset = hx(v); break;
            case 'L': o.label = unescField(v); break; case 'M': o.modelName = unescField(v); break; case 'T': o.plate = unescField(v); break; case 'C': o.col = tokens(v, 17); break;
            case 'P': { const size_t b = v.find('|'); need(b != std::string::npos, bad); Part p; p.parent = atoi(v.c_str()); p.num = int(o.parts.size()) + 1; p.col = tokens(v.substr(b + 1), 4); need(p.parent >= -1 && p.parent < int(o.parts.size()), bad); o.parts.push_back(std::move(p)); break; }
            case 'R': need(v.size() % 2 == 0 && v.find_first_not_of("0123456789abcdef") == std::string::npos, bad); o.raw.clear(); for (size_t i = 0; i < v.size(); i += 2) o.raw += char(hx(v.substr(i, 2))); break;
        }
    }
    need(o.guid && o.key && o.col.size() == 17 && o.raw.size() >= 54 && rd32(o.raw, 20) == o.hash && plateText(o.raw) == o.plate, bad); return o;
}

// ---------------------------------------------------------------- so a placa, num carro guardado
inline Bytes setPlate(const Bytes& jsav, const Catalog& k, const Swap& sw) {
    const std::string want = plateLayout(sw.plate); Jsav j(jsav); int sv = j.find(kSecVeh), si = j.find(kSecInv); need(sv >= 0 && si >= 0, "save sem garagem");
    auto before = listStored(jsav, k); const Stored* me = nullptr; for (auto& s : before) if (s.guid == sw.guid && s.key == sw.key) me = &s;
    need(me, "este veiculo nao esta mais no save"); need(me->parked, "o veiculo precisa estar guardado numa garagem"); need(readInv(j.sec[size_t(si)]).refs[sw.key] == 1, "a ficha deste veiculo e usada por outro");
    Bytes& t = j.sec[size_t(sv)]; Span arr; auto recs = readRecs(t, &arr); int at = -1; for (size_t i = 0; i < recs.size(); ++i) if (recs[i].id == sw.key) { need(at < 0, "ficha repetida"); at = int(i); } need(at >= 0, "veiculo sem ficha");
    Bytes raw = recs[size_t(at)].raw; const long p = plateAt(raw); need(p > 0, "nao sei mexer na placa deste veiculo"); memcpy(&raw[size_t(p)], want.data(), 8); raw = dropWords(raw, k.plateWords); need(plateAt(raw) > 0, "ficha nova invalida");
    std::string data; for (size_t i = 0; i < raw.size(); ++i) { if (i) data += ','; data += std::to_string(int(uint8_t(raw[i]))); }
    Span b, c; const size_t e = recs[size_t(at)].at.a; need(member(t, e, "$0x08ccb621", &b) && member(t, e, "$0x5405a4f4", &c), "ficha sem dados"); Col col = readCol(t, "", b); const bool neg = t[c.a] == '-'; const uint32_t crc = crc32(raw);
    std::pair<Span, std::string> ed[2] = {{col.inner, data}, {c, neg ? std::to_string(int32_t(crc)) : std::to_string(crc)}}; if (ed[0].first.a < ed[1].first.a) std::swap(ed[0], ed[1]); for (auto& x : ed) t.replace(x.first.a, x.first.z - x.first.a, x.second);
    Bytes out = j.build(); auto after = listStored(out, k); need(after.size() == before.size(), "conferencia falhou"); auto r2 = readRecs(Jsav(out).sec[size_t(sv)], &arr); need(r2.size() == recs.size(), "conferencia falhou");
    for (size_t i = 0; i < recs.size(); ++i) need(r2[i].id == recs[i].id && (int(i) == at ? r2[i].raw == raw : r2[i].raw == recs[i].raw), "conferencia falhou");
    return out;
}
}  // namespace gd
