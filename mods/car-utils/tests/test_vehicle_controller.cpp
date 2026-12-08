#include <doctest/doctest.h>

#include "core/vehicle_controller.hpp"

namespace {

using wscarutils::ActionCommand;
using wscarutils::CarUtilsController;
using wscarutils::Config;
using wscarutils::IsBeltAndLockApplicable;
using wscarutils::IsFuelMismatchChat;

WsVehicleState MakeState(bool inVehicle,
                         bool isDriver,
                         uint32_t vehicleType = WS_VEH_TYPE_AUTOMOBILE,
                         uint32_t sourceFlags = WS_VEH_SRC_HUD | WS_VEH_SRC_UE5,
                         bool beltOn = false,
                         bool doorsLocked = false,
                         bool engineOn = false,
                         bool hasAlarm = false,
                         float speedKmh = 0.0f)
{
    WsVehicleState s{};
    s.struct_size = static_cast<uint32_t>(sizeof(WsVehicleState));
    s.source_flags = sourceFlags;
    s.in_vehicle = inVehicle ? 1u : 0u;
    s.is_driver = isDriver ? 1u : 0u;
    s.vehicle_type = vehicleType;
    s.belt_on = beltOn ? 1u : 0u;
    s.doors_locked = doorsLocked ? 1u : 0u;
    s.engine_on = engineOn ? 1u : 0u;
    s.has_alarm = hasAlarm ? 1u : 0u;
    s.speed_kmh = speedKmh;
    return s;
}

} // namespace

TEST_CASE("IsBeltAndLockApplicable excludes bikes and BMX only")
{
    CHECK(IsBeltAndLockApplicable(WS_VEH_TYPE_UNKNOWN));
    CHECK(IsBeltAndLockApplicable(WS_VEH_TYPE_AUTOMOBILE));
    CHECK(IsBeltAndLockApplicable(WS_VEH_TYPE_QUAD));
    CHECK(IsBeltAndLockApplicable(WS_VEH_TYPE_HELICOPTER));
    CHECK_FALSE(IsBeltAndLockApplicable(WS_VEH_TYPE_BIKE));
    CHECK_FALSE(IsBeltAndLockApplicable(WS_VEH_TYPE_BMX));
}

TEST_CASE("Driver full flow: belt then lock then engine with 1s spacing")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = true;
    cfg.autoLock = true;
    cfg.autoEngine = true;
    ctrl.SetConfig(cfg);

    const WsVehicleState enterSt = MakeState(true, true);
    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, enterSt, 1000u);
    CHECK(ctrl.IsInVehicle());
    CHECK(ctrl.IsDriver());
    CHECK(ctrl.HasPendingWork());

    CHECK(ctrl.PollAction(1500u) == 0u);
    CHECK(ctrl.PollAction(1999u) == 0u);

    const ActionCommand cmd1 = ctrl.PollActionCommand(2000u);
    CHECK(cmd1.vehicleAction == WS_VEH_ACT_TOGGLE_BELT);
    CHECK_FALSE(cmd1.sendRemCommand);
    CHECK(ctrl.BeltAttempts() == 1u);
    CHECK(ctrl.PollAction(2500u) == 0u);

    ctrl.OnVehicleEvent(WS_VEH_EV_UPDATE, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD, true, false, false), 2600u);
    CHECK(ctrl.PollAction(3000u) == WS_VEH_ACT_TOGGLE_LOCK);
    CHECK(ctrl.PollAction(3500u) == 0u);

    CHECK(ctrl.PollAction(4000u) == WS_VEH_ACT_TOGGLE_ENGINE);
    CHECK_FALSE(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(6000u) == 0u);
}

