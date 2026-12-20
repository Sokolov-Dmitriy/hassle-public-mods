#pragma once
// Жизненный цикл и подписки мода sokolovds.speedometers.
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>

#include "core/cluster_logic.hpp"
#include "rh_workshop_sdk.hpp"

namespace bmwcsl {

class ClusterPlugin {
public:
    uint32_t Init(ws::Host host);
    void Shutdown();

private:
    void LoadSettingsLocked();
    void SyncUi(bool forceEval);
    void OnVehicleEvent(uint32_t reason, const WsVehicleState& st);
    void OnSettingsEvent(std::string_view controlId, double value);
    void OnLifecycleEvent(uint32_t event, std::string_view payload);
    void ScheduleDelayedPageHide(uint64_t gen);
    void OnDelayedPageHide(uint64_t gen);

    ws::Host host_;
    ws::Scope scope_;
    mutable std::mutex mu_;
    ClusterSettings settings_;
    TelemetrySnapshot lastVeh_;
    std::string lastLoggedThemeKey_;
    bool pageRegistered_ = false;
    bool pageShown_ = false;
    bool pageHostShown_ = false;
    uint64_t hideGen_ = 0;
};

} // namespace bmwcsl
