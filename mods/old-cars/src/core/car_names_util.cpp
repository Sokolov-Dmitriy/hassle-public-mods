// ─────────────────────────────────────────────────────────────────
//  car_names_util.cpp — см. core/car_names_util.hpp (без WinAPI, собирается в тестах)
// ─────────────────────────────────────────────────────────────────
#include "core/car_names_util.hpp"
#include "core/car_names_data.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

namespace CarNames {
namespace detail {

static std::string Trim(const std::string& s)
{
    size_t a = 0;
    while (a < s.size() && (unsigned char)s[a] <= 0x20) ++a;
    size_t b = s.size();
    while (b > a && (unsigned char)s[b - 1] <= 0x20) --b;
    return s.substr(a, b - a);
}

static void AppendUtf8Cp(std::string& out, uint32_t cp)
{
    if (cp < 0x80u) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800u) {
        out += static_cast<char>(0xC0u | (cp >> 6));
        out += static_cast<char>(0x80u | (cp & 0x3Fu));
    } else if (cp < 0x10000u) {
        out += static_cast<char>(0xE0u | (cp >> 12));
        out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
        out += static_cast<char>(0x80u | (cp & 0x3Fu));
    } else if (cp <= 0x10FFFFu) {
        out += static_cast<char>(0xF0u | (cp >> 18));
        out += static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
        out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
        out += static_cast<char>(0x80u | (cp & 0x3Fu));
    }
}

static bool Hex4(const std::string& s, size_t i, uint32_t& out)
{
    if (i + 4 > s.size()) return false;
    uint32_t v = 0;
    for (int k = 0; k < 4; ++k) {
        const char c = s[i + k];
        uint32_t d = 0;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
        else return false;
        v = (v << 4) | d;
    }
    out = v;
    return true;
}

static std::string UnquoteJs(const std::string& in)
{
    if (in.size() < 2) return in;
    const char q = in.front();
    if ((q != '\'' && q != '"') || in.back() != q) return in;
    std::string out;
    out.reserve(in.size());
    for (size_t i = 1; i + 1 < in.size(); ++i) {
        const char c = in[i];
        if (c != '\\') {
            out += c;
            continue;
        }
        if (i + 1 >= in.size() - 1) break;
        const char n = in[++i];
        switch (n) {
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case '\\': out += '\\'; break;
            case '\'': out += '\''; break;
            case '"': out += '"'; break;
            case 'u': {
                uint32_t cp = 0;
                if (Hex4(in, i + 1, cp)) {
                    i += 4;
                    if (cp >= 0xD800u && cp <= 0xDBFFu && i + 6 < in.size() && in[i + 1] == '\\' && in[i + 2] == 'u') {
                        uint32_t lo = 0;
                        if (Hex4(in, i + 3, lo) && lo >= 0xDC00u && lo <= 0xDFFFu) {
                            i += 6;
                            cp = 0x10000u + (((cp - 0xD800u) << 10) | (lo - 0xDC00u));
                        }
                    }
                    AppendUtf8Cp(out, cp);
                }
                break;
            }
            case 'x': {
                if (i + 2 < in.size() - 1) {
                    char hx[3] = { in[i + 1], in[i + 2], 0 };
                    char* end = nullptr;
                    const unsigned long b = std::strtoul(hx, &end, 16);
                    if (end == hx + 2) {
                        out += static_cast<char>(b);
                        i += 2;
                        break;
                    }
                }
                out += n;
                break;
            }
            default: out += n; break;
        }
    }
    return out;
}

static std::string JsString(const std::string& utf8)
{
    std::string out = "\"";
    out.reserve(utf8.size() + 8);
    size_t i = 0;
    while (i < utf8.size()) {
        const unsigned char c = static_cast<unsigned char>(utf8[i]);
        if (c == '\\') { out += "\\\\"; ++i; }
        else if (c == '"') { out += "\\\""; ++i; }
        else if (c == '\n') { out += "\\n"; ++i; }
        else if (c == '\r') { out += "\\r"; ++i; }
        else if (c == '\t') { out += "\\t"; ++i; }
        else if (c < 0x20) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)c);
            out += buf;
            ++i;
        } else if (c < 0x80) {
            out += static_cast<char>(c);
            ++i;
        } else {
            uint32_t cp = 0;
            size_t len = 1;
            if ((c & 0xE0) == 0xC0 && i + 1 < utf8.size()) {
                cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu);
                len = 2;
            } else if ((c & 0xF0) == 0xE0 && i + 2 < utf8.size()) {
                cp = ((c & 0x0Fu) << 12) | ((static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu) << 6) |
                     (static_cast<unsigned char>(utf8[i + 2]) & 0x3Fu);
                len = 3;
            } else if ((c & 0xF8) == 0xF0 && i + 3 < utf8.size()) {
                cp = ((c & 0x07u) << 18) | ((static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu) << 12) |
                     ((static_cast<unsigned char>(utf8[i + 2]) & 0x3Fu) << 6) |
                     (static_cast<unsigned char>(utf8[i + 3]) & 0x3Fu);
                len = 4;
            } else {
                cp = c;
            }
            char buf[16];
            if (cp <= 0xFFFFu) {
                std::snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)cp);
                out += buf;
            } else {
                cp -= 0x10000u;
                std::snprintf(buf, sizeof(buf), "\\u%04x\\u%04x",
                              (unsigned)(0xD800u + (cp >> 10)), (unsigned)(0xDC00u + (cp & 0x3FFu)));
                out += buf;
            }
            i += len;
        }
    }
    out += '"';
    return out;
}

} // namespace detail

