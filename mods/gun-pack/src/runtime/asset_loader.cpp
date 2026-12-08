#include "runtime/asset_loader.hpp"

#include "runtime/file_cache.hpp"

#include <atomic>
#include <memory>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace wsguns {

void AssetLoader::Configure(ws::Host host,
                          ws::Scope* scope,
                          std::mutex* mu,
                          GunPackState* state,
                          std::function<void()> onStateChanged,
                          std::function<void()> onAtlasesReady)
{
    host_ = host;
    scope_ = scope;
    mu_ = mu;
    st_ = state;
    onStateChanged_ = std::move(onStateChanged);
    onAtlasesReady_ = std::move(onAtlasesReady);
}

void AssetLoader::Reset()
{
    host_ = ws::Host{};
    scope_ = nullptr;
    mu_ = nullptr;
    st_ = nullptr;
    onStateChanged_ = nullptr;
    onAtlasesReady_ = nullptr;
}

void AssetLoader::NotifyStateChanged() const
{
    if (onStateChanged_) onStateChanged_();
}

void AssetLoader::NotifyAtlasesReady() const
{
    if (onAtlasesReady_) onAtlasesReady_();
}

bool AssetLoader::ApplyPngSpec(uint32_t sdkSlot,
                               const std::string& weaponId,
                               int sizePx,
                               const std::string& pngBytes) const
{
    if (!host_.valid()) return false;
    if (!IsValidPngBytes(pngBytes.data(), pngBytes.size(), 2048u, kMaxPngBytes)) {
        return false;
    }
    const std::string_view wid = (sdkSlot == WS_CROSSHAIR_WEAPON) ? std::string_view(weaponId) : std::string_view{};
    const ws::CrosshairSpec spec = ws::CrosshairSpec::FromBytes(
        sdkSlot, pngBytes, static_cast<uint32_t>(SanitizeSizePx(sizePx)), wid);
    return host_.crosshair_set(spec) == WS_OK;
}

bool AssetLoader::ApplySkinPng(const std::string& weaponName, const std::string& pngBytes) const
{
    if (!host_.valid() || weaponName.empty()) return false;
    if (!IsValidPngBytes(pngBytes.data(), pngBytes.size(), 2048u, kMaxSkinPngBytes)) {
        return false;
    }
    return host_.weapon_skin_set(weaponName, pngBytes) == WS_OK;
}

void AssetLoader::ApplyAllCrosshairs(bool allowDownload)
{
    if (!host_.valid() || !mu_ || !st_) return;

    bool enabled = false;
    std::vector<SlotApplyReq> list;
    {
        std::lock_guard<std::mutex> lk(*mu_);
        enabled = st_->enabled;
        if (enabled && st_->catalogLoaded) {
            auto addItem = [&](uint32_t sdkSlot, const std::string& wid, const std::string& itemId,
                               const std::string& slotName, bool isSniper) {
                if (itemId.empty()) return;
                std::string rel;
                if (isSniper) {
                    const auto* sn = FindSniper(st_->catalog, itemId);
                    if (sn) rel = sn->file;
                } else {
                    const auto* ch = FindCrosshair(st_->catalog, itemId);
                    if (ch) rel = ch->file;
                }
                if (!rel.empty()) {
                    list.push_back(SlotApplyReq{sdkSlot, wid, itemId, std::move(rel), slotName});
                }
            };
            addItem(WS_CROSSHAIR_SNIPER, {}, st_->slotSniper, "sniper", true);
            for (const auto& kv : st_->slotWeapons) {
                addItem(WS_CROSSHAIR_WEAPON, kv.first, kv.second, kv.first, false);
            }
        }
    }

    if (!enabled) {
        host_.crosshair_clear(WS_CROSSHAIR_ALL);
        return;
    }
    for (const auto& req : list) {
        ApplySlot(req, allowDownload);
    }
}

