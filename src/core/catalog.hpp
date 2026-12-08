#pragma once
// Чистая логика каталога прицелов и 3D-скинов для sokolovds.gun-pack
// (парсинг catalog.json, валидация PNG/путей, карты привязок и избранное).
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace wsguns {

inline constexpr const char* kPluginId = "sokolovds.gun-pack";
inline constexpr const char* kAssetsBaseUrl =
    "https://raw.githubusercontent.com/Sokolov-Dmitriy/hassle-public-mods/master/mods/gun-pack/assets/";

inline constexpr int kMinSizePx = 16;
inline constexpr int kMaxSizePx = 256;
inline constexpr int kDefaultSizePx = 48;
inline constexpr int kSizeStepPx = 4;
inline constexpr size_t kCrosshairsPerPage = 32u;

inline constexpr size_t kMaxPngBytes = 2u * 1024u * 1024u;
inline constexpr size_t kMaxSkinPngBytes = 4u * 1024u * 1024u;
inline constexpr size_t kMaxCatalogBytes = 512u * 1024u;
inline constexpr size_t kMaxAtlasBytes = 2u * 1024u * 1024u;
inline constexpr size_t kMaxFavorites = 256u;

struct WeaponSlotDef {
    const char* id;
    const char* label;
};

inline constexpr WeaponSlotDef kWeaponSlots[] = {
    {"24", "Deagle"},
    {"30", "AK-47"},
    {"31", "M4"},
    {"25", "Shotgun"},
    {"27", "SPAS-12"},
    {"26", "Sawed-off"},
    {"29", "MP5"},
    {"22", "Colt 45"},
    {"23", "Silenced"},
    {"28", "Uzi"},
    {"33", "Rifle"},
};

inline constexpr WeaponSlotDef kSkinWeapons[] = {
    {"desert_eagle", "Deagle"},
    {"ak47", "AK-47"},
    {"m4", "M4"},
    {"sniper", "Sniper"},
    {"chromegun", "Shotgun"},
    {"shotgspa", "SPAS-12"},
    {"sawnoff", "Sawed-off"},
    {"mp5lng", "MP5"},
    {"colt45", "Colt 45"},
    {"silenced", "Silenced"},
    {"uzi", "Uzi"},
    {"cuntgun", "Rifle"},
    {"knifecur", "Нож"},
    {"bat", "Бита"},
    {"brassknuckle", "Кастет"},
    {"shovel", "Лопата"},
    {"nitestick", "Дубинка"},
    {"poolcue", "Кий"},
};

struct AtlasMeta {
    std::string file;
    int cols = 0;
    int rows = 0;
    int cellW = 0;
    int cellH = 0;
    int width = 0;
    int height = 0;
    std::string sha256;
};

struct CrosshairItem {
    std::string id;
    std::string file;
    int idx = 0;
    int w = 0;
    int h = 0;
};

struct SniperItem {
    std::string id;
    std::string name;
    std::string file;
    int idx = 0;
};

struct SkinItem {
    std::string id;
    std::string name;
    std::string file;
    int idx = 0;
};

struct GunsCatalog {
    int version = 0;
    AtlasMeta atlasCrosshairs;
    AtlasMeta atlasSniper;
    bool hasSkins = false;
    AtlasMeta atlasSkins;
    std::vector<CrosshairItem> crosshairs;
    std::vector<SniperItem> sniper;
    std::vector<SkinItem> skins;
};

bool IsWeaponSlotId(std::string_view slot);
bool IsKnownSlotId(std::string_view slot);
bool IsSkinWeaponName(std::string_view name);
bool IsValidCrosshairId(std::string_view id);
bool IsSafeAssetRelPath(std::string_view rel);
std::string BuildAssetUrl(std::string_view rel);

bool IsValidPngBytes(const void* data,
                     size_t len,
                     uint32_t maxDim = 2048u,
                     size_t maxBytes = kMaxPngBytes);
std::string Base64Encode(const void* data, size_t len);

int SanitizeSizePx(int sz);
int ClampSizePx(double raw);
std::string SanitizeBg(std::string_view bg);
std::string SanitizeFilter(std::string_view f);
std::string SanitizeMode(std::string_view mode);
std::string SanitizeChType(std::string_view t);
std::string SanitizePickerKind(std::string_view k);
bool ParseTaggedId(std::string_view payload, std::string& outKind, std::string& outId);

std::map<std::string, std::string> ParseWeaponMap(std::string_view text);
std::string SerializeWeaponMap(const std::map<std::string, std::string>& m);

std::map<std::string, std::string> ParseSkinMap(std::string_view text);
std::string SerializeSkinMap(const std::map<std::string, std::string>& m);

std::vector<std::string> ParseFavorites(std::string_view text);
std::string SerializeFavorites(const std::vector<std::string>& favs);
bool ToggleFavorite(std::vector<std::string>& favs, std::string_view id);

bool ParseCatalogJson(std::string_view jsonText, GunsCatalog& out, std::string* outErr = nullptr);
const CrosshairItem* FindCrosshair(const GunsCatalog& cat, std::string_view id);
const SniperItem* FindSniper(const GunsCatalog& cat, std::string_view id);
const SkinItem* FindSkin(const GunsCatalog& cat, std::string_view id);

} // namespace wsguns