// Псевдонимы, которые целиком не меняем: ATV — ещё и обычное название квадроцикла в интерфейсе
static bool NoWhole(const std::string& alias) { return alias == "ATV" || alias == "Atv"; }

// Как пишет игра (brandNames.js: замена без учёта регистра, регистр — как у исходного слова):
// «StrabenWagen» бывает «Strabenwagen» и «STRABENWAGEN», «Beta Juliet» — «Beta juliet».
static std::vector<std::string> Variants(const std::string& a)
{
    std::string cap = a, up = a;
    for (char& c : cap) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    if (!cap.empty() && cap[0] >= 'a' && cap[0] <= 'z') cap[0] = char(cap[0] - 'a' + 'A');
    for (char& c : up) if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    std::vector<std::string> v{ a };
    if (cap != a) v.push_back(cap);
    if (up != a && up != cap) v.push_back(up);
    return v;
}

Rules BuildRules(const BrandRow* brands, size_t nb, const ModelRow* models, size_t nm,
                 const IdRow* ids, size_t ni)
{
    std::map<std::string, std::set<std::string>> reals;   // псевдоним → все марки за ним
    for (size_t i = 0; i < nb; ++i)
        for (const auto& v : Variants(brands[i].alias)) reals[v].insert(brands[i].real);
    for (size_t i = 0; i < nm; ++i)
        for (const auto& v : Variants(models[i].alias)) reals[v].insert(models[i].real);

    Rules r;
    for (const auto& a : reals)
        if (a.second.size() == 1 && !a.first.empty() && !NoWhole(a.first))
            r.whole.push_back({ a.first, *a.second.begin() });
    for (const auto& a : reals)
        if (a.second.size() > 1 && !a.first.empty())
            r.ambig.push_back({ a.first, std::vector<std::string>(a.second.begin(), a.second.end()) });
    std::stable_sort(r.ambig.begin(), r.ambig.end(), [](const std::pair<std::string, std::vector<std::string>>& a,
                                                        const std::pair<std::string, std::vector<std::string>>& b) {
        return a.first.size() > b.first.size();
    });
    for (size_t i = 0; i < ni; ++i) r.ids[ids[i].id] = ids[i].real;
    r.aliases = r.whole;
    std::stable_sort(r.aliases.begin(), r.aliases.end(), [](const std::pair<std::string, std::string>& a,
                                                            const std::pair<std::string, std::string>& b) {
        return a.first.size() > b.first.size();
    });

    std::map<std::string, std::set<std::string>> ph;      // фраза → замены
    for (size_t i = 0; i < nm; ++i) {
        const ModelRow& m = models[i];
        if (!m.alias[0] || !m.model[0]) continue;
        for (const auto& v : Variants(m.alias))
            ph[v + " " + m.model].insert(std::string(m.real) + " " + m.model);
    }
    for (const auto& p : ph)
        if (p.second.size() == 1) r.phrases.push_back({ p.first, *p.second.begin() });
    std::stable_sort(r.phrases.begin(), r.phrases.end(), [](const std::pair<std::string, std::string>& a,
                                                            const std::pair<std::string, std::string>& b) {
        return a.first.size() > b.first.size();
    });
    return r;
}

const Rules& DefaultRules()
{
    static const Rules r = BuildRules(kBrands, sizeof(kBrands) / sizeof(kBrands[0]),
                                      kModels, sizeof(kModels) / sizeof(kModels[0]),
                                      kIds, sizeof(kIds) / sizeof(kIds[0]));
    return r;
}

// ── Замена (зеркало conv() в JS) ─────────────────────────────────

