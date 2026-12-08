#pragma once
// Жизненный цикл и координация модулей для sokolovds.old-cars.
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string_view>

#include "core/car_names_util.hpp"
#include "rh_workshop_sdk.hpp"
#include "runtime/asset_sync.hpp"
#include "runtime/script_queue.hpp"

namespace oldcars {

class OldCarsPlugin {
public:
    static constexpr const char* kPageId = "old_cars_rt";
    static constexpr const char* kPrefNames = "names_enabled";
    static constexpr const char* kPrefUiLogos = "ui_logos_enabled";
    static constexpr const char* kPrefBadges3d = "badges_3d_enabled";
    static constexpr const char* kBtnRefresh = "refresh_assets";

    uint32_t Init(ws::Host host);
    void Shutdown();

private:
    void RebuildRuntimeForView();
    void MergeLearned(const CarNames::Learned& incoming, const char* source);
    void OnUiScript(std::string_view script);
    void OnLifecycleEvent(uint32_t event);
    void OnSettingsEvent(std::string_view controlId, double value);

    ws::Host host_;
    ws::Scope scope_;
    ScriptQueue queue_;
    AssetSync assetSync_;

    mutable std::mutex mu_;
    std::filesystem::path dataDir_;
    bool namesOn_ = true;
    bool logosOn_ = true;
    bool pageRegistered_ = false;
    CarNames::Learned learned_;
};

} // namespace oldcars