TEST_CASE("Belt retries via /rem when HUD confirms not buckled, then stops and respects manual unbuckle")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = true;
    cfg.autoLock = false;
    cfg.autoEngine = false;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD), 1000u);
    ActionCommand cmd = ctrl.PollActionCommand(2000u);
    CHECK(cmd.vehicleAction == WS_VEH_ACT_TOGGLE_BELT);
    CHECK_FALSE(cmd.sendRemCommand);
    CHECK(ctrl.BeltAttempts() == 1u);

    CHECK(ctrl.PollActionCommand(3499u).vehicleAction == 0u);
    CHECK_FALSE(ctrl.PollActionCommand(3499u).sendRemCommand);

    cmd = ctrl.PollActionCommand(3500u);
    CHECK(cmd.sendRemCommand);
    CHECK(cmd.vehicleAction == 0u);
    CHECK(ctrl.BeltAttempts() == 2u);
    CHECK_FALSE(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(8000u) == 0u);

    ctrl.OnVehicleEvent(WS_VEH_EV_EXIT, MakeState(false, false), 9000u);
    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD), 10000u);
    CHECK(ctrl.PollActionCommand(11000u).vehicleAction == WS_VEH_ACT_TOGGLE_BELT);
    ctrl.OnVehicleEvent(WS_VEH_EV_UPDATE, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD, true, false, false), 11200u);
    ctrl.OnVehicleEvent(WS_VEH_EV_UPDATE, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD, false, false, false), 11500u);
    CHECK_FALSE(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(15000u) == 0u);
}

TEST_CASE("Belt in moving vehicle uses /rem with 4s retry cooldown and retries once on stop")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = true;
    cfg.autoLock = false;
    cfg.autoEngine = false;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(
        WS_VEH_EV_ENTER,
        MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD | WS_VEH_SRC_UE5, false, false, false, false, 35.0f),
        1000u);

    ActionCommand cmd = ctrl.PollActionCommand(2000u);
    CHECK(cmd.sendRemCommand);
    CHECK(cmd.vehicleAction == 0u);
    CHECK(ctrl.BeltAttempts() == 1u);

    CHECK_FALSE(ctrl.PollActionCommand(3500u).sendRemCommand);
    CHECK_FALSE(ctrl.PollActionCommand(5999u).sendRemCommand);

    cmd = ctrl.PollActionCommand(6000u);
    CHECK(cmd.sendRemCommand);
    CHECK(ctrl.BeltAttempts() == 2u);
    CHECK(ctrl.HasPendingWork());

    CHECK(ctrl.PollActionCommand(11000u).vehicleAction == 0u);
    CHECK_FALSE(ctrl.PollActionCommand(11000u).sendRemCommand);

    ctrl.OnVehicleEvent(
        WS_VEH_EV_UPDATE,
        MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD | WS_VEH_SRC_UE5, false, false, false, false, 0.0f),
        11500u);
    cmd = ctrl.PollActionCommand(12000u);
    CHECK(cmd.vehicleAction == WS_VEH_ACT_TOGGLE_BELT);
    CHECK_FALSE(cmd.sendRemCommand);
    CHECK(ctrl.BeltAttempts() == 3u);
    CHECK_FALSE(ctrl.HasPendingWork());
}

TEST_CASE("Already buckled/locked/running from HUD skips actions")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = true;
    cfg.autoLock = true;
    cfg.autoEngine = true;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD, true, true, true), 1000u);
    CHECK_FALSE(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(5000u) == 0u);
}

TEST_CASE("Alarm skips locking before enter and cancels pending lock on update")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = true;
    cfg.autoLock = true;
    cfg.autoEngine = true;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD, false, false, false, true), 1000u);
    CHECK(ctrl.HasAlarm());
    CHECK(ctrl.PollAction(2000u) == WS_VEH_ACT_TOGGLE_BELT);
    ctrl.OnVehicleEvent(WS_VEH_EV_UPDATE, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD, true, false, false, true), 2500u);
    CHECK(ctrl.PollAction(3000u) == WS_VEH_ACT_TOGGLE_ENGINE);
    CHECK_FALSE(ctrl.HasPendingWork());

    ctrl.OnVehicleEvent(WS_VEH_EV_EXIT, MakeState(false, false), 4000u);
    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD, true, false, false, false), 5000u);
    ctrl.OnVehicleEvent(WS_VEH_EV_UPDATE, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD, true, false, false, true), 5500u);
    CHECK(ctrl.PollAction(6000u) == WS_VEH_ACT_TOGGLE_ENGINE);
    CHECK_FALSE(ctrl.HasPendingWork());
}

