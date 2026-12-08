#include <doctest/doctest.h>

#include "fake_host.hpp"
#include "plugin/minigames_plugin.hpp"

TEST_CASE("MinigamesPlugin initializes with prefs, registers page and subscribes cleanly")
{
    testutil::FakeHost fh;
    fh.numPrefs[wsminigames::kPrefEnabled] = 1.0;
    fh.numPrefs[wsminigames::kPrefThreshold] = 35.0;

    wsminigames::MinigamesPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);

    CHECK(fh.pages.count(wsminigames::kPageId) == 1u);
    CHECK(fh.pages[wsminigames::kPageId].shown);
    CHECK(fh.pages[wsminigames::kPageId].options == WS_PAGE_OPT_NONE);
    CHECK(fh.settings[wsminigames::kPrefEnabled] == 1.0);
    CHECK(fh.settings[wsminigames::kPrefThreshold] == 35.0);
    CHECK(fh.LastEvalFor(wsminigames::kPageId).find("})(1,35,0);") != std::string::npos);
    CHECK(fh.activeHandles.size() == 5u);

    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
    CHECK(fh.pages.empty());
    CHECK(fh.LastEvalFor(wsminigames::kPageId) == wsminigames::DinoCleanupScript());
}

TEST_CASE("MinigamesPlugin reacts to queue chat, settings, preview, Esc dismiss and session start")
{
    testutil::FakeHost fh;
    wsminigames::MinigamesPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);

    // Below threshold -> stays non-interactive
    fh.TriggerChat("На сервере нет свободных мест. У вас 15 место в очереди");
    CHECK(fh.pages[wsminigames::kPageId].options == WS_PAGE_OPT_NONE);

    // Above threshold -> becomes interactive and receives queue place
    fh.TriggerChat("[12:00:00] На сервере нет свободных мест. У вас {FCD227}44 место{FFFFFF} в очереди");
    CHECK(fh.pages[wsminigames::kPageId].options == (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE));
    CHECK(fh.LastEvalFor(wsminigames::kPageId) == wsminigames::DinoSetQueueScript(44));

    // Queue decreases below 20 while running -> updates place, stays interactive
    fh.TriggerChat("На сервере нет свободных мест. У вас 10 место в очереди");
    CHECK(fh.pages[wsminigames::kPageId].options == (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE));
    CHECK(fh.LastEvalFor(wsminigames::kPageId) == wsminigames::DinoSetQueueScript(10));

    // Dismissed by Esc -> WS_EV_PAGE_HIDDEN resets interactive and re-mounts as dismissed
    fh.TriggerEvent(WS_EV_PAGE_HIDDEN, wsminigames::kPageId);
    CHECK(fh.pages[wsminigames::kPageId].options == WS_PAGE_OPT_NONE);
    CHECK(fh.LastEvalFor(wsminigames::kPageId).find("})(1,20,1);") != std::string::npos);

    // Preview command toggles interactive preview even after dismiss
    REQUIRE(fh.TriggerCommand("dino"));
    CHECK(fh.pages[wsminigames::kPageId].options == (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE));
    CHECK(fh.LastEvalFor(wsminigames::kPageId) == wsminigames::DinoPreviewScript(true));

    fh.TriggerSetting(wsminigames::kCtrlPreview, 1.0);
    CHECK(fh.pages[wsminigames::kPageId].options == WS_PAGE_OPT_NONE);
    CHECK(fh.LastEvalFor(wsminigames::kPageId) == wsminigames::DinoPreviewScript(false));

    // Settings updates persist to prefs
    fh.TriggerSetting(wsminigames::kPrefThreshold, 5.0);
    CHECK(fh.numPrefs[wsminigames::kPrefThreshold] == 5.0);
    fh.TriggerSetting(wsminigames::kPrefEnabled, 0.0);
    CHECK(fh.numPrefs[wsminigames::kPrefEnabled] == 0.0);
    fh.TriggerSetting(wsminigames::kPrefEnabled, 1.0);

    // UI page events control interactivity
    fh.TriggerPageEvent(wsminigames::kPageId, "dino_open");
    CHECK(fh.pages[wsminigames::kPageId].options == (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE));
    fh.TriggerPageEvent(wsminigames::kPageId, "dino_close");
    CHECK(fh.pages[wsminigames::kPageId].options == WS_PAGE_OPT_NONE);

    // Session start & Authorization window hide overlay
    fh.TriggerChat("На сервере нет свободных мест. У вас 30 место в очереди");
    CHECK(fh.pages[wsminigames::kPageId].options == (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE));
    fh.TriggerEvent(WS_EV_SESSION_START);
    CHECK(fh.pages[wsminigames::kPageId].options == WS_PAGE_OPT_NONE);
    CHECK(fh.LastEvalFor(wsminigames::kPageId) == wsminigames::DinoHideScript());

    fh.TriggerChat("На сервере нет свободных мест. У вас 25 место в очереди");
    CHECK(fh.pages[wsminigames::kPageId].options == (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE));
    fh.TriggerEvent(WS_EV_WINDOW_OPEN, "Authorization");
    CHECK(fh.pages[wsminigames::kPageId].options == WS_PAGE_OPT_NONE);

    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
}