void AssetLoader::ApplyAllSkins(bool allowDownload)
{
    if (!host_.valid() || !mu_ || !st_) return;

    bool enabled = false;
    std::vector<SkinApplyReq> list;
    {
        std::lock_guard<std::mutex> lk(*mu_);
        enabled = st_->skinsEnabled;
        if (enabled && st_->catalogLoaded && st_->catalog.hasSkins) {
            for (const auto& kv : st_->skinMap) {
                if (!IsSkinWeaponName(kv.first) || kv.second.empty()) continue;
                const auto* sk = FindSkin(st_->catalog, kv.second);
                if (sk && !sk->file.empty()) {
                    list.push_back(SkinApplyReq{kv.first, kv.second, sk->file});
                }
            }
        }
    }

    if (!enabled) {
        host_.weapon_skin_clear();
        return;
    }
    for (const auto& req : list) {
        ApplySkin(req, allowDownload);
    }
}

void AssetLoader::ApplySlot(const SlotApplyReq& req, bool allowDownload)
{
    if (!host_.valid() || !mu_ || !st_) return;

    fs::path cachePath;
    int sizePx = kDefaultSizePx;
    {
        std::lock_guard<std::mutex> lk(*mu_);
        if (!st_->enabled) return;
        cachePath = CachePathForRel(st_->dataDir, req.relFile);
        sizePx = st_->sizePx;
    }

    std::string pngBytes;
    if (!cachePath.empty() && ReadFileBytes(cachePath, pngBytes) &&
        IsValidPngBytes(pngBytes.data(), pngBytes.size(), 2048u, kMaxPngBytes)) {
        ApplyPngSpec(req.sdkSlot, req.weaponId, sizePx, pngBytes);
        return;
    }

    if (!allowDownload || !scope_) return;
    const std::string url = BuildAssetUrl(req.relFile);
    if (url.empty()) return;

    {
        std::lock_guard<std::mutex> lk(*mu_);
        if (!st_->inFlightItems.insert(req.relFile).second) return;
        st_->statusText = "Скачивание #" + req.itemId + "...";
    }
    NotifyStateChanged();

    const std::shared_ptr<std::atomic<bool>> alive = scope_->alive_token();
    scope_->http_get(
        host_,
        url,
        [this, req, cachePath, alive](const ws::HttpResponse& resp) {
            if (alive && !alive->load(std::memory_order_acquire)) return;
            if (!host_.valid() || !mu_ || !st_) return;

            bool ok = true;
            std::string msg;
            if (resp.ok() &&
                IsValidPngBytes(resp.body.data(), resp.body.size(), 2048u, kMaxPngBytes)) {
                if (!cachePath.empty()) {
                    WriteFileBytes(cachePath, resp.body);
                }
                struct Target {
                    uint32_t sdkSlot = WS_CROSSHAIR_WEAPON;
                    std::string wid;
                };
                std::vector<Target> targets;
                int curSize = kDefaultSizePx;
                {
                    std::lock_guard<std::mutex> lk(*mu_);
                    curSize = st_->sizePx;
                    if (st_->enabled) {
                        if (req.sdkSlot == WS_CROSSHAIR_SNIPER) {
                            if (st_->slotSniper == req.itemId) {
                                targets.push_back(Target{WS_CROSSHAIR_SNIPER, {}});
                            }
                        } else {
                            for (const auto& kv : st_->slotWeapons) {
                                if (kv.second == req.itemId) {
                                    targets.push_back(Target{WS_CROSSHAIR_WEAPON, kv.first});
                                }
                            }
                        }
                    }
                }
                for (const auto& t : targets) {
                    if (!ApplyPngSpec(t.sdkSlot, t.wid, curSize, resp.body)) {
                        ok = false;
                    }
                }
                msg = ok ? ("Применён прицел #" + req.itemId) : ("Ошибка применения #" + req.itemId);
            } else {
                msg = "Ошибка загрузки #" + req.itemId + " (HTTP " + std::to_string(resp.status) + ")";
            }

            {
                std::lock_guard<std::mutex> lk(*mu_);
                st_->inFlightItems.erase(req.relFile);
                st_->statusText = msg;
            }
            NotifyStateChanged();
        },
        kHttpTimeoutMs);
}

