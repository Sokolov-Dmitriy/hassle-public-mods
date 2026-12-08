#pragma once
// Жизненный цикл и интеграция с хостом для sokolovds.car-utils.
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string_view>

#include "core/vehicle_controller.hpp"
#include "rh_workshop_sdk.hpp"

namespace wscarutils {

class CarUtilsPlugin {
public:
    using ClockFn = std::function<uint64_t()>;

    explicit CarUtilsPlugin(ClockFn clockFn = nullptr);

    uint32_t Init(ws::Host host);
    void Shutdown();

private:
    uint64_t NowMs() const;
    void TryDispatchWork();
    void OnVehicleEvent(uint32_t reason, const WsVehicleState& state);
    void OnChatLine(std::string_view line);
    void OnTick();
    void OnSettingsEvent(std::string_view controlId, double value);
    void OnSessionEnd(uint32_t event);

    ClockFn clockFn_;
    ws::Host host_;
    ws::Scope scope_;
    std::atomic<bool> hasPendingWork_{false};
    std::mutex mu_;
    CarUtilsController ctrl_;
};

} // namespace wscarutils
