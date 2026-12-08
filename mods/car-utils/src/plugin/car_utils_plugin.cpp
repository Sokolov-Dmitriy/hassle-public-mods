#include "plugin/car_utils_plugin.hpp"

#include <chrono>
#include <string>

namespace wscarutils {
namespace {

constexpr std::string_view kAllowedRemCmd = "/rem";

uint64_t SteadyNowMs()
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

const char* ActionName(uint32_t action)
{
    switch (action) {
        case WS_VEH_ACT_TOGGLE_BELT: return "TOGGLE_BELT";
        case WS_VEH_ACT_TOGGLE_LOCK: return "TOGGLE_LOCK";
        case WS_VEH_ACT_TOGGLE_KEY: return "TOGGLE_KEY";
        case WS_VEH_ACT_TOGGLE_ENGINE: return "TOGGLE_ENGINE";
        case WS_VEH_ACT_TOGGLE_LIGHTS: return "TOGGLE_LIGHTS";
        default: return "UNKNOWN";
    }
}

const char* FuelName(uint32_t fuelType)
{
    switch (fuelType) {
        case WS_VEH_FUEL_92: return "AI-92";
        case WS_VEH_FUEL_95: return "AI-95";
        case WS_VEH_FUEL_98: return "AI-98";
        case WS_VEH_FUEL_DT: return "DT";
        case WS_VEH_FUEL_ELECTRO: return "ELECTRO";
        default: return "AUTO";
    }
}

} // namespace

CarUtilsPlugin::CarUtilsPlugin(ClockFn clockFn)
    : clockFn_(clockFn ? std::move(clockFn) : ClockFn(&SteadyNowMs))
{}

uint64_t CarUtilsPlugin::NowMs() const
{
    return clockFn_ ? clockFn_() : SteadyNowMs();
}

void CarUtilsPlugin::TryDispatchWork()
{
    if (!host_.valid()) return;

    const uint64_t now = NowMs();
    RefuelCommand refuelCmd{};
    ActionCommand actionCmd{};
    std::string learnedSerialized;
    bool saveLearned = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (ctrl_.TakeLearnedFuelsDirty()) {
            learnedSerialized = ctrl_.SerializeLearnedFuels();
            saveLearned = true;
        }
        refuelCmd = ctrl_.PollRefuel(now);
        actionCmd = ctrl_.PollActionCommand(now);
        hasPendingWork_.store(ctrl_.HasPendingWork(), std::memory_order_release);
    }

    if (saveLearned) {
        host_.prefs_set_str(kPrefLearnedFuels, learnedSerialized);
        host_.log_info("car-utils: saved learned_fuels=" + learnedSerialized);
    }

    if (refuelCmd.trigger) {
        const uint32_t rc = host_.vehicle_refuel(refuelCmd.fuelType, refuelCmd.fillPercent);
        const std::string msg =
            std::string("car-utils: vehicle_refuel(fuel=") + FuelName(refuelCmd.fuelType) +
            ", pct=" + std::to_string(refuelCmd.fillPercent) + ") -> rc=" + std::to_string(rc);
        host_.log(rc == WS_OK ? WS_LOG_INFO : WS_LOG_WARN, msg);
    }

    if (actionCmd.sendRemCommand) {
        constexpr std::string_view cmd = kAllowedRemCmd;
        uint32_t rc = WS_ERR_UNSUPPORTED;
        if (cmd == kAllowedRemCmd) {
            rc = host_.send_command(cmd);
        }
        if (rc != WS_ERR_UNSUPPORTED) {
            host_.log(rc == WS_OK ? WS_LOG_INFO : WS_LOG_WARN,
                      "car-utils: send_command(/rem) -> rc=" + std::to_string(rc));
        } else {
            const uint32_t actRc = host_.vehicle_action(WS_VEH_ACT_TOGGLE_BELT);
            host_.log(actRc == WS_OK ? WS_LOG_INFO : WS_LOG_WARN,
                      "car-utils: vehicle_action(TOGGLE_BELT) -> rc=" + std::to_string(actRc));
        }
    } else if (actionCmd.vehicleAction != 0u) {
        const uint32_t rc = host_.vehicle_action(actionCmd.vehicleAction);
        const std::string msg =
            std::string("car-utils: vehicle_action(") + ActionName(actionCmd.vehicleAction) +
            ") -> rc=" + std::to_string(rc);
        host_.log(rc == WS_OK ? WS_LOG_INFO : WS_LOG_WARN, msg);
    }
}

