#pragma once
// Жизненный цикл и обработчики UI/настроек мода sokolovds.gun-pack.
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string_view>

#include "rh_workshop_sdk.hpp"
#include "runtime/asset_loader.hpp"
#include "runtime/atlas_streamer.hpp"
#include "runtime/guns_state.hpp"

namespace wsguns {

class GunPackPlugin {
public:
    uint32_t Init(ws::Host host);
    void Shutdown();

private:
    void PushUiState();
    void QueueAtlasesIfNeeded();

    void ShowSettingsModal();
    void HideSettingsModal();

    void SetEnabled(bool en);
    void SetSkinsEnabled(bool en);
    void SetSizePx(double rawSize);

    void ClearAllSlots();
    void ClearAllSkins();
    void ToggleCrosshairWeapon(std::string_view weaponId, std::string_view chId);
    void ApplyCrosshairAllWeapons(std::string_view chId);
    void ClearCrosshairItem(std::string_view chId);
    void ApplySniperScope(std::string_view snId);
    void ClearSniperScope();
    void ToggleSkinWeapon(std::string_view weaponName, std::string_view skinId);
    void ApplySkinAllWeapons(std::string_view skinId);
    void ClearSkinItem(std::string_view skinId);

    size_t CountFilteredRegularCrosshairsLocked() const;
    void OnPageEvent(std::string_view pageId, std::string_view event, std::string_view payload);
    void OnSettingsEvent(std::string_view controlId);
    void OnLifecycleEvent(uint32_t event, std::string_view payload);

    ws::Host host_;
    ws::Scope scope_;
    mutable std::mutex mu_;
    GunPackState st_;
    AtlasStreamer atlasStreamer_;
    AssetLoader assetLoader_;
};

} // namespace wsguns
