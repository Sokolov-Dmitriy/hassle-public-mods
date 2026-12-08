#pragma once
// Генерация HTML и JS-скриптов UI мода sokolovds.gun-pack (использует ws::JsEscape).
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "core/catalog.hpp"

namespace wsguns {

inline constexpr const char* kSettingsPageId = "guns_settings";
inline constexpr const char* kCtrlOpen = "guns_open";

inline constexpr const char* kPrefEnabled = "enabled";
inline constexpr const char* kPrefSkinsEnabled = "skins_enabled";
inline constexpr const char* kPrefSizePx = "size_px";
inline constexpr const char* kPrefBg = "bg";
inline constexpr const char* kPrefSlotDefault = "slot_default";
inline constexpr const char* kPrefSlotKill = "slot_kill";
inline constexpr const char* kPrefSlotSniper = "slot_sniper";
inline constexpr const char* kPrefSlotWeapons = "slot_weapons";
inline constexpr const char* kPrefSkinMap = "skin_map";
inline constexpr const char* kPrefFavorites = "favorites";
inline constexpr const char* kPrefFavSniper = "favorites_sniper";
inline constexpr const char* kPrefFavSkins = "favorites_skins";

inline constexpr size_t kAtlasChunkBytes = 42000u;
inline constexpr size_t kMaxUiPayloadBytes = 65536u;

struct UiStateSnapshot {
    std::string mode = "xhair";
    std::string chType = "regular";
    bool enabled = true;
    bool skinsEnabled = true;
    int sizePx = kDefaultSizePx;
    std::string bg = "dark";
    std::string filter = "all";
    std::string skinFilter = "all";
    int page = 0;
    std::string pickerKind;
    std::string pickerId;
    std::string statusText;
    std::string slotSniper;
    std::map<std::string, std::string> slotWeapons;
    std::map<std::string, std::string> skinMap;
    std::vector<std::string> favorites;
    std::vector<std::string> favSniper;
    std::vector<std::string> favSkins;
    bool catalogLoaded = false;
    bool atlasCrosshairsReady = false;
    bool atlasSniperReady = false;
    bool atlasSkinsReady = false;
    bool busy = false;
};

std::string SettingsPageHtml();
std::string SettingsBootScript();
std::string SettingsCleanupScript();
std::vector<std::string> BuildAtlasChunkScripts(std::string_view kind, std::string_view b64);
std::string BuildCatalogScript(const GunsCatalog& cat);
std::string BuildStateScript(const UiStateSnapshot& st);

} // namespace wsguns
