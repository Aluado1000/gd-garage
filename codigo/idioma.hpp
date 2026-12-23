// GD Garage - os textos em todos os idiomas do jogo. Sem Windows: os testes usam este arquivo direto. GPL-3.0.
// A chave e o proprio texto em portugues do codigo: T("Carro consertado"). Com pedacos que mudam: T("{0} chegou", nome).
// GD Garage\idiomas\<codigo>.txt, em UTF-8: uma linha por texto, chave <TAB> traducao; # comeca comentario; \n vira quebra de linha.
// Sem traducao, usa o ingles; sem o ingles, o portugues do codigo. N_("texto") so marca um texto que passa por T depois.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>
#define N_(s) s
namespace idioma {
struct Lingua { const char* codigo; const char* nome; const char* jogo; };  // jogo: o que GET_CURRENT_LANGUAGE devolve e o joaat de um destes, separados por espaco
static const Lingua kLinguas[] = {
    {"pt", "Portugu\u00EAs (Brasil)", "pt pt-br"}, {"en", "English", "en en-us en-gb"}, {"es", "Espa\u00F1ol (Espa\u00F1a)", "es es-es"}, {"es-mx", "Espa\u00F1ol (M\u00E9xico)", "es-mx mx"},
    {"fr", "Fran\u00E7ais", "fr fr-fr"}, {"de", "Deutsch", "de de-de"}, {"it", "Italiano", "it it-it"}, {"pl", "Polski", "pl pl-pl"}, {"ru", "\u0420\u0443\u0441\u0441\u043A\u0438\u0439", "ru ru-ru"},
    {"ja", "\u65E5\u672C\u8A9E", "ja ja-jp jp"}, {"ko", "\uD55C\uAD6D\uC5B4", "ko ko-kr kr"}, {"zh-hans", "\u7B80\u4F53\u4E2D\u6587", "zh-hans zh-cn zh-chs zh-sg zh chs cn"}, {"zh-hant", "\u7E41\u9AD4\u4E2D\u6587", "zh-hant zh-tw zh-cht zh-hk cht tw"}};
constexpr int kTotal = int(sizeof kLinguas / sizeof kLinguas[0]);
inline int porCodigo(const std::string& c) { for (int i = 0; i < kTotal; ++i) if (c == kLinguas[i].codigo) return i; return -1; }
inline uint32_t hash(const std::string& s) { uint32_t h = 0; for (char ch : s) { uint8_t c = uint8_t(ch); if (c >= 'A' && c <= 'Z') c += 32; h += c; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; h += h << 15; return h; }
inline int doJogo(uint32_t h) { for (int i = 0; i < kTotal; ++i) { std::string s = kLinguas[i].jogo; for (size_t a = 0; a <= s.size();) { size_t b = s.find(' ', a); if (b == std::string::npos) b = s.size(); if (hash(s.substr(a, b - a)) == h) return i; a = b + 1; } } return -1; }
using Textos = std::map<std::string, std::string>;
inline Textos ler(const std::string& t) {
    Textos o; auto solta = [](const std::string& s) { std::string r; for (size_t i = 0; i < s.size(); ++i) if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { r += '\n'; ++i; } else r += s[i]; return r; };
    for (size_t a = t.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3; a < t.size();) { size_t b = t.find('\n', a); if (b == std::string::npos) b = t.size(); std::string l = t.substr(a, b - a); a = b + 1; if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.empty() || l[0] == '#') continue; const size_t k = l.find('\t'); if (k != std::string::npos && k + 1 < l.size()) o[solta(l.substr(0, k))] = solta(l.substr(k + 1)); }
    return o;
}
inline Textos& atual() { static Textos t; return t; }
inline Textos& reserva() { static Textos t; return t; }  // ingles
inline std::string junta(std::string s, const std::vector<std::string>& v) {
    std::string o; for (size_t i = 0; i < s.size(); ++i) if (s[i] == '{' && i + 2 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '9' && s[i + 2] == '}') { const size_t k = size_t(s[i + 1] - '0'); if (k < v.size()) o += v[k]; i += 2; } else o += s[i];
    return o;
}
inline std::string texto(const std::string& pt) { auto f = atual().find(pt); if (f != atual().end()) return f->second; f = reserva().find(pt); return f != reserva().end() ? f->second : pt; }
inline std::string paraTexto(const std::string& s) { return s; }
inline std::string paraTexto(const char* s) { return s; }
template <class N> std::string paraTexto(N n) { return std::to_string(n); }
}  // namespace idioma
namespace idioma {
// a ultima frase traduzida e como ela era em portugues: o log fica sempre na mesma lingua
struct Ultima { std::string dita, pt; };
inline Ultima& ultima() { static thread_local Ultima u; return u; }
inline std::string original(const std::string& s) { return !s.empty() && s == ultima().dita ? ultima().pt : s; }
}  // namespace idioma
template <class... A> std::string T(const std::string& pt, A&&... a) {
    const std::vector<std::string> v{idioma::paraTexto(std::forward<A>(a))...}; std::string s = idioma::junta(idioma::texto(pt), v); if (!idioma::reserva().empty()) idioma::ultima() = {s, idioma::junta(pt, v)}; return s;
}
