#include "runtime/asset_sync.hpp"

#include "core/car_names_util.hpp"
#include "runtime/file_io.hpp"
#include "runtime/script_queue.hpp"

#include <algorithm>

namespace fs = std::filesystem;

namespace oldcars {

void AssetSync::Configure(ws::Host host,
                          ws::Scope* scope,
                          ScriptQueue* queue,
                          const fs::path& dataDir,
                          bool logosOn,
                          bool badgesOn)
{
    std::lock_guard<std::mutex> lk(mu_);
    host_ = host;
    scope_ = scope;
    queue_ = queue;
    dataDir_ = dataDir;
    logosOn_ = logosOn;
    badgesOn_ = badgesOn;
    logosDispatched_ = false;
    syncRunning_ = false;
    ++badgeApplyGen_;
    svgs_.clear();
    cachedLogoScripts_.clear();
}

void AssetSync::Reset()
{
    ws::Host hostCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hostCopy = host_;
        host_ = ws::Host{};
        scope_ = nullptr;
        queue_ = nullptr;
        syncRunning_ = false;
        logosDispatched_ = false;
        ++badgeApplyGen_;
        svgs_.clear();
        cachedLogoScripts_.clear();
    }
    if (hostCopy.valid()) {
        hostCopy.notify_dismiss(kNotifyTag);
        hostCopy.vehicle_badge_clear();
    }
}

void AssetSync::ShowProgress(int32_t pct, const char* title, const char* text) const
{
    ws::Host hostCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hostCopy = host_;
    }
    if (!hostCopy.valid()) return;
    ws::Notification n;
    n.kind = WS_TOAST_INFO;
    n.style = WS_NOTIFY_COMPACT;
    n.progress = pct;
    n.tag = kNotifyTag;
    n.title = title ? title : "";
    n.text = text ? text : "";
    hostCopy.notify_ex(n);
}

void AssetSync::DismissProgress() const
{
    ws::Host hostCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hostCopy = host_;
    }
    if (!hostCopy.valid()) return;
    hostCopy.notify_dismiss(kNotifyTag);
}

void AssetSync::ShowToast(const char* title, const char* text, uint32_t kind) const
{
    ws::Host hostCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hostCopy = host_;
    }
    if (!hostCopy.valid()) return;
    hostCopy.notify_toast(title ? title : "", text ? text : "", kind);
}

void AssetSync::FinishSyncError(const char* reason)
{
    ws::Host hostCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        syncRunning_ = false;
        hostCopy = host_;
    }
    if (!hostCopy.valid()) return;
    hostCopy.notify_dismiss(kNotifyTag);
    hostCopy.notify_toast("Настоящие марки авто", reason ? reason : "", WS_TOAST_WARN);
    hostCopy.log_warn(std::string("asset sync failed: ") + (reason ? reason : ""));
}

AssetSync::BadgeListPtr AssetSync::BuildBadgeListFromMap(const std::map<std::string, std::string>& badges)
{
    auto list = std::make_shared<std::vector<std::pair<std::string, std::string>>>();
    list->reserve(badges.size());
    for (const auto& kv : badges) {
        std::string stem = BadgeStemFromFilename(kv.first);
        if (stem.empty()) continue;
        list->emplace_back(std::move(stem), kv.second);
    }
    return list;
}

void AssetSync::StartBatchedBadgeApply(BadgeListPtr list, uint64_t gen, size_t offset)
{
    if (!list || offset >= list->size()) return;

    ws::Host hostCopy;
    ws::Scope* scopeCopy = nullptr;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid() || !scope_ || !badgesOn_ || badgeApplyGen_ != gen) return;
        hostCopy = host_;
        scopeCopy = scope_;
    }

    const size_t end = std::min(list->size(), offset + kBadgeApplyBatchSize);
    for (size_t i = offset; i < end; ++i) {
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (!host_.valid() || !badgesOn_ || badgeApplyGen_ != gen) return;
        }
        const auto& item = (*list)[i];
        hostCopy.vehicle_badge_set(item.first, item.second);
    }

    if (end < list->size()) {
        scopeCopy->task_post(hostCopy, [this, list, gen, end]() {
            StartBatchedBadgeApply(list, gen, end);
        });
    } else {
        hostCopy.log_info("3D badges batch applied: " + std::to_string(list->size()));
    }
}