void CarUtilsPlugin::OnVehicleEvent(uint32_t reason, const WsVehicleState& state)
{
    const uint64_t now = NowMs();
    {
        std::lock_guard<std::mutex> lk(mu_);
        ctrl_.OnVehicleEvent(reason, state, now);
        hasPendingWork_.store(ctrl_.HasPendingWork(), std::memory_order_release);
    }

    if (host_.valid()) {
        if (reason == WS_VEH_EV_ENTER || reason == WS_VEH_EV_SEAT_CHANGE) {
            const std::string msg =
                std::string("car-utils: ") +
                (reason == WS_VEH_EV_ENTER ? "enter" : "seat_change") +
                " (driver=" + std::to_string(state.is_driver) +
                ", type=" + std::to_string(state.vehicle_type) +
                ", model=" + std::to_string(state.model_id) +
                ", fuel=" + std::to_string(state.fuel_type) +
                ", speed=" + std::to_string(static_cast<int>(state.speed_kmh)) +
                ", belt=" + std::to_string(state.belt_on) +
                ", locked=" + std::to_string(state.doors_locked) +
                ", engine=" + std::to_string(state.engine_on) +
                ", alarm=" + std::to_string(state.has_alarm) +
                ", src=" + std::to_string(state.source_flags) + ")";
            host_.log_info(msg);
        } else if (reason == WS_VEH_EV_FUEL_UI && state.fuel_ui_state == WS_FUEL_STATE_OPEN) {
            const std::string msg =
                "car-utils: fuel UI open (station=" + std::to_string(state.fuel_station_type) +
                ", model=" + std::to_string(state.model_id) +
                ", modelFuel=" + std::to_string(state.fuel_type) +
                ", tank=" + std::to_string(static_cast<int>(state.fuel_ui_tank)) +
                "/" + std::to_string(static_cast<int>(state.fuel_ui_max_tank)) + ")";
            host_.log_info(msg);
        }
    }

    TryDispatchWork();
}

void CarUtilsPlugin::OnChatLine(std::string_view line)
{
    const uint64_t now = NowMs();
    std::lock_guard<std::mutex> lk(mu_);
    ctrl_.OnChatLine(line, now);
    hasPendingWork_.store(ctrl_.HasPendingWork(), std::memory_order_release);
}

void CarUtilsPlugin::OnTick()
{
    if (!hasPendingWork_.load(std::memory_order_acquire)) return;
    TryDispatchWork();
}

void CarUtilsPlugin::OnSettingsEvent(std::string_view controlId, double value)
{
    if (!host_.valid()) return;

    const bool enabled = (value != 0.0);
    std::string_view prefKey;

    {
        std::lock_guard<std::mutex> lk(mu_);
        if (controlId == kCtrlAutoBelt) {
            ctrl_.SetAutoBelt(enabled);
            prefKey = kPrefAutoBelt;
        } else if (controlId == kCtrlAutoLock) {
            ctrl_.SetAutoLock(enabled);
            prefKey = kPrefAutoLock;
        } else if (controlId == kCtrlAutoEngine) {
            ctrl_.SetAutoEngine(enabled);
            prefKey = kPrefAutoEngine;
        } else if (controlId == kCtrlAutoLockPassenger) {
            ctrl_.SetAutoLockPassenger(enabled);
            prefKey = kPrefAutoLockPassenger;
        } else if (controlId == kCtrlAutoRefuel) {
            ctrl_.SetAutoRefuel(enabled);
            prefKey = kPrefAutoRefuel;
        }
        hasPendingWork_.store(ctrl_.HasPendingWork(), std::memory_order_release);
    }

    if (!prefKey.empty()) {
        host_.prefs_set_bool(prefKey, enabled);
    }
}