// Буква слова — как класс WC в JS: [0-9A-Za-z_À-ɏЀ-ӿ]
static bool IsWordCp(unsigned cp)
{
    return (cp >= '0' && cp <= '9') || (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || cp == '_'
        || (cp >= 0xC0 && cp <= 0x24F) || (cp >= 0x400 && cp <= 0x4FF);
}

static unsigned CpAt(const std::string& s, size_t i)
{
    const unsigned char c = (unsigned char)s[i];
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) return ((c & 0x1F) << 6) | (s[i + 1] & 0x3F);
    if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) return ((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F);
    if ((c & 0xF8) == 0xF0 && i + 3 < s.size())
        return ((c & 0x07) << 18) | ((s[i + 1] & 0x3F) << 12) | ((s[i + 2] & 0x3F) << 6) | (s[i + 3] & 0x3F);
    return 0xFFFD;
}

static size_t CpLen(const std::string& s, size_t i)
{
    const unsigned char c = (unsigned char)s[i];
    size_t n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
    return std::min(n, s.size() - i);
}

// Символ перед позицией i (начало символа UTF-8) — буква слова?
static bool WordBefore(const std::string& s, size_t i)
{
    if (i == 0) return false;
    size_t j = i - 1;
    while (j > 0 && ((unsigned char)s[j] & 0xC0) == 0x80) --j;
    return IsWordCp(CpAt(s, j));
}

static bool WordAt(const std::string& s, size_t i)
{
    return i < s.size() && IsWordCp(CpAt(s, i));
}

static bool IsLatin(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
static bool IsAlnumAscii(char c) { return IsLatin(c) || (c >= '0' && c <= '9'); }

// Псевдоним с позиции i длины len — марка перед моделью: дальше пробелы и латинская буква
// или цифра; перед ним (через пробелы) не латинская буква — как в JS (A.ok)
static bool AliasOk(const std::string& s, size_t i, size_t len)
{
    size_t j = i + len;
    if (j >= s.size() || s[j] != ' ') return false;
    while (j < s.size() && s[j] == ' ') ++j;
    if (j >= s.size()) return false;
    const unsigned cp = CpAt(s, j);   // модель: латиница, цифра или заглавная кириллица («АЗЛК-408»)
    if (!(cp < 0x80 && IsAlnumAscii((char)cp)) && !(cp >= 0x410 && cp <= 0x42F) && cp != 0x401) return false;
    size_t k = i;
    while (k > 0 && s[k - 1] == ' ') --k;
    return !(k > 0 && IsLatin(s[k - 1]));
}

// Пробелы по краям — как TR в JS: пробел, \t, \r, \n, неразрывный пробел (U+00A0)
static size_t SpaceLen(const std::string& s, size_t i)
{
    if (i >= s.size()) return 0;
    const char c = s[i];
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') return 1;
    if ((unsigned char)c == 0xC2 && i + 1 < s.size() && (unsigned char)s[i + 1] == 0xA0) return 2;
    return 0;
}

static size_t SpaceLenBack(const std::string& s, size_t end)
{
    if (end == 0) return 0;
    const char c = s[end - 1];
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') return 1;
    if (end >= 2 && (unsigned char)c == 0xA0 && (unsigned char)s[end - 2] == 0xC2) return 2;
    return 0;
}

static std::string TrimSp(const std::string& s)
{
    size_t a = 0, b = s.size(), n;
    while ((n = SpaceLen(s, a)) != 0) a += n;
    while (b > a && (n = SpaceLenBack(s, b)) != 0) b -= n;
    return s.substr(a, b - a);
}

// Второй проход — псевдонимы нескольких марок (зеркало p2() в JS): «TAZ Hooligan (17420)» →
// марка по id (и фраза запоминается в learned), «TAZ Hooligan» — по выученной фразе.
static std::string Ambig(const Rules& r, const std::string& s, Learned* learned)
{
    bool any = false;
    for (const auto& a : r.ambig) if (s.find(a.first) != std::string::npos) { any = true; break; }
    if (!any) return s;
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        bool done = false;
        if (!WordBefore(s, i)) {
            for (const auto& a : r.ambig) {
                const size_t len = a.first.size();
                if (s.compare(i, len, a.first) != 0 || i + len >= s.size() || s[i + len] != ' ') continue;
                std::string real;
                const size_t j = i + len + 1;
                size_t k = j;
                // название модели — до «(» без «<», переводов строк, «;,|{}[])», не длиннее 48 символов
                size_t cnt = 0;
                while (k < s.size() && cnt <= 48 && (s[k] == '\0' || !strchr("(<\n);,|{}[]", s[k]))) {
                    k += CpLen(s, k);
                    ++cnt;
                }
                if (k < s.size() && cnt <= 48 && s[k] == '(') {
                    size_t d = k + 1;
                    while (d < s.size() && s[d] >= '0' && s[d] <= '9') ++d;
                    if (d > k + 1 && d - k - 1 <= 6 && d < s.size() && s[d] == ')') {
                        const auto it = r.ids.find(atoi(s.substr(k + 1, d - k - 1).c_str()));
                        if (it != r.ids.end()
                            && std::find(a.second.begin(), a.second.end(), it->second) != a.second.end()) {
                            real = it->second;
                            const std::string model = TrimSp(s.substr(j, k - j));
                            if (learned && !model.empty()) (*learned)[a.first + " " + model] = real;
                        }
                    }
                }
                if (real.empty() && learned) {
                    size_t best = 0;
                    const std::string pre = a.first + " ";
                    for (const auto& L : *learned)
                        if (L.first.size() > best && L.first.compare(0, pre.size(), pre) == 0
                            && s.compare(i, L.first.size(), L.first) == 0 && !WordAt(s, i + L.first.size())) {
                            best = L.first.size();
                            real = L.second;
                        }
                }
                if (!real.empty()) { out += real; i += len; done = true; }
                break;
            }
        }
        if (!done) {
            const size_t l = CpLen(s, i);
            out.append(s, i, l);
            i += l;
        }
    }
    return out;
}