void AssetSync::ApplyCachedBadgesWorker()
{
    fs::path dirCopy;
    bool enabled = false;
    uint64_t gen = 0;
    std::shared_ptr<std::atomic<bool>> alive;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid() || !scope_) return;
        dirCopy = dataDir_;
        enabled = badgesOn_;
        gen = badgeApplyGen_;
        alive = scope_->alive_token();
    }
    if (!enabled || dirCopy.empty()) return;

    const auto badges =
        LoadCachedFiles(dirCopy / "cache" / "badges", ".png", kMaxBadgePngBytes, alive);
    if (badges.empty() || (alive && !alive->load(std::memory_order_acquire))) return;

    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid() || !badgesOn_ || badgeApplyGen_ != gen) return;
    }
    StartBatchedBadgeApply(BuildBadgeListFromMap(badges), gen, 0u);
}

void AssetSync::DownloadBadgePackStep(fs::path cacheDir,
                                      AssetManifest manifest,
                                      std::string manifestRaw,
                                      size_t packIdx,
                                      uint64_t badgeGen)
{
    ws::Host hostCopy;
    ws::Scope* scopeCopy = nullptr;
    std::shared_ptr<std::atomic<bool>> alive;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid() || !scope_) return;
        hostCopy = host_;
        scopeCopy = scope_;
        alive = scope_->alive_token();
    }

    if (packIdx >= manifest.badgePacks.size()) {
        WriteFileBytes(cacheDir / "manifest.json", manifestRaw);
        {
            std::lock_guard<std::mutex> lk(mu_);
            syncRunning_ = false;
        }
        DismissProgress();
        ShowToast("Настоящие марки авто", "Значки и 3D-шильдики готовы", WS_TOAST_SUCCESS);
        hostCopy.log_info("asset sync completed");
        return;
    }

    const auto& pack = manifest.badgePacks[packIdx];
    const int32_t pct =
        static_cast<int32_t>(35u + (60u * packIdx) / manifest.badgePacks.size());
    const std::string label = "Скачивание 3D-шильдиков (" + std::to_string(packIdx + 1) + "/" +
                              std::to_string(manifest.badgePacks.size()) + ")...";
    ShowProgress(pct, "Настоящие марки авто", label.c_str());

    const std::string url = std::string(kBaseUrl) + pack.file;
    const uint32_t rc = scopeCopy->http_get(
        hostCopy,
        url,
        [this, cacheDir, manifest, manifestRaw, packIdx, badgeGen, alive](const ws::HttpResponse& resp) mutable {
            if (alive && !alive->load(std::memory_order_acquire)) return;
            if (!resp.ok()) {
                FinishSyncError("Не удалось скачать пакет 3D-шильдиков");
                return;
            }
            const auto& curPack = manifest.badgePacks[packIdx];
            if (!VerifySha256Hex(resp.body, curPack.sha256)) {
                FinishSyncError("Повреждена контрольная сумма пакета шильдиков");
                return;
            }
            std::map<std::string, std::string> badges;
            if (!ExtractZipEntries(resp.body, ".png", kMaxBadgePngBytes, badges)) {
                FinishSyncError("Не удалось распаковать пакет шильдиков");
                return;
            }
            for (const auto& kv : badges) {
                if (alive && !alive->load(std::memory_order_acquire)) return;
                WriteFileBytes(cacheDir / "badges" / fs::u8path(kv.first), kv.second);
            }
            bool applyNow = false;
            {
                std::lock_guard<std::mutex> lk(mu_);
                applyNow = host_.valid() && badgesOn_ && badgeApplyGen_ == badgeGen;
            }
            if (applyNow) {
                StartBatchedBadgeApply(BuildBadgeListFromMap(badges), badgeGen, 0u);
            }
            DownloadBadgePackStep(std::move(cacheDir), std::move(manifest), std::move(manifestRaw),
                                  packIdx + 1u, badgeGen);
        },
        kHttpTimeoutMs);

    if (rc != WS_OK) {
        FinishSyncError("Не удалось запустить загрузку пакета шильдиков");
    }
}

