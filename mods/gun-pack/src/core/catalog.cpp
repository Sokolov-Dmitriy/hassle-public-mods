#include "core/catalog.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_set>

namespace wsguns {
namespace {

bool EndsWith(std::string_view sv, std::string_view suffix)
{
    return sv.size() >= suffix.size() &&
           sv.compare(sv.size() - suffix.size(), suffix.size(), suffix) == 0;
}

uint32_t ReadBeU32(const uint8_t* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

bool ParseAtlasMetaObj(const nlohmann::json& j, AtlasMeta& out)
{
    if (!j.is_object()) return false;
    if (!j.contains("file") || !j["file"].is_string()) return false;
    const std::string file = j["file"].get<std::string>();
    if (!IsSafeAssetRelPath(file) || !EndsWith(file, ".png")) return false;

    out.file = file;
    out.cols = j.value("cols", 0);
    out.rows = j.value("rows", 0);
    out.cellW = j.value("cell_w", 0);
    out.cellH = j.value("cell_h", 0);
    out.width = j.value("width", 0);
    out.height = j.value("height", 0);
    out.sha256 = j.value("sha256", std::string());
    return out.cols > 0 && out.rows > 0 && out.cellW > 0 && out.cellH > 0 &&
           out.width > 0 && out.height > 0;
}

template <typename KeyPred>
std::map<std::string, std::string> ParseKvMap(std::string_view text, KeyPred keyPred)
{
    std::map<std::string, std::string> out;
    size_t pos = 0u;
    while (pos < text.size()) {
        const size_t comma = text.find(',', pos);
        const std::string_view item = (comma == std::string_view::npos)
                                          ? text.substr(pos)
                                          : text.substr(pos, comma - pos);
        const size_t colon = item.find(':');
        if (colon != std::string_view::npos) {
            const std::string_view k = item.substr(0u, colon);
            const std::string_view v = item.substr(colon + 1u);
            if (keyPred(k) && IsValidCrosshairId(v)) {
                out[std::string(k)] = std::string(v);
            }
        }
        if (comma == std::string_view::npos) break;
        pos = comma + 1u;
    }
    return out;
}

template <typename KeyPred>
std::string SerializeKvMap(const std::map<std::string, std::string>& m, KeyPred keyPred)
{
    std::string out;
    for (const auto& kv : m) {
        if (!keyPred(kv.first) || !IsValidCrosshairId(kv.second)) continue;
        if (!out.empty()) out.push_back(',');
        out += kv.first;
        out.push_back(':');
        out += kv.second;
    }
    return out;
}

} // namespace

bool IsWeaponSlotId(std::string_view slot)
{
    for (const auto& def : kWeaponSlots) {
        if (slot == def.id) return true;
    }
    return false;
}

bool IsKnownSlotId(std::string_view slot)
{
    return slot == "sniper" || IsWeaponSlotId(slot);
}

bool IsSkinWeaponName(std::string_view name)
{
    for (const auto& def : kSkinWeapons) {
        if (name == def.id) return true;
    }
    return false;
}

bool IsValidCrosshairId(std::string_view id)
{
    if (id.empty() || id.size() > 16u) return false;
    for (unsigned char ch : id) {
        const bool ok = (ch >= '0' && ch <= '9') ||
                        (ch >= 'a' && ch <= 'z') ||
                        (ch >= 'A' && ch <= 'Z') ||
                        ch == '_' || ch == '-';
        if (!ok) return false;
    }
    return true;
}

bool IsSafeAssetRelPath(std::string_view rel)
{
    if (rel.empty() || rel.size() > 128u) return false;
    if (rel.front() == '/' || rel.back() == '/') return false;
    if (rel.find("..") != std::string_view::npos) return false;
    if (rel.find("//") != std::string_view::npos) return false;
    for (unsigned char ch : rel) {
        const bool ok = (ch >= '0' && ch <= '9') ||
                        (ch >= 'a' && ch <= 'z') ||
                        (ch >= 'A' && ch <= 'Z') ||
                        ch == '_' || ch == '-' || ch == '.' || ch == '/';
        if (!ok) return false;
    }
    return EndsWith(rel, ".png") || EndsWith(rel, ".json");
}

std::string BuildAssetUrl(std::string_view rel)
{
    if (!IsSafeAssetRelPath(rel)) return {};
    std::string url(kAssetsBaseUrl);
    url.append(rel);
    return url;
}

bool IsValidPngBytes(const void* data, size_t len, uint32_t maxDim, size_t maxBytes)
{
    if (!data || len < 24u || len > maxBytes) return false;
    const auto* p = static_cast<const uint8_t*>(data);
    static constexpr uint8_t kSig[8] = {0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au};
    if (std::memcmp(p, kSig, sizeof(kSig)) != 0) return false;
    const uint32_t ihdrLen = ReadBeU32(p + 8u);
    if (ihdrLen != 13u) return false;
    if (std::memcmp(p + 12u, "IHDR", 4u) != 0) return false;
    const uint32_t w = ReadBeU32(p + 16u);
    const uint32_t h = ReadBeU32(p + 20u);
    if (w == 0u || h == 0u || w > maxDim || h > maxDim) return false;
    return true;
}

std::string Base64Encode(const void* data, size_t len)
{
    if (!data || len == 0u) return {};
    static constexpr char kTab[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const auto* in = static_cast<const uint8_t*>(data);
    std::string out;
    out.reserve(((len + 2u) / 3u) * 4u);
    size_t i = 0u;
    while (i + 3u <= len) {
        const uint32_t v = (static_cast<uint32_t>(in[i]) << 16) |
                           (static_cast<uint32_t>(in[i + 1u]) << 8) |
                           static_cast<uint32_t>(in[i + 2u]);
        out.push_back(kTab[(v >> 18) & 0x3Fu]);
        out.push_back(kTab[(v >> 12) & 0x3Fu]);
        out.push_back(kTab[(v >> 6) & 0x3Fu]);
        out.push_back(kTab[v & 0x3Fu]);
        i += 3u;
    }
    const size_t rem = len - i;
    if (rem == 1u) {
        const uint32_t v = static_cast<uint32_t>(in[i]) << 16;
        out.push_back(kTab[(v >> 18) & 0x3Fu]);
        out.push_back(kTab[(v >> 12) & 0x3Fu]);
        out.push_back('=');
        out.push_back('=');
    } else if (rem == 2u) {
        const uint32_t v = (static_cast<uint32_t>(in[i]) << 16) |
                           (static_cast<uint32_t>(in[i + 1u]) << 8);
        out.push_back(kTab[(v >> 18) & 0x3Fu]);
        out.push_back(kTab[(v >> 12) & 0x3Fu]);
        out.push_back(kTab[(v >> 6) & 0x3Fu]);
        out.push_back('=');
    }
    return out;
}

int SanitizeSizePx(int sz)
{
    return (sz >= kMinSizePx && sz <= kMaxSizePx) ? sz : kDefaultSizePx;
}

int ClampSizePx(double raw)
{
    if (!std::isfinite(raw)) return kDefaultSizePx;
    return std::clamp(static_cast<int>(std::lround(raw)), kMinSizePx, kMaxSizePx);
}

std::string SanitizeBg(std::string_view bg)
{
    if (bg == "light") return "light";
    if (bg == "game") return "game";
    return "dark";
}

std::string SanitizeFilter(std::string_view f)
{
    if (f == "fav") return "fav";
    if (f == "assigned") return "assigned";
    return "all";
}

std::string SanitizeMode(std::string_view mode)
{
    return (mode == "skins") ? "skins" : "xhair";
}

std::string SanitizeChType(std::string_view t)
{
    return (t == "sniper") ? "sniper" : "regular";
}

std::string SanitizePickerKind(std::string_view k)
{
    if (k == "ch") return "ch";
    if (k == "sn") return "sn";
    if (k == "sk") return "sk";
    return {};
}

bool ParseTaggedId(std::string_view payload, std::string& outKind, std::string& outId)
{
    outKind.clear();
    outId.clear();
    const size_t colon = payload.find(':');
    if (colon == std::string_view::npos) return false;
    const std::string_view kind = payload.substr(0u, colon);
    const std::string_view id = payload.substr(colon + 1u);
    if (!IsValidCrosshairId(kind) || !IsValidCrosshairId(id)) return false;
    outKind.assign(kind);
    outId.assign(id);
    return true;
}

std::map<std::string, std::string> ParseWeaponMap(std::string_view text)
{
    return ParseKvMap(text, IsWeaponSlotId);
}

std::string SerializeWeaponMap(const std::map<std::string, std::string>& m)
{
    return SerializeKvMap(m, IsWeaponSlotId);
}

std::map<std::string, std::string> ParseSkinMap(std::string_view text)
{
    return ParseKvMap(text, IsSkinWeaponName);
}

std::string SerializeSkinMap(const std::map<std::string, std::string>& m)
{
    return SerializeKvMap(m, IsSkinWeaponName);
}

std::vector<std::string> ParseFavorites(std::string_view text)
{
    std::vector<std::string> out;
    std::unordered_set<std::string> seen;
    size_t pos = 0u;
    while (pos < text.size() && out.size() < kMaxFavorites) {
        const size_t comma = text.find(',', pos);
        const std::string_view id = (comma == std::string_view::npos)
                                        ? text.substr(pos)
                                        : text.substr(pos, comma - pos);
        if (IsValidCrosshairId(id)) {
            std::string s(id);
            if (seen.insert(s).second) {
                out.push_back(std::move(s));
            }
        }
        if (comma == std::string_view::npos) break;
        pos = comma + 1u;
    }
    return out;
}

std::string SerializeFavorites(const std::vector<std::string>& favs)
{
    std::string out;
    std::unordered_set<std::string> seen;
    for (const auto& id : favs) {
        if (!IsValidCrosshairId(id)) continue;
        if (!seen.insert(id).second) continue;
        if (!out.empty()) out.push_back(',');
        out += id;
        if (seen.size() >= kMaxFavorites) break;
    }
    return out;
}

bool ToggleFavorite(std::vector<std::string>& favs, std::string_view id)
{
    if (!IsValidCrosshairId(id)) return false;
    auto it = std::find(favs.begin(), favs.end(), id);
    if (it != favs.end()) {
        favs.erase(it);
        return false;
    }
    if (favs.size() >= kMaxFavorites) return false;
    favs.emplace_back(id);
    return true;
}

bool ParseCatalogJson(std::string_view jsonText, GunsCatalog& out, std::string* outErr)
{
    auto fail = [&](std::string msg) {
        if (outErr) *outErr = std::move(msg);
        return false;
    };

    if (jsonText.empty() || jsonText.size() > kMaxCatalogBytes) {
        return fail("catalog.json empty or exceeds limit");
    }

    nlohmann::json root = nlohmann::json::parse(jsonText.begin(), jsonText.end(), nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        return fail("invalid catalog JSON");
    }

    GunsCatalog parsed;
    parsed.version = root.value("version", 0);
    if (parsed.version != 1) {
        return fail("unsupported catalog version");
    }

    if (!root.contains("atlas_crosshairs") ||
        !ParseAtlasMetaObj(root["atlas_crosshairs"], parsed.atlasCrosshairs)) {
        return fail("invalid atlas_crosshairs metadata");
    }
    if (!root.contains("atlas_sniper") ||
        !ParseAtlasMetaObj(root["atlas_sniper"], parsed.atlasSniper)) {
        return fail("invalid atlas_sniper metadata");
    }

    if (!root.contains("crosshairs") || !root["crosshairs"].is_array()) {
        return fail("missing crosshairs array");
    }
    for (const auto& item : root["crosshairs"]) {
        if (!item.is_object()) continue;
        CrosshairItem ci;
        ci.id = item.value("id", std::string());
        ci.file = item.value("file", std::string());
        ci.idx = item.value("idx", 0);
        ci.w = item.value("w", 0);
        ci.h = item.value("h", 0);
        if (!IsValidCrosshairId(ci.id) || !IsSafeAssetRelPath(ci.file) || !EndsWith(ci.file, ".png")) {
            return fail("invalid crosshair item in catalog");
        }
        parsed.crosshairs.push_back(std::move(ci));
    }

    if (!root.contains("sniper") || !root["sniper"].is_array()) {
        return fail("missing sniper array");
    }
    for (const auto& item : root["sniper"]) {
        if (!item.is_object()) continue;
        SniperItem si;
        si.id = item.value("id", std::string());
        si.name = item.value("name", std::string());
        si.file = item.value("file", std::string());
        si.idx = item.value("idx", 0);
        if (!IsValidCrosshairId(si.id) || !IsSafeAssetRelPath(si.file) || !EndsWith(si.file, ".png")) {
            return fail("invalid sniper item in catalog");
        }
        parsed.sniper.push_back(std::move(si));
    }

    if (root.contains("atlas_skins") || root.contains("skins")) {
        if (!root.contains("atlas_skins") ||
            !ParseAtlasMetaObj(root["atlas_skins"], parsed.atlasSkins)) {
            return fail("invalid atlas_skins metadata");
        }
        if (!root.contains("skins") || !root["skins"].is_array()) {
            return fail("missing skins array");
        }
        for (const auto& item : root["skins"]) {
            if (!item.is_object()) continue;
            SkinItem ki;
            ki.id = item.value("id", std::string());
            ki.name = item.value("name", std::string());
            ki.file = item.value("file", std::string());
            ki.idx = item.value("idx", 0);
            if (!IsValidCrosshairId(ki.id) || !IsSafeAssetRelPath(ki.file) || !EndsWith(ki.file, ".png")) {
                return fail("invalid skin item in catalog");
            }
            parsed.skins.push_back(std::move(ki));
        }
        parsed.hasSkins = !parsed.skins.empty();
    }

    if (parsed.crosshairs.empty() && parsed.sniper.empty() && parsed.skins.empty()) {
        return fail("catalog contains no items");
    }

    out = std::move(parsed);
    return true;
}

const CrosshairItem* FindCrosshair(const GunsCatalog& cat, std::string_view id)
{
    for (const auto& it : cat.crosshairs) {
        if (it.id == id) return &it;
    }
    return nullptr;
}

const SniperItem* FindSniper(const GunsCatalog& cat, std::string_view id)
{
    for (const auto& it : cat.sniper) {
        if (it.id == id) return &it;
    }
    return nullptr;
}

const SkinItem* FindSkin(const GunsCatalog& cat, std::string_view id)
{
    for (const auto& it : cat.skins) {
        if (it.id == id) return &it;
    }
    return nullptr;
}

} // namespace wsguns