TEST_CASE("Passenger seat (UE5 only): belt works; lock follows autoLockPassenger; engine never starts")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = true;
    cfg.autoLock = true;
    cfg.autoEngine = true;
    cfg.autoLockPassenger = false;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, false, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_UE5), 1000u);
    CHECK(ctrl.PollAction(2000u) == WS_VEH_ACT_TOGGLE_BELT);
    CHECK_FALSE(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(5000u) == 0u);

    ctrl.SetAutoLockPassenger(true);
    CHECK(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(5000u) == WS_VEH_ACT_TOGGLE_LOCK);
    CHECK_FALSE(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(7000u) == 0u);
}

TEST_CASE("Bike and BMX skip belt and lock (immediate and late UE5 update)")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = true;
    cfg.autoLock = true;
    cfg.autoEngine = true;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true, WS_VEH_TYPE_BIKE, WS_VEH_SRC_HUD | WS_VEH_SRC_UE5), 1000u);
    CHECK(ctrl.PollAction(2000u) == WS_VEH_ACT_TOGGLE_ENGINE);
    CHECK_FALSE(ctrl.HasPendingWork());

    ctrl.OnVehicleEvent(WS_VEH_EV_EXIT, MakeState(false, false), 3000u);
    ctrl.SetAutoEngine(false);
    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true, WS_VEH_TYPE_UNKNOWN, WS_VEH_SRC_HUD), 4000u);
    CHECK(ctrl.HasPendingWork());
    ctrl.OnVehicleEvent(WS_VEH_EV_UPDATE, MakeState(true, true, WS_VEH_TYPE_BMX, WS_VEH_SRC_HUD | WS_VEH_SRC_UE5), 4200u);
    CHECK_FALSE(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(5000u) == 0u);
}

TEST_CASE("Passenger upgrade to driver triggers lock and engine")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = true;
    cfg.autoLock = true;
    cfg.autoEngine = true;
    cfg.autoLockPassenger = false;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, false, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_UE5), 1000u);
    CHECK(ctrl.PollAction(2000u) == WS_VEH_ACT_TOGGLE_BELT);
    CHECK_FALSE(ctrl.HasPendingWork());

    ctrl.OnVehicleEvent(WS_VEH_EV_SEAT_CHANGE, MakeState(true, true, WS_VEH_TYPE_AUTOMOBILE, WS_VEH_SRC_HUD | WS_VEH_SRC_UE5, true, false, false), 2500u);
    CHECK(ctrl.IsDriver());
    CHECK(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(3000u) == WS_VEH_ACT_TOGGLE_LOCK);
    CHECK(ctrl.PollAction(4000u) == WS_VEH_ACT_TOGGLE_ENGINE);
    CHECK_FALSE(ctrl.HasPendingWork());
}

TEST_CASE("Session end resets state and disabled toggles emit nothing")
{
    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = false;
    cfg.autoLock = false;
    cfg.autoEngine = false;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true), 1000u);
    CHECK_FALSE(ctrl.HasPendingWork());
    CHECK(ctrl.PollAction(3000u) == 0u);

    ctrl.SetAutoBelt(true);
    ctrl.OnVehicleEvent(WS_VEH_EV_EXIT, MakeState(false, false), 4000u);
    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true), 5000u);
    CHECK(ctrl.HasPendingWork());
    ctrl.OnSessionEnd();
    CHECK_FALSE(ctrl.IsInVehicle());
    CHECK(ctrl.PollAction(7000u) == 0u);
}

