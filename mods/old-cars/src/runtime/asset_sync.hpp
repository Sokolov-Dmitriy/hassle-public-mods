#pragma once
// Синхронизация и кэширование 2D-логотипов и 3D-шильдиков для sokolovds.old-cars.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "core/assets_manifest.hpp"
#include "rh_workshop_sdk.hpp"

namespace oldcars {

class ScriptQueue;

class AssetSync {
public:
    static constexpr const char* kNotifyTag = "old_cars_dl";
    static constexpr const char* kBaseUrl =
        "https://raw.githubusercontent.com/Sokolov-Dmitriy/hassle-public-mods/master/mods/old-cars/assets/";
    static constexpr uint32_t kHttpTimeoutMs = 20000u;
    static constexpr size_t kBadgeApplyBatchSize = 16u;

    void Configure(ws::Host host,
                   ws::Scope* scope,
                   ScriptQueue* queue,
                   const std::filesystem::path& dataDir,
                   bool logosOn,
                   bool badgesOn);
    void Reset();

    void StartSync(bool forceRefresh);
    void SetLogosEnabled(bool on);
    void SetBadgesEnabled(bool on);

    // Возвращает скрипты логотипов для инициализации страницы при WS_EV_UI_READY / старте.
    std::vector<std::string> TakeLogosForViewRebuild();

private:
    using BadgeListPtr = std::shared_ptr<std::vector<std::pair<std::string, std::string>>>;

    static BadgeListPtr BuildBadgeListFromMap(const std::map<std::string, std::string>& badges);

    void ShowProgress(int32_t pct, const char* title, const char* text) const;
    void DismissProgress() const;
    void ShowToast(const char* title, const char* text, uint32_t kind) const;
    void FinishSyncError(const char* reason);

    void StartBatchedBadgeApply(BadgeListPtr list, uint64_t gen, size_t offset);
    void ApplyCachedBadgesWorker();
    void DownloadBadgePackStep(std::filesystem::path cacheDir,
                               AssetManifest manifest,
                               std::string manifestRaw,
                               size_t packIdx,
                               uint64_t badgeGen);

    mutable std::mutex mu_;
    ws::Host host_;
    ws::Scope* scope_ = nullptr;
    ScriptQueue* queue_ = nullptr;
    std::filesystem::path dataDir_;
    bool logosOn_ = true;
    bool badgesOn_ = true;
    bool logosDispatched_ = false;
    bool syncRunning_ = false;
    uint64_t badgeApplyGen_ = 0;
    std::map<std::string, std::string> svgs_;
    std::vector<std::string> cachedLogoScripts_;
};

} // namespace oldcars