static std::string Convert1(const Rules& r, const std::string& s);

std::string Convert(const Rules& r, const std::string& s, Learned* learned)
{
    return Ambig(r, Convert1(r, s), learned);
}

static std::string Convert1(const Rules& r, const std::string& s)
{
    // 1) текст целиком — псевдоним одной марки
    size_t a = 0, b = s.size(), n;
    while ((n = SpaceLen(s, a)) != 0) a += n;
    while (b > a && (n = SpaceLenBack(s, b)) != 0) b -= n;
    if (b > a) {
        const std::string t = s.substr(a, b - a);
        for (const auto& w : r.whole)
            if (w.first == t) return s.substr(0, a) + w.second + s.substr(b);
    }
    // 2) фразы «псевдоним модель» из таблицы, затем псевдоним одной марки перед моделью —
    //    целыми словами, слева направо, длинные первыми
    std::string out;
    out.reserve(s.size() + 16);
    size_t i = 0;
    while (i < s.size()) {
        if (!WordBefore(s, i)) {
            const std::pair<std::string, std::string>* hit = nullptr;
            for (const auto& p : r.phrases) {
                const size_t len = p.first.size();
                if (s.compare(i, len, p.first) == 0 && !WordAt(s, i + len)) { hit = &p; break; }
            }
            if (!hit) {
                for (const auto& alias : r.aliases) {
                    const size_t len = alias.first.size();
                    if (s.compare(i, len, alias.first) == 0 && !WordAt(s, i + len)) {
                        if (AliasOk(s, i, len)) hit = &alias;
                        break;   // как в JS: совпавший псевдоним поглощён, даже если не подошёл
                    }
                }
                if (hit) {
                    out += hit->second;
                    i += hit->first.size();
                    continue;
                }
                // не подошёл — копируем как есть до конца псевдонима (JS продолжает после него)
                for (const auto& alias : r.aliases) {
                    const size_t len = alias.first.size();
                    if (s.compare(i, len, alias.first) == 0 && !WordAt(s, i + len)) {
                        out.append(s, i, len);
                        i += len;
                        hit = &alias;
                        break;
                    }
                }
                if (hit) continue;
            } else {
                out += hit->second;
                i += hit->first.size();
                continue;
            }
        }
        const size_t l = CpLen(s, i);
        out.append(s, i, l);
        i += l;
    }
    return out;
}