void CarUtilsPlugin::OnSessionEnd(uint32_t event)
{
    if (event != WS_EV_SESSION_END) return;
    std::lock_guard<std::mutex> lk(mu_);
    ctrl_.OnSessionEnd();
    hasPendingWork_.store(false, std::memory_order_release);
}

uint32_t CarUtilsPlugin::Init(ws::Host host)
{
    Shutdown();

    if (!host.check_abi()) {
        return WS_ERR_ARGUMENT;
    }

    Config cfg{};
    cfg.autoBelt = host.prefs_get_bool(kPrefAutoBelt, cfg.autoBelt);
    cfg.autoLock = host.prefs_get_bool(kPrefAutoLock, cfg.autoLock);
    cfg.autoEngine = host.prefs_get_bool(kPrefAutoEngine, cfg.autoEngine);
    cfg.autoLockPassenger = host.prefs_get_bool(kPrefAutoLockPassenger, cfg.autoLockPassenger);
    cfg.autoRefuel = host.prefs_get_bool(kPrefAutoRefuel, cfg.autoRefuel);

    const std::string learnedBuf = host.prefs_get_str_or(kPrefLearnedFuels, "");

    {
        std::lock_guard<std::mutex> lk(mu_);
        ctrl_ = CarUtilsController{};
        ctrl_.SetConfig(cfg);
        if (!learnedBuf.empty()) {
            ctrl_.LoadLearnedFuels(learnedBuf);
        }
        hasPendingWork_.store(false, std::memory_order_release);
    }

    scope_.rearm();
    host_ = host;

    host_.settings_add_toggle(kCtrlAutoBelt, "Авторемень", cfg.autoBelt);
    host_.settings_add_toggle(kCtrlAutoLock, "Автозакрытие дверей", cfg.autoLock);
    host_.settings_add_toggle(kCtrlAutoEngine, "Автозапуск двигателя", cfg.autoEngine);
    host_.settings_add_toggle(kCtrlAutoLockPassenger, "Закрывать двери на пассажирском", cfg.autoLockPassenger);
    host_.settings_add_toggle(kCtrlAutoRefuel, "Автозаправка на АЗС (полный бак)", cfg.autoRefuel);

    scope_ += host_.settings_on_event([this](std::string_view cid, double val) {
        OnSettingsEvent(cid, val);
    });

    ws::Subscription vehSub = host_.vehicle_subscribe([this](uint32_t reason, const WsVehicleState& st) {
        OnVehicleEvent(reason, st);
    });
    if (!vehSub) {
        const uint32_t err = vehSub.error();
        host_.log_error("car-utils: vehicle_subscribe failed rc=" + std::to_string(err));
        Shutdown();
        return err;
    }
    scope_ += std::move(vehSub);

    ws::Subscription chatSub = host_.chat_subscribe([this](std::string_view line) { OnChatLine(line); });
    if (!chatSub) {
        host_.log_warn("car-utils: chat_subscribe failed rc=" + std::to_string(chatSub.error()));
    } else {
        scope_ += std::move(chatSub);
    }

    ws::Subscription sesSub = host_.event_subscribe(WS_EV_SESSION_END, [this](uint32_t ev, std::string_view) {
        OnSessionEnd(ev);
    });
    if (!sesSub) {
        const uint32_t err = sesSub.error();
        host_.log_error("car-utils: event_subscribe(WS_EV_SESSION_END) failed rc=" + std::to_string(err));
        Shutdown();
        return err;
    }
    scope_ += std::move(sesSub);

    ws::Subscription timerSub = host_.task_timer(1000u, [this]() { OnTick(); });
    if (!timerSub) {
        const uint32_t err = timerSub.error();
        host_.log_error("car-utils: task_timer failed rc=" + std::to_string(err));
        Shutdown();
        return err;
    }
    scope_ += std::move(timerSub);

    host_.log_info("car-utils: initialized (vehicle API)");
    return WS_OK;
}

void CarUtilsPlugin::Shutdown()
{
    scope_.reset();
    hasPendingWork_.store(false, std::memory_order_release);
    host_ = ws::Host{};
}

} // namespace wscarutils
