#pragma once
// Жизненный цикл и интеграция с SDK для мода sokolovds.weapon-wheel.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string_view>

#include "core/wheel_logic.hpp"
#include "rh_workshop_sdk.hpp"

namespace wswheel {

class WheelPlugin {
public:
    uint32_t Init(ws::Host host);
    void Shutdown();

private:
    void RegisterSettings();
    void RegisterHotkeyLocked();
    void EnsureMounted();
    void OpenWheel(bool fromScroll = false);
    void RefreshFromScroll();
    void CloseWheel(bool applySelection);
    void PushStateToUiLocked(const WsWeaponState& st);
    void PushPrefsToUi();
    void ScheduleRefreshTick(std::shared_ptr<std::atomic<bool>> generationAlive);
    void OnRefreshTickOnMain(std::shared_ptr<std::atomic<bool>> generationAlive);

    bool OnHotkeyEvent(uint32_t keyCode, uint32_t mods, uint32_t eventKind);
    void OnPageMessage(std::string_view event, std::string_view payload);
    void OnLifecycleEvent(uint32_t event, std::string_view payload);
    void OnSettingNumber(std::string_view controlId, double value);
    void OnSettingString(std::string_view controlId, std::string_view value);

    ws::Host host_;
    ws::Scope scope_;
    ws::Subscription hotkeySub_;
    mutable std::mutex mu_;
    WheelSettings settings_;
    bool pageRegistered_ = false;
    bool pageShown_ = false;
    bool jsInjected_ = false;
    bool wheelOpen_ = false;
    bool openedByScroll_ = false;
    int hoveredSlot_ = -1;
    int lastActiveSlot_ = -1;
    std::chrono::steady_clock::time_point ignoreScrollUntil_{};
    std::shared_ptr<std::atomic<bool>> refreshAlive_;
};

} // namespace wswheel