bool LearnCarsShop(const std::string& s, Learned& out)
{
    nlohmann::json list;
    const size_t pos = s.find("openInterface('CarsShop'");
    const size_t add = s.find("interface('CarsShop').addCars(");
    if (pos != std::string::npos) {
        // window.openInterface('CarsShop', '[1, [[...], ...], 0]')
        const size_t q = s.find('\'', pos + 24);
        const size_t e = s.rfind("')");
        if (q == std::string::npos || e == std::string::npos || e <= q) return false;
        const nlohmann::json j = nlohmann::json::parse(detail::UnquoteJs(s.substr(q, e + 1 - q)), nullptr, false);
        if (j.is_discarded() || !j.is_array() || j.size() < 2 || !j[1].is_array()) return false;
        list = j[1];
    } else if (add != std::string::npos) {
        // interface('CarsShop').addCars([[...], ...])
        const size_t b = add + 30;
        const size_t e = s.rfind(')');
        if (e == std::string::npos || e <= b) return false;
        std::string arg = detail::Trim(s.substr(b, e - b));
        if (!arg.empty() && (arg[0] == '\'' || arg[0] == '"')) arg = detail::UnquoteJs(arg);
        list = nlohmann::json::parse(arg, nullptr, false);
        if (list.is_discarded() || !list.is_array()) return false;
    } else {
        return false;
    }
    const size_t nb = sizeof(kBrandIdx) / sizeof(kBrandIdx[0]);
    for (const auto& it : list) {
        if (!it.is_array() || it.size() < 11 || !it[10].is_number_integer()) continue;
        const long long b = it[10].get<long long>();
        if (b < 0 || (size_t)b >= nb) continue;
        const std::string alias = kBrandIdx[b].alias, real = kBrandIdx[b].real;
        if (alias == "None" || alias == real) continue;
        std::string name = it[1].is_string() ? it[1].get<std::string>() : it[1].is_number() ? it[1].dump() : "";
        name = TrimSp(name);
        if (!name.empty()) out[alias + " " + name] = real;
    }
    return true;
}

std::string BuildInitDataScript(const Rules& r, bool namesOn, bool logosOn)
{
    std::string js = "window.__wsOldCars&&window.__wsOldCars.initData({namesOn:";
    js += namesOn ? "1" : "0";
    js += ",logosOn:";
    js += logosOn ? "1" : "0";
    js += ",P:[";
    for (size_t i = 0; i < r.phrases.size(); ++i) {
        if (i) js += ",";
        js += "[" + detail::JsString(r.phrases[i].first) + "," + detail::JsString(r.phrases[i].second) + "]";
    }
    js += "],W:{";
    for (size_t i = 0; i < r.whole.size(); ++i) {
        if (i) js += ",";
        js += detail::JsString("#" + r.whole[i].first) + ":" + detail::JsString(r.whole[i].second);
    }
    js += "},AL:[";
    for (size_t i = 0; i < r.aliases.size(); ++i) {
        if (i) js += ",";
        js += "[" + detail::JsString(r.aliases[i].first) + "," + detail::JsString(r.aliases[i].second) + "]";
    }
    js += "],AM:[";
    for (size_t i = 0; i < r.ambig.size(); ++i) {
        if (i) js += ",";
        js += "[" + detail::JsString(r.ambig[i].first) + ",[";
        for (size_t k = 0; k < r.ambig[i].second.size(); ++k)
            js += (k ? "," : "") + detail::JsString(r.ambig[i].second[k]);
        js += "]]";
    }
    js += "],ID:{";
    bool first = true;
    for (const auto& kv : r.ids) {
        if (!first) js += ",";
        first = false;
        js += "\"#" + std::to_string(kv.first) + "\":" + detail::JsString(kv.second);
    }
    js += "}});";
    return js;
}

std::vector<std::string> BuildAddLearnedScripts(const Learned& learned, size_t maxScriptBytes)
{
    std::vector<std::string> out;
    if (learned.empty()) return out;
    static const char* kPrefix = "window.__wsOldCars&&window.__wsOldCars.addL({";
    static const char* kSuffix = "});";
    const size_t minLimit = std::strlen(kPrefix) + std::strlen(kSuffix) + 32;
    const size_t limit = maxScriptBytes > minLimit ? maxScriptBytes : minLimit;

    std::string cur = kPrefix;
    bool first = true;
    for (const auto& kv : learned) {
        const std::string entry = detail::JsString(kv.first) + ":" + detail::JsString(kv.second);
        const size_t added = (first ? 0u : 1u) + entry.size();
        if (!first && cur.size() + added + std::strlen(kSuffix) > limit) {
            cur += kSuffix;
            out.push_back(std::move(cur));
            cur = kPrefix;
            first = true;
        }
        if (!first) cur += ",";
        cur += entry;
        first = false;
    }
    if (!first) {
        cur += kSuffix;
        out.push_back(std::move(cur));
    }
    return out;
}

std::string SetNamesScript(bool on)
{
    return on ? "window.__wsOldCars&&window.__wsOldCars.setNames(1);" : "window.__wsOldCars&&window.__wsOldCars.setNames(0);";
}

std::string SetLogosScript(bool on)
{
    return on ? "window.__wsOldCars&&window.__wsOldCars.setLogos(1);" : "window.__wsOldCars&&window.__wsOldCars.setLogos(0);";
}

std::string DestroyScript()
{
    return "window.__wsOldCars&&window.__wsOldCars.destroy();";
}

} // namespace CarNames