void AssetLoader::ApplySkin(const SkinApplyReq& req, bool allowDownload)
{
    if (!host_.valid() || !mu_ || !st_) return;

    fs::path cachePath;
    {
        std::lock_guard<std::mutex> lk(*mu_);
        if (!st_->skinsEnabled) return;
        cachePath = CachePathForRel(st_->dataDir, req.relFile);
    }

    std::string pngBytes;
    if (!cachePath.empty() && ReadFileBytes(cachePath, pngBytes) &&
        IsValidPngBytes(pngBytes.data(), pngBytes.size(), 2048u, kMaxSkinPngBytes)) {
        ApplySkinPng(req.weaponName, pngBytes);
        return;
    }

    if (!allowDownload || !scope_) return;
    const std::string url = BuildAssetUrl(req.relFile);
    if (url.empty()) return;

    {
        std::lock_guard<std::mutex> lk(*mu_);
        if (!st_->inFlightItems.insert(req.relFile).second) return;
        st_->statusText = "Скачивание скина #" + req.skinId + "...";
    }
    NotifyStateChanged();

    const std::shared_ptr<std::atomic<bool>> alive = scope_->alive_token();
    scope_->http_get(
        host_,
        url,
        [this, req, cachePath, alive](const ws::HttpResponse& resp) {
            if (alive && !alive->load(std::memory_order_acquire)) return;
            if (!host_.valid() || !mu_ || !st_) return;

            bool ok = true;
            std::string msg;
            if (resp.ok() &&
                IsValidPngBytes(resp.body.data(), resp.body.size(), 2048u, kMaxSkinPngBytes)) {
                if (!cachePath.empty()) {
                    WriteFileBytes(cachePath, resp.body);
                }
                std::vector<std::string> targetWeapons;
                {
                    std::lock_guard<std::mutex> lk(*mu_);
                    if (st_->skinsEnabled) {
                        for (const auto& kv : st_->skinMap) {
                            if (kv.second == req.skinId) {
                                targetWeapons.push_back(kv.first);
                            }
                        }
                    }
                }
                for (const auto& wn : targetWeapons) {
                    if (!ApplySkinPng(wn, resp.body)) {
                        ok = false;
                    }
                }
                msg = ok ? ("Применён 3D-скин #" + req.skinId) : ("Ошибка 3D-скина #" + req.skinId);
            } else {
                msg = "Ошибка загрузки скина #" + req.skinId + " (HTTP " + std::to_string(resp.status) + ")";
            }

            {
                std::lock_guard<std::mutex> lk(*mu_);
                st_->inFlightItems.erase(req.relFile);
                st_->statusText = msg;
            }
            NotifyStateChanged();
        },
        kHttpTimeoutMs);
}

