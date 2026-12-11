#include <doctest/doctest.h>

#include "fake_host.hpp"
#include "plugin/clock_plugin.hpp"

TEST_CASE("ClockPlugin initializes with saved prefs and mounts HUD overlay")
{
    testutil::FakeHost fh;
    fh.numPrefs[wsclock::kPrefEnabled] = 0.0;
    fh.numPrefs[wsclock::kPrefSize] = 24.0;
    fh.numPrefs[wsclock::kPrefHideWithHud] = 0.0;
    fh.strPrefs[wsclock::kPrefStyle] = "workshop";
    fh.strPrefs[wsclock::kPrefPos] = "under_map";

    wsclock::ClockPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);

    CHECK(fh.pages.size() == 1u);
    CHECK(fh.pages.count(wsclock::kPageId) == 1u);
    CHECK(fh.pages[wsclock::kPageId].shown);
    CHECK(fh.pages[wsclock::kPageId].options == WS_PAGE_OPT_NONE);
    CHECK(fh.commands.empty());

    CHECK(fh.settings[wsclock::kPrefEnabled].value == 0.0);
    CHECK(fh.settings[wsclock::kPrefSize].value == 24.0);
    CHECK(fh.settings[wsclock::kPrefHideWithHud].value == 0.0);
    CHECK(fh.settings[wsclock::kPrefStyle].value == 1.0);
    CHECK(fh.settings[wsclock::kPrefStyle].options == "Hassle\nWorkshop\nReseller Helper");
    CHECK(fh.settings[wsclock::kPrefPos].value == 1.0);
    CHECK(fh.LastEvalFor(wsclock::kPageId).find("(0,24,1,1,0);") != std::string::npos);
    CHECK(fh.activeHandles.size() == 2u);

    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
    CHECK(fh.pages.empty());
    CHECK(fh.LastEvalFor(wsclock::kPageId) == wsclock::ClockResetLiftScript());
}

TEST_CASE("ClockPlugin handles workshop settings and lifecycle events")
{
    testutil::FakeHost fh;
    wsclock::ClockPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);

    // Select controls update style/pos prefs and HUD
    fh.TriggerSetting(wsclock::kPrefStyle, 2.0);
    CHECK(fh.strPrefs[wsclock::kPrefStyle] == "reseller");
    fh.TriggerSetting(wsclock::kPrefPos, 1.0);
    CHECK(fh.strPrefs[wsclock::kPrefPos] == "under_map");
    CHECK(fh.LastEvalFor(wsclock::kPageId) ==
          wsclock::ClockSetScript(true, 15, wsclock::ClockStyle::Reseller, wsclock::ClockPos::UnderMap, true));

    // Unknown style index falls back to default (hassle)
    fh.TriggerSetting(wsclock::kPrefStyle, 7.0);
    CHECK(fh.strPrefs[wsclock::kPrefStyle] == "hassle");
    fh.TriggerSetting(wsclock::kPrefStyle, 2.0);
    CHECK(fh.strPrefs[wsclock::kPrefStyle] == "reseller");

    // Settings tab toggle/slider controls update prefs and HUD
    fh.TriggerSetting(wsclock::kPrefEnabled, 0.0);
    fh.TriggerSetting(wsclock::kPrefHideWithHud, 0.0);
    fh.TriggerSetting(wsclock::kPrefEnabled, 1.0);
    fh.TriggerSetting(wsclock::kPrefSize, 20.0);
    fh.TriggerSetting(wsclock::kPrefHideWithHud, 1.0);
    CHECK(fh.numPrefs[wsclock::kPrefEnabled] == 1.0);
    CHECK(fh.numPrefs[wsclock::kPrefSize] == 20.0);
    CHECK(fh.numPrefs[wsclock::kPrefHideWithHud] == 1.0);
    CHECK(fh.LastEvalFor(wsclock::kPageId) ==
          wsclock::ClockSetScript(true, 20, wsclock::ClockStyle::Reseller, wsclock::ClockPos::UnderMap, true));

    // Lifecycle re-mount on Hud open & UI ready
    fh.evalHistory.clear();
    fh.TriggerEvent(WS_EV_WINDOW_OPEN, "Hud");
    CHECK(fh.LastEvalFor(wsclock::kPageId).find("(1,20,2,1,1);") != std::string::npos);

    fh.evalHistory.clear();
    fh.TriggerEvent(WS_EV_UI_READY);
    CHECK(fh.LastEvalFor(wsclock::kPageId).find("(1,20,2,1,1);") != std::string::npos);

    // Clean reload
    REQUIRE(plugin.Init(fh.host()) == WS_OK);
    CHECK(fh.activeHandles.size() == 2u);
    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
}