TEST_CASE("Auto-refuel learns correct fuel on rejection, handles unknown models, electro, full tank")
{
    CHECK(IsFuelMismatchChat("Данный вид топлива не подходит!"));
    CHECK(IsFuelMismatchChat("ОШИБКА: ТИП ТОПЛИВА НЕ ПОДХОДИТ"));
    CHECK_FALSE(IsFuelMismatchChat("Вы успешно заправили транспорт"));

    CarUtilsController ctrl;
    Config cfg{};
    cfg.autoBelt = false;
    cfg.autoLock = false;
    cfg.autoRefuel = true;
    ctrl.SetConfig(cfg);

    ctrl.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true), 1000u);
    WsVehicleState st = MakeState(true, true);
    st.model_id = 15108;
    st.fuel_type = WS_VEH_FUEL_95;
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    st.fuel_station_type = WS_FUEL_STATION_PETROL;
    st.fuel_ui_tank = 13.0f;
    st.fuel_ui_max_tank = 65.0f;
    ctrl.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 1500u);
    CHECK(ctrl.IsInVehicle());

    auto cmd = ctrl.PollRefuel(1500u);
    CHECK(cmd.trigger);
    CHECK(cmd.fuelType == WS_VEH_FUEL_95);
    CHECK(cmd.fillPercent == 100u);

    st.fuel_ui_state = WS_FUEL_STATE_FILLING;
    ctrl.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 1600u);
    CHECK_FALSE(ctrl.PollRefuel(1600u).trigger);

    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    ctrl.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 1800u);
    CHECK(ctrl.HasPendingWork());
    CHECK_FALSE(ctrl.PollRefuel(2399u).trigger);
    cmd = ctrl.PollRefuel(2400u);
    CHECK(cmd.trigger);
    CHECK(cmd.fuelType == WS_VEH_FUEL_98);

    st.fuel_ui_state = WS_FUEL_STATE_FINISHED;
    ctrl.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 3000u);
    CHECK(ctrl.TakeLearnedFuelsDirty());
    CHECK(ctrl.GetLearnedFuel(15108) == WS_VEH_FUEL_98);
    CHECK(ctrl.SerializeLearnedFuels() == "15108:3");

    st.fuel_ui_state = WS_FUEL_STATE_CLOSED;
    ctrl.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 3500u);

    CarUtilsController ctrl2;
    ctrl2.SetConfig(cfg);
    ctrl2.LoadLearnedFuels("15108:3");
    ctrl2.OnVehicleEvent(WS_VEH_EV_ENTER, MakeState(true, true), 4000u);
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 4100u);
    cmd = ctrl2.PollRefuel(4100u);
    CHECK(cmd.trigger);
    CHECK(cmd.fuelType == WS_VEH_FUEL_98);

    st.fuel_ui_state = WS_FUEL_STATE_CLOSED;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 4500u);
    ctrl2.OnChatLine("Данный вид топлива не подходит!", 4600u);
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 5000u);
    cmd = ctrl2.PollRefuel(5000u);
    CHECK(cmd.trigger);
    CHECK(cmd.fuelType == WS_VEH_FUEL_95);

    st.fuel_ui_state = WS_FUEL_STATE_CLOSED;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 5200u);

    st.model_id = 17500;
    st.fuel_type = WS_VEH_FUEL_UNKNOWN;
    st.fuel_ui_tank = 10.0f;
    st.fuel_ui_max_tank = 60.0f;
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 6000u);
    cmd = ctrl2.PollRefuel(6000u);
    CHECK(cmd.trigger);
    CHECK(cmd.fuelType == WS_VEH_FUEL_95);

    st.fuel_ui_state = WS_FUEL_STATE_CLOSED;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 6200u);
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    st.fuel_station_type = WS_FUEL_STATION_ELECTRO;
    st.fuel_ui_tank = 40.0f;
    st.fuel_ui_max_tank = 100.0f;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 6500u);
    cmd = ctrl2.PollRefuel(6500u);
    CHECK(cmd.trigger);
    CHECK(cmd.fuelType == WS_VEH_FUEL_ELECTRO);

    st.fuel_ui_state = WS_FUEL_STATE_CLOSED;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 6800u);
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    st.fuel_station_type = WS_FUEL_STATION_PETROL;
    st.fuel_ui_tank = 60.0f;
    st.fuel_ui_max_tank = 60.0f;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 7000u);
    CHECK_FALSE(ctrl2.PollRefuel(7000u).trigger);

    ctrl2.SetAutoRefuel(false);
    st.fuel_ui_state = WS_FUEL_STATE_CLOSED;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 7200u);
    st.fuel_ui_tank = 10.0f;
    st.fuel_type = WS_VEH_FUEL_92;
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    ctrl2.OnVehicleEvent(WS_VEH_EV_FUEL_UI, st, 7500u);
    CHECK_FALSE(ctrl2.PollRefuel(7500u).trigger);
}