void AssetLoader::EnsureAssetsLoaded(bool forceRefresh)
{
    if (!host_.valid() || !scope_ || !mu_ || !st_) return;

    fs::path dataDir;
    std::string chMetaFile = "atlas_crosshairs.png";
    std::string snMetaFile = "atlas_sniper.png";
    std::string skMetaFile = "atlas_skins.png";
    bool haveCatalog = false;
    bool haveCh = false;
    bool haveSn = false;
    bool haveSk = false;
    bool hasSkins = false;

    {
        std::lock_guard<std::mutex> lk(*mu_);
        dataDir = st_->dataDir;
        if (forceRefresh) {
            st_->catalogLoaded = false;
            st_->chAtlasB64.clear();
            st_->snAtlasB64.clear();
            st_->skAtlasB64.clear();
            st_->catSentToJs = false;
        } else {
            haveCatalog = st_->catalogLoaded;
            haveCh = !st_->chAtlasB64.empty();
            haveSn = !st_->snAtlasB64.empty();
            haveSk = !st_->skAtlasB64.empty();
            hasSkins = st_->catalog.hasSkins;
            if (haveCatalog) {
                chMetaFile = st_->catalog.atlasCrosshairs.file;
                snMetaFile = st_->catalog.atlasSniper.file;
                if (hasSkins) skMetaFile = st_->catalog.atlasSkins.file;
            }
        }
        if (st_->fetchingCatalog) return;
    }

    if (!haveCatalog && !forceRefresh && !dataDir.empty()) {
        std::string diskCat;
        GunsCatalog parsed;
        if (ReadFileBytes(dataDir / "catalog.json", diskCat) &&
            ParseCatalogJson(diskCat, parsed, nullptr)) {
            std::lock_guard<std::mutex> lk(*mu_);
            st_->catalog = std::move(parsed);
            st_->catalogLoaded = true;
            chMetaFile = st_->catalog.atlasCrosshairs.file;
            snMetaFile = st_->catalog.atlasSniper.file;
            hasSkins = st_->catalog.hasSkins;
            if (hasSkins) skMetaFile = st_->catalog.atlasSkins.file;
            haveCatalog = true;
        }
    }

    if (haveCatalog && !dataDir.empty()) {
        auto tryDiskAtlas = [&](const std::string& rel, bool& haveFlag, std::string& dstB64) {
            if (haveFlag || !IsSafeAssetRelPath(rel)) return;
            std::string raw;
            if (ReadFileBytes(dataDir / rel, raw) &&
                IsValidPngBytes(raw.data(), raw.size(), 4096u, kMaxAtlasBytes)) {
                std::string b64 = Base64Encode(raw.data(), raw.size());
                std::lock_guard<std::mutex> lk(*mu_);
                dstB64 = std::move(b64);
                haveFlag = true;
            }
        };
        tryDiskAtlas(chMetaFile, haveCh, st_->chAtlasB64);
        tryDiskAtlas(snMetaFile, haveSn, st_->snAtlasB64);
        if (hasSkins) {
            tryDiskAtlas(skMetaFile, haveSk, st_->skAtlasB64);
        }
    }

    if (haveCatalog && haveCh && haveSn && (!hasSkins || haveSk)) {
        NotifyStateChanged();
        NotifyAtlasesReady();
        ApplyAllCrosshairs(/*allowDownload=*/true);
        ApplyAllSkins(/*allowDownload=*/true);
        return;
    }

    const std::shared_ptr<std::atomic<bool>> alive = scope_->alive_token();
    auto downloadAtlases = [this, dataDir, alive](bool needCh, std::string chRel,
                                                  bool needSn, std::string snRel,
                                                  bool needSk, std::string skRel) {
        if (alive && !alive->load(std::memory_order_acquire)) return;
        if (!host_.valid() || !scope_ || !mu_ || !st_) return;

        if (!needCh && !needSn && !needSk) {
            {
                std::lock_guard<std::mutex> lk(*mu_);
                st_->fetchingCatalog = false;
                st_->statusText = "База прицелов и скинов готова";
            }
            NotifyStateChanged();
            NotifyAtlasesReady();
            ApplyAllCrosshairs(/*allowDownload=*/true);
            ApplyAllSkins(/*allowDownload=*/true);
            return;
        }

        auto finishCheck = [this, alive]() {
            if (alive && !alive->load(std::memory_order_acquire)) return;
            if (!host_.valid() || !mu_ || !st_) return;
            bool allReady = false;
            {
                std::lock_guard<std::mutex> lk(*mu_);
                allReady = !st_->chAtlasB64.empty() && !st_->snAtlasB64.empty() &&
                           (!st_->catalog.hasSkins || !st_->skAtlasB64.empty());
                if (allReady) {
                    st_->fetchingCatalog = false;
                    st_->statusText = "База прицелов и скинов загружена";
                }
            }
            NotifyStateChanged();
            NotifyAtlasesReady();
            if (allReady) {
                ApplyAllCrosshairs(/*allowDownload=*/true);
                ApplyAllSkins(/*allowDownload=*/true);
            }
        };

        auto fetchOneAtlas = [this, dataDir, alive](std::string rel, char kindChar, const char* label,
                                                    std::function<void()> onDone) {
            scope_->http_get(
                host_,
                BuildAssetUrl(rel),
                [this, dataDir, rel, kindChar, label, onDone, alive](const ws::HttpResponse& resp) {
                    if (alive && !alive->load(std::memory_order_acquire)) return;
                    if (!host_.valid() || !mu_ || !st_) return;

                    if (resp.ok() &&
                        IsValidPngBytes(resp.body.data(), resp.body.size(), 4096u, kMaxAtlasBytes)) {
                        if (!dataDir.empty() && IsSafeAssetRelPath(rel)) WriteFileBytes(dataDir / rel, resp.body);
                        std::string b64 = Base64Encode(resp.body.data(), resp.body.size());
                        std::lock_guard<std::mutex> lk(*mu_);
                        if (kindChar == 'c') st_->chAtlasB64 = std::move(b64);
                        else if (kindChar == 's') st_->snAtlasB64 = std::move(b64);
                        else if (kindChar == 'k') st_->skAtlasB64 = std::move(b64);
                    } else {
                        std::lock_guard<std::mutex> lk(*mu_);
                        st_->fetchingCatalog = false;
                        st_->statusText = std::string("Ошибка загрузки ") + label +
                                          " (HTTP " + std::to_string(resp.status) + ")";
                    }
                    if (onDone) onDone();
                },
                kHttpTimeoutMs);
        };

        if (needCh) fetchOneAtlas(std::move(chRel), 'c', "атласа прицелов", finishCheck);
        if (needSn) fetchOneAtlas(std::move(snRel), 's', "атласа снайперок", finishCheck);
        if (needSk) fetchOneAtlas(std::move(skRel), 'k', "атласа 3D-скинов", finishCheck);
    };

    if (haveCatalog) {
        {
            std::lock_guard<std::mutex> lk(*mu_);
            st_->fetchingCatalog = true;
            st_->statusText = "Загрузка превью...";
        }
        NotifyStateChanged();
        downloadAtlases(!haveCh, chMetaFile, !haveSn, snMetaFile, hasSkins && !haveSk, skMetaFile);
        return;
    }

    {
        std::lock_guard<std::mutex> lk(*mu_);
        st_->fetchingCatalog = true;
        st_->statusText = "Загрузка catalog.json с GitHub...";
    }
    NotifyStateChanged();

    scope_->http_get(
        host_,
        BuildAssetUrl("catalog.json"),
        [this, dataDir, downloadAtlases, alive](const ws::HttpResponse& resp) {
            if (alive && !alive->load(std::memory_order_acquire)) return;
            if (!host_.valid() || !mu_ || !st_) return;

            GunsCatalog parsed;
            std::string parseErr;
            if (!resp.ok() || !ParseCatalogJson(resp.body, parsed, &parseErr)) {
                {
                    std::lock_guard<std::mutex> lk(*mu_);
                    st_->fetchingCatalog = false;
                    st_->statusText = !resp.ok()
                                          ? ("Не удалось скачать catalog.json (HTTP " + std::to_string(resp.status) + ")")
                                          : ("Ошибка catalog.json: " + parseErr);
                }
                NotifyStateChanged();
                return;
            }
            if (!dataDir.empty()) {
                WriteFileBytes(dataDir / "catalog.json", resp.body);
            }

            std::string chRel = parsed.atlasCrosshairs.file;
            std::string snRel = parsed.atlasSniper.file;
            std::string skRel = parsed.hasSkins ? parsed.atlasSkins.file : std::string();
            const bool catalogHasSkins = parsed.hasSkins;
            bool needCh = true;
            bool needSn = true;
            bool needSk = false;
            {
                std::lock_guard<std::mutex> lk(*mu_);
                st_->catalog = std::move(parsed);
                st_->catalogLoaded = true;
                st_->catSentToJs = false;
                st_->statusText = "Загрузка атласов превью...";
                needCh = st_->chAtlasB64.empty();
                needSn = st_->snAtlasB64.empty();
                needSk = catalogHasSkins && st_->skAtlasB64.empty();
            }
            NotifyStateChanged();
            downloadAtlases(needCh, std::move(chRel),
                            needSn, std::move(snRel),
                            needSk, std::move(skRel));
        },
        kHttpTimeoutMs);
}

} // namespace wsguns
