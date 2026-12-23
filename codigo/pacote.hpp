// Fotos que ja vem com o mod: fotos-padrao-N.pak -> GD Garage\fotos\*.jpg. So cria a que falta: a foto de quem joga nunca e trocada.
// Formato: "GDFOTOS1" e, para cada foto, 1 byte (tamanho do nome), nome, 4 bytes (tamanho), jpg.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "gdcore.hpp"
#include "saves.hpp"
namespace gd {
inline bool photoName(const std::string& n) {  // so nomes nossos: letra + hexadecimal + .jpg (nada de pastas)
    if (n.size() < 6 || n.size() > 40 || n.compare(n.size() - 4, 4, ".jpg") || !strchr("mps", n[0])) return false;
    for (size_t i = 1; i + 4 < n.size(); ++i) if (!strchr("0123456789abcdef", n[i])) return false; return true;
}
inline std::vector<std::wstring> listFiles(const std::wstring& mask) {
    std::vector<std::wstring> o; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW(mask.c_str(), &f); if (h == INVALID_HANDLE_VALUE) return o;
    do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) o.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); std::sort(o.begin(), o.end()); return o;
}
class Unpacker {  // aos poucos, no laco do mod, para nao travar o jogo
    std::vector<std::wstring> packs; std::string buf; size_t at = 0; std::wstring dir; public: int made = 0;
    void start(const std::wstring& d) { dir = d; packs = listFiles(d + L"fotos-padrao-*.pak"); std::reverse(packs.begin(), packs.end()); }
    bool step(int n) {  // true enquanto houver trabalho
        while (n > 0) {
            if (buf.empty()) { if (packs.empty()) return false; try { buf = readFile(dir + packs.back()); } catch (const std::exception&) {} packs.pop_back(); at = 8; if (buf.compare(0, 8, "GDFOTOS1")) buf.clear(); return true; }
            if (at >= buf.size()) { buf.clear(); continue; }
            const size_t k = uint8_t(buf[at]); if (at + 1 + k + 4 > buf.size()) { buf.clear(); continue; }
            const std::string name = buf.substr(at + 1, k); uint32_t sz; memcpy(&sz, buf.data() + at + 1 + k, 4); const size_t p = at + 5 + k; if (sz > buf.size() - p) { buf.clear(); continue; } at = p + sz; if (!photoName(name)) continue;
            const std::wstring f = dir + L"fotos\\" + wide(name); if (GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES) continue;
            try { writeFile(f, buf.substr(p, sz)); ++made; } catch (const std::exception&) {} --n;
        }
        return true;
    }
};
inline int packPhotos(const std::wstring& dir, size_t limit = 3400000) {  // junta as fotos de agora em pacotes
    int n = 0, part = 0; std::string b; auto flush = [&] { if (b.size() > 8) writeFile(dir + L"exportar-" + std::to_wstring(++part) + L".pak", b); b = "GDFOTOS1"; }; flush();
    for (auto& w : listFiles(dir + L"fotos\\*.jpg")) { const std::string name = utf8(w); if (!photoName(name)) continue; const std::string d = readFile(dir + L"fotos\\" + w); if (b.size() + d.size() + name.size() + 5 > limit) flush(); const uint32_t s = uint32_t(d.size()); b += char(name.size()); b += name; b.append(reinterpret_cast<const char*>(&s), 4); b += d; ++n; }
    flush(); return n;
}
}
