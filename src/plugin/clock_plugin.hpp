#pragma once
// Жизненный цикл и управление HUD/настройками плагина sokolovds.clock.
#include <cstdint>
#include <mutex>
#include <string_view>

#include "core/clock_logic.hpp"
#include "rh_workshop_sdk.hpp"

namespace wsclock {

class ClockPlugin {
public:
    uint32_t Init(ws::Host host);
    void Shutdown();

private:
    ClockSettings Snapshot() const;

    void MountAndInitClock() const;
    void ApplyClockHud() const;
    void ApplySettingsModal() const;
    void ShowSettingsModal();
    void HideSettingsModal();

    void SetEnabled(bool enabled, bool syncSettings);
    void SetSize(double rawSize, bool syncSettings);
    void SetStyle(ClockStyle style);
    void SetPos(ClockPos pos);
    void SetHideWithHud(bool hideWithHud, bool syncSettings);

    void OnSettingsEvent(std::string_view controlId, double value);
    void OnPageEvent(std::string_view pageId, std::string_view event, std::string_view payload);
    void OnCmdSettings();
    void OnLifecycleEvent(uint32_t event, std::string_view payload);

    ws::Host host_;
    ws::Scope scope_;
    mutable std::mutex mu_;
    ClockSettings settings_;
    bool pageRegistered_ = false;
    bool settingsPageRegistered_ = false;
    bool settingsOpen_ = false;
};

} // namespace wsclock
