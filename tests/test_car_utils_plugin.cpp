#include <doctest/doctest.h>

#include "fake_host.hpp"
#include "plugin/car_utils_plugin.hpp"

TEST_CASE("CarUtilsPlugin runs belt, lock, engine and refuel via ws::Host and ws::Scope")
{
    uint64_t nowMs = 1000u;
    testutil::FakeHost fh;
    fh.numPrefs[wscarutils::kPrefAutoEngine] = 1.0;
    fh.strPrefs[wscarutils::kPrefLearnedFuels] = "15108:3";

    wscarutils::CarUtilsPlugin plugin([&nowMs]() { return nowMs; });
    REQUIRE(plugin.Init(fh.host()) == WS_OK);

    CHECK(fh.settings[wscarutils::kCtrlAutoBelt] == 1.0);
    CHECK(fh.settings[wscarutils::kCtrlAutoEngine] == 1.0);
    CHECK(fh.activeHandles.size() == 4u);

    // Enter vehicle while stationary -> after 1s toggles belt, then lock, then engine
    WsVehicleState st{};
    st.struct_size = sizeof(WsVehicleState);
    st.source_flags = WS_VEH_SRC_HUD | WS_VEH_SRC_UE5;
    st.vehicle_type = WS_VEH_TYPE_AUTOMOBILE;
    st.in_vehicle = 1u;
    st.is_driver = 1u;
    st.model_id = 15108;
    fh.TriggerVehicle(WS_VEH_EV_ENTER, st);
    CHECK(fh.actions.empty());

    nowMs = 2000u;
    fh.TriggerTick();
    REQUIRE(fh.actions.size() == 1u);
    CHECK(fh.actions.back() == WS_VEH_ACT_TOGGLE_BELT);

    // HUD confirms belt is still off -> after 1.5s retries belt via vehicle_action (no raw send_command)
    nowMs = 3500u;
    fh.TriggerTick();
    REQUIRE(fh.actions.size() == 2u);
    CHECK(fh.actions.back() == WS_VEH_ACT_TOGGLE_BELT);
    CHECK(fh.sentCommands.empty());

    // Lock doors and start engine
    nowMs = 4500u;
    fh.TriggerTick();
    REQUIRE(fh.actions.size() == 3u);
    CHECK(fh.actions.back() == WS_VEH_ACT_TOGGLE_LOCK);

    nowMs = 5500u;
    fh.TriggerTick();
    REQUIRE(fh.actions.size() == 4u);
    CHECK(fh.actions.back() == WS_VEH_ACT_TOGGLE_ENGINE);

    // Open fuel UI -> uses learned fuel AI-98 for model 15108 and saves new fuel if changed
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    st.fuel_station_type = WS_FUEL_STATION_PETROL;
    st.fuel_type = WS_VEH_FUEL_95;
    st.fuel_ui_tank = 10.0f;
    st.fuel_ui_max_tank = 60.0f;
    nowMs = 6000u;
    fh.TriggerVehicle(WS_VEH_EV_FUEL_UI, st);
    REQUIRE(fh.refuels.size() == 1u);
    CHECK(fh.refuels.back().first == WS_VEH_FUEL_98);
    CHECK(fh.refuels.back().second == 100u);

    // Simulate rejection on retry -> switches to AI-95 -> finishes and updates prefs_set_str
    st.fuel_ui_state = WS_FUEL_STATE_OPEN;
    nowMs = 6200u;
    fh.TriggerVehicle(WS_VEH_EV_FUEL_UI, st);
    nowMs = 6900u;
    fh.TriggerTick();
    REQUIRE(fh.refuels.size() == 2u);
    CHECK(fh.refuels.back().first == WS_VEH_FUEL_95);

    st.fuel_ui_state = WS_FUEL_STATE_FINISHED;
    nowMs = 7500u;
    fh.TriggerVehicle(WS_VEH_EV_FUEL_UI, st);
    CHECK(fh.strPrefs[wscarutils::kPrefLearnedFuels] == "15108:2");

    // Settings update persists pref
    fh.TriggerSetting(wscarutils::kCtrlAutoLockPassenger, 1.0);
    CHECK(fh.numPrefs[wscarutils::kPrefAutoLockPassenger] == 1.0);

    // Session end & Shutdown clean up all subscriptions
    fh.TriggerEvent(WS_EV_SESSION_END);
    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
}
