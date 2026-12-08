#pragma once
// Загрузка каталога/атласов/PNG с GitHub и применение прицелов и 3D-скинов.
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>

#include "rh_workshop_sdk.hpp"
#include "runtime/guns_state.hpp"

namespace wsguns {

class AssetLoader {
public:
    static constexpr uint32_t kHttpTimeoutMs = 15000u;

    void Configure(ws::Host host,
                   ws::Scope* scope,
                   std::mutex* mu,
                   GunPackState* state,
                   std::function<void()> onStateChanged,
                   std::function<void()> onAtlasesReady);
    void Reset();

    void ApplyAllCrosshairs(bool allowDownload);
    void ApplyAllSkins(bool allowDownload);
    void ApplySlot(const SlotApplyReq& req, bool allowDownload);
    void ApplySkin(const SkinApplyReq& req, bool allowDownload);
    void EnsureAssetsLoaded(bool forceRefresh);

private:
    bool ApplyPngSpec(uint32_t sdkSlot, const std::string& weaponId, int sizePx, const std::string& pngBytes) const;
    bool ApplySkinPng(const std::string& weaponName, const std::string& pngBytes) const;

    void NotifyStateChanged() const;
    void NotifyAtlasesReady() const;

    ws::Host host_;
    ws::Scope* scope_ = nullptr;
    std::mutex* mu_ = nullptr;
    GunPackState* st_ = nullptr;
    std::function<void()> onStateChanged_;
    std::function<void()> onAtlasesReady_;
};

} // namespace wsguns
