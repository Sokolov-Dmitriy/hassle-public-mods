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

    CHECK(fh.pages.count(wsclock::kPageId) == 1u);
    CHECK(fh.pages[wsclock::kPageId].shown);
    CHECK(fh.pages[wsclock::kPageId].options == WS_PAGE_OPT_NONE);
    CHECK(fh.pages.count(wsclock::kSettingsPageId) == 1u);
    CHECK_FALSE(fh.pages[wsclock::kSettingsPageId].shown);
    CHECK(fh.pages[wsclock::kSettingsPageId].options ==
          (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE));

    CHECK(fh.settings[wsclock::kPrefEnabled].value == 0.0);
    CHECK(fh.settings[wsclock::kPrefSize].value == 24.0);
    CHECK(fh.settings[wsclock::kPrefHideWithHud].value == 0.0);
    CHECK(fh.LastEvalFor(wsclock::kPageId).find("(0,24,1,1,0);") != std::string::npos);
    CHECK(fh.activeHandles.size() == 3u);

    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
    CHECK(fh.pages.empty());
    CHECK(fh.LastEvalFor(wsclock::kPageId) == wsclock::ClockResetLiftScript());
}

TEST_CASE("ClockPlugin handles settings, modal events, commands and lifecycle events")
{
    testutil::FakeHost fh;
    wsclock::ClockPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);

    // Open modal via settings button
    fh.TriggerSetting(wsclock::kCtrlOpenSettings, 1.0);
    CHECK(fh.pages[wsclock::kSettingsPageId].shown);
    CHECK(fh.LastEvalFor(wsclock::kSettingsPageId).find("(1,15,0,0,1);") != std::string::npos);

    // Toggle/size/style/pos from modal sync prefs and settings tab
    fh.TriggerPageEvent(wsclock::kSettingsPageId, "toggle");
    CHECK(fh.numPrefs[wsclock::kPrefEnabled] == 0.0);
    CHECK(fh.settings[wsclock::kPrefEnabled].value == 0.0);

    fh.TriggerPageEvent(wsclock::kSettingsPageId, "toggle_hud");
    CHECK(fh.numPrefs[wsclock::kPrefHideWithHud] == 0.0);
    CHECK(fh.settings[wsclock::kPrefHideWithHud].value == 0.0);

    fh.TriggerPageEvent(wsclock::kSettingsPageId, "size_inc");
    CHECK(fh.numPrefs[wsclock::kPrefSize] == 16.0);
    CHECK(fh.settings[wsclock::kPrefSize].value == 16.0);

    fh.TriggerPageEvent(wsclock::kSettingsPageId, "size_dec");
    CHECK(fh.numPrefs[wsclock::kPrefSize] == 15.0);

    fh.TriggerPageEvent(wsclock::kSettingsPageId, "style", "reseller");
    CHECK(fh.strPrefs[wsclock::kPrefStyle] == "reseller");
    fh.TriggerPageEvent(wsclock::kSettingsPageId, "pos", "under_map");
    CHECK(fh.strPrefs[wsclock::kPrefPos] == "under_map");
    CHECK(fh.LastEvalFor(wsclock::kPageId) ==
          wsclock::ClockSetScript(false, 15, wsclock::ClockStyle::Reseller, wsclock::ClockPos::UnderMap, false));

    // Close via Esc/page hidden, then toggle via command
    fh.TriggerEvent(WS_EV_PAGE_HIDDEN, wsclock::kSettingsPageId);
    REQUIRE(fh.TriggerCommand("settings"));
    CHECK(fh.pages[wsclock::kSettingsPageId].shown);
    REQUIRE(fh.TriggerCommand("settings"));
    CHECK_FALSE(fh.pages[wsclock::kSettingsPageId].shown);

    // Settings tab controls update HUD
    fh.TriggerSetting(wsclock::kPrefEnabled, 1.0);
    fh.TriggerSetting(wsclock::kPrefSize, 20.0);
    fh.TriggerSetting(wsclock::kPrefHideWithHud, 1.0);
    CHECK(fh.numPrefs[wsclock::kPrefEnabled] == 1.0);
    CHECK(fh.numPrefs[wsclock::kPrefSize] == 20.0);
    CHECK(fh.numPrefs[wsclock::kPrefHideWithHud] == 1.0);

    // Lifecycle re-mount on Hud open & UI ready
    fh.evalHistory.clear();
    fh.TriggerEvent(WS_EV_WINDOW_OPEN, "Hud");
    CHECK(fh.LastEvalFor(wsclock::kPageId).find("(1,20,2,1,1);") != std::string::npos);

    fh.evalHistory.clear();
    fh.TriggerEvent(WS_EV_UI_READY);
    CHECK(fh.LastEvalFor(wsclock::kPageId).find("(1,20,2,1,1);") != std::string::npos);

    // Clean reload
    REQUIRE(plugin.Init(fh.host()) == WS_OK);
    CHECK(fh.activeHandles.size() == 3u);
    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
}
