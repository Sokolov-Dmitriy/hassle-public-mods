#pragma once
// Общее состояние и запросы применения для sokolovds.gun-pack.
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

#include "core/catalog.hpp"
#include "core/ui_scripts.hpp"
#include "rh_workshop_sdk.hpp"

namespace wsguns {

struct SlotApplyReq {
    uint32_t sdkSlot = WS_CROSSHAIR_DEFAULT;
    std::string weaponId;
    std::string itemId;
    std::string relFile;
    std::string slotName;
};

struct SkinApplyReq {
    std::string weaponName;
    std::string skinId;
    std::string relFile;
};

struct GunPackState {
    std::filesystem::path dataDir;
    bool settingsPageRegistered = false;
    bool settingsOpen = false;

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
    std::string statusText = "Готово";

    std::string slotSniper;
    std::map<std::string, std::string> slotWeapons;
    std::map<std::string, std::string> skinMap;
    std::vector<std::string> favorites;
    std::vector<std::string> favSniper;
    std::vector<std::string> favSkins;

    GunsCatalog catalog;
    bool catalogLoaded = false;
    std::string chAtlasB64;
    std::string snAtlasB64;
    std::string skAtlasB64;
    bool fetchingCatalog = false;
    bool catSentToJs = false;
    std::unordered_set<std::string> inFlightItems;
};

inline UiStateSnapshot MakeUiSnapshot(const GunPackState& st)
{
    UiStateSnapshot snap;
    snap.mode = st.mode;
    snap.chType = st.chType;
    snap.enabled = st.enabled;
    snap.skinsEnabled = st.skinsEnabled;
    snap.sizePx = st.sizePx;
    snap.bg = st.bg;
    snap.filter = st.filter;
    snap.skinFilter = st.skinFilter;
    snap.page = st.page;
    snap.pickerKind = st.pickerKind;
    snap.pickerId = st.pickerId;
    snap.statusText = st.statusText;
    snap.slotSniper = st.slotSniper;
    snap.slotWeapons = st.slotWeapons;
    snap.skinMap = st.skinMap;
    snap.favorites = st.favorites;
    snap.favSniper = st.favSniper;
    snap.favSkins = st.favSkins;
    snap.catalogLoaded = st.catalogLoaded;
    snap.atlasCrosshairsReady = !st.chAtlasB64.empty();
    snap.atlasSniperReady = !st.snAtlasB64.empty();
    snap.atlasSkinsReady = !st.skAtlasB64.empty();
    snap.busy = st.fetchingCatalog || !st.inFlightItems.empty();
    return snap;
}

} // namespace wsguns