void AssetSync::StartSync(bool forceRefresh)
{
    fs::path dirCopy;
    bool shouldLoadCache = false;
    uint64_t badgeGen = 0;
    ws::Host hostCopy;
    ws::Scope* scopeCopy = nullptr;
    ScriptQueue* queueCopy = nullptr;
    std::shared_ptr<std::atomic<bool>> alive;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid() || !scope_) return;
        dirCopy = dataDir_;
        shouldLoadCache = !forceRefresh;
        badgeGen = badgeApplyGen_;
        hostCopy = host_;
        scopeCopy = scope_;
        queueCopy = queue_;
        alive = scope_->alive_token();
    }
    if (dirCopy.empty()) return;

    const fs::path cacheDir = dirCopy / "cache";
    if (shouldLoadCache) {
        std::string rawManifest;
        AssetManifest manifest;
        if (ReadFileBytes(cacheDir / "manifest.json", rawManifest) &&
            ParseAssetManifest(rawManifest, manifest)) {
            auto svgs = LoadCachedFiles(cacheDir / "ui_logos", ".svg", kMaxSvgBytes, alive);
            auto badges = LoadCachedFiles(cacheDir / "badges", ".png", kMaxBadgePngBytes, alive);
            if (alive && !alive->load(std::memory_order_acquire)) return;
            if (!svgs.empty() && !badges.empty()) {
                auto logoScripts = BuildLogoChunkScripts(svgs);
                std::vector<std::string> toEnqueue;
                bool applyBadges = false;
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    if (!host_.valid()) return;
                    svgs_ = std::move(svgs);
                    cachedLogoScripts_ = std::move(logoScripts);
                    if (logosOn_ && !logosDispatched_) {
                        toEnqueue = cachedLogoScripts_;
                        logosDispatched_ = true;
                    }
                    applyBadges = badgesOn_ && badgeApplyGen_ == badgeGen;
                }
                if (!toEnqueue.empty() && queueCopy) {
                    queueCopy->Enqueue(std::move(toEnqueue), /*flushNow=*/true);
                }
                if (applyBadges) {
                    StartBatchedBadgeApply(BuildBadgeListFromMap(badges), badgeGen, 0u);
                }
                return;
            }
        }
    }

    uint64_t syncBadgeGen = 0;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid() || syncRunning_) return;
        syncRunning_ = true;
        syncBadgeGen = ++badgeApplyGen_;
    }

    ShowProgress(5, "Настоящие марки авто", "Проверка архива значков...");

    const std::string manifestUrl = std::string(kBaseUrl) + "manifest.json";
    const uint32_t rc = scopeCopy->http_get(
        hostCopy,
        manifestUrl,
        [this, cacheDir, syncBadgeGen, alive](const ws::HttpResponse& resp) {
            if (alive && !alive->load(std::memory_order_acquire)) return;
            if (!resp.ok()) {
                FinishSyncError("Не удалось скачать manifest.json значков");
                return;
            }
            AssetManifest manifest;
            if (!ParseAssetManifest(resp.body, manifest)) {
                FinishSyncError("Некорректный формат manifest.json");
                return;
            }

            ws::Host hLogos;
            ws::Scope* sLogos = nullptr;
            {
                std::lock_guard<std::mutex> lk(mu_);
                if (!host_.valid() || !scope_) return;
                hLogos = host_;
                sLogos = scope_;
            }
            ShowProgress(20, "Настоящие марки авто", "Скачивание логотипов автосалонов...");

            const std::string logosUrl = std::string(kBaseUrl) + manifest.uiLogos.file;
            const std::string manifestRaw = resp.body;
            const uint32_t lRc = sLogos->http_get(
                hLogos,
                logosUrl,
                [this, cacheDir, syncBadgeGen, manifest = std::move(manifest), manifestRaw, alive](
                    const ws::HttpResponse& logosResp) mutable {
                    if (alive && !alive->load(std::memory_order_acquire)) return;
                    if (!logosResp.ok()) {
                        FinishSyncError("Не удалось скачать архив логотипов");
                        return;
                    }
                    if (!VerifySha256Hex(logosResp.body, manifest.uiLogos.sha256)) {
                        FinishSyncError("Повреждена контрольная сумма ui_logos.zip");
                        return;
                    }
                    std::map<std::string, std::string> svgs;
                    if (!ExtractZipEntries(logosResp.body, ".svg", kMaxSvgBytes, svgs)) {
                        FinishSyncError("Не удалось распаковать архив логотипов");
                        return;
                    }
                    for (const auto& kv : svgs) {
                        if (alive && !alive->load(std::memory_order_acquire)) return;
                        WriteFileBytes(cacheDir / "ui_logos" / fs::u8path(kv.first), kv.second);
                    }

                    auto logoScripts = BuildLogoChunkScripts(svgs);
                    std::vector<std::string> toEnqueue;
                    ScriptQueue* qPtr = nullptr;
                    {
                        std::lock_guard<std::mutex> lk(mu_);
                        if (!host_.valid()) return;
                        svgs_ = std::move(svgs);
                        cachedLogoScripts_ = std::move(logoScripts);
                        qPtr = queue_;
                        if (logosOn_) {
                            toEnqueue = cachedLogoScripts_;
                            logosDispatched_ = true;
                        } else {
                            logosDispatched_ = false;
                        }
                    }
                    if (!toEnqueue.empty() && qPtr) {
                        qPtr->Enqueue(std::move(toEnqueue), /*flushNow=*/true);
                    }

                    DownloadBadgePackStep(std::move(cacheDir), std::move(manifest),
                                          std::move(manifestRaw), 0u, syncBadgeGen);
                },
                kHttpTimeoutMs);

            if (lRc != WS_OK) {
                FinishSyncError("Не удалось запустить скачивание логотипов");
            }
        },
        kHttpTimeoutMs);

    if (rc != WS_OK) {
        FinishSyncError("Не удалось запустить проверку архива");
    }
}

