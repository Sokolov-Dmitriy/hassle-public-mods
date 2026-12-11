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
    bool RegisteredSettings(ClockSettings& out) const;
    void MountAndInitClock() const;
    void ApplyClockHud() const;

    void SetEnabled(bool enabled);
    void SetSize(double rawSize);
    void SetStyle(ClockStyle style);
    void SetPos(ClockPos pos);
    void SetHideWithHud(bool hideWithHud);

    void OnSettingsEvent(std::string_view controlId, double value);
    void OnLifecycleEvent(uint32_t event, std::string_view payload);

    ws::Host host_;
    ws::Scope scope_;
    mutable std::mutex mu_;
    ClockSettings settings_;
    bool pageRegistered_ = false;
};

} // namespace wsclock