void AssetSync::SetLogosEnabled(bool on)
{
    std::vector<std::string> scripts;
    ScriptQueue* qPtr = nullptr;
    {
        std::lock_guard<std::mutex> lk(mu_);
        logosOn_ = on;
        qPtr = queue_;
        if (on && !logosDispatched_ && !cachedLogoScripts_.empty()) {
            scripts = cachedLogoScripts_;
            logosDispatched_ = true;
        }
    }
    scripts.push_back(CarNames::SetLogosScript(on));
    if (qPtr) {
        qPtr->Enqueue(std::move(scripts), /*flushNow=*/true);
    }
}

void AssetSync::SetBadgesEnabled(bool on)
{
    ws::Host hostCopy;
    ws::Scope* scopeCopy = nullptr;
    {
        std::lock_guard<std::mutex> lk(mu_);
        badgesOn_ = on;
        ++badgeApplyGen_;
        hostCopy = host_;
        scopeCopy = scope_;
    }
    if (!hostCopy.valid()) return;

    if (on && scopeCopy) {
        scopeCopy->task_post(hostCopy, [this]() { ApplyCachedBadgesWorker(); });
    } else {
        hostCopy.vehicle_badge_clear();
    }
}

std::vector<std::string> AssetSync::TakeLogosForViewRebuild()
{
    std::lock_guard<std::mutex> lk(mu_);
    if (logosOn_ && !cachedLogoScripts_.empty()) {
        logosDispatched_ = true;
        return cachedLogoScripts_;
    }
    logosDispatched_ = false;
    return {};
}

} // namespace oldcars
