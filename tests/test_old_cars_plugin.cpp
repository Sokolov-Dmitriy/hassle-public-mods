#include <doctest/doctest.h>

#include <atomic>
#include <filesystem>
#include <string>

#include "fake_host.hpp"
#include "plugin/old_cars_plugin.hpp"
#include "runtime/file_io.hpp"
#include "runtime/script_queue.hpp"
#include "zip_test_util.hpp"

namespace fs = std::filesystem;

namespace {

struct TempDirGuard {
    fs::path path;
    explicit TempDirGuard(const std::string& name)
    {
        static std::atomic<int> seq{0};
        path = fs::temp_directory_path() / (name + "_" + std::to_string(seq.fetch_add(1)));
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path, ec);
    }
    ~TempDirGuard()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

} // namespace

TEST_CASE("ScriptQueue retries failed ui_page_eval via task_timer and stops when drained")
{
    testutil::FakeHost fh;
    fh.raw.ui_page_register(&fh.raw, "p", "<div></div>");

    oldcars::ScriptQueue q;
    q.Configure(fh.host(), "p");
    q.SetPageRegistered(true);

    fh.nextEvalRc = WS_ERR_STATE;
    q.Enqueue({"s1()", "s2()"}, /*flushNow=*/true);
    CHECK(q.PendingCount() == 2u);
    CHECK(fh.timers.size() == 1u);

    fh.nextEvalRc = WS_OK;
    fh.TriggerTimers();
    CHECK(q.PendingCount() == 0u);
    CHECK(fh.timers.empty());
    REQUIRE(fh.evalHistory.size() == 2u);
    CHECK(fh.evalHistory[0].second == "s1()");
    CHECK(fh.evalHistory[1].second == "s2()");

    q.Reset();
}

TEST_CASE("OldCarsPlugin downloads assets via ws::Scope, learns CarsShop and cleans up on Shutdown")
{
    TempDirGuard tmp("hpm_old_cars_test");
    testutil::FakeHost fh;
    fh.dataDir = tmp.path.u8string();

    const std::string svgZip = testutil::MakeMemoryZip({
        {"BMW.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\"></svg>"}
    });
    const std::string pngZip = testutil::MakeMemoryZip({
        {"badge_bmw_1.png", testutil::MinimalPngBytes()}
    });
    const std::string manifest = std::string("{\"schema\":1,\"ui_logos\":{\"file\":\"ui_logos.zip\",\"bytes\":") +
                                 std::to_string(svgZip.size()) + ",\"sha256\":\"" + oldcars::Sha256Hex(svgZip) +
                                 "\",\"count\":1},\"badge_packs\":[{\"file\":\"badges_p1.zip\",\"bytes\":" +
                                 std::to_string(pngZip.size()) + ",\"sha256\":\"" + oldcars::Sha256Hex(pngZip) +
                                 "\",\"count\":1}]}";

    const std::string baseUrl = oldcars::AssetSync::kBaseUrl;
    fh.httpResponses[baseUrl + "manifest.json"] = manifest;
    fh.httpResponses[baseUrl + "ui_logos.zip"] = svgZip;
    fh.httpResponses[baseUrl + "badges_p1.zip"] = pngZip;

    oldcars::OldCarsPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);
    CHECK(fh.pages.count(oldcars::OldCarsPlugin::kPageId) == 1u);
    CHECK(fh.pages[oldcars::OldCarsPlugin::kPageId].shown);
    CHECK(fh.pages[oldcars::OldCarsPlugin::kPageId].html.find("data-ws-mod=\"sokolovds.old-cars\"") !=
          std::string::npos);
    REQUIRE(!fh.evalHistory.empty());
    CHECK(fh.evalHistory.front().second.find("data-ws-mod") != std::string::npos);

    fh.DrainTasksAndHttp();

    // Assets downloaded, cached, logos pushed to UI, 3D badge applied, toast shown
    CHECK(fh.requestedUrls.size() == 3u);
    CHECK(fh.badges.count("badge_bmw_1") == 1u);
    CHECK(!fh.notifications.empty());
    CHECK(!fh.dismissedTags.empty());
    REQUIRE(!fh.toasts.empty());
    CHECK(fh.toasts.back().second.find("готовы") != std::string::npos);
    CHECK(fs::is_regular_file(tmp.path / "cache" / "manifest.json"));

    // CarsShop learning triggers task_post and saves car_names.json
    fh.TriggerUiScript("window.openInterface('CarsShop', '[1,[[401,\"2715\",0,0,0,0,0,0,0,0,18,1997]],0]')");
    fh.DrainTasksAndHttp();
    const CarNames::Learned saved = oldcars::LoadLearnedFile(tmp.path);
    REQUIRE(saved.count("TAZ 2715") == 1u);
    CHECK(saved.at("TAZ 2715") == "IG");

    // Toggle settings off/on
    fh.TriggerSetting(oldcars::OldCarsPlugin::kPrefNames, 0.0);
    CHECK(fh.numPrefs[oldcars::OldCarsPlugin::kPrefNames] == 0.0);

    fh.TriggerSetting(oldcars::OldCarsPlugin::kPrefBadges3d, 0.0);
    CHECK(fh.badges.empty());
    fh.TriggerSetting(oldcars::OldCarsPlugin::kPrefBadges3d, 1.0);
    fh.DrainTasksAndHttp();
    CHECK(fh.badges.count("badge_bmw_1") == 1u);

    // Second Init uses disk cache without HTTP requests
    fh.requestedUrls.clear();
    fh.badges.clear();
    REQUIRE(plugin.Init(fh.host()) == WS_OK);
    fh.DrainTasksAndHttp();
    CHECK(fh.requestedUrls.empty());
    CHECK(fh.badges.count("badge_bmw_1") == 1u);

    // Shutdown unsubscribes, destroys UI runtime and clears badges
    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
    CHECK(fh.pages.empty());
    CHECK(fh.badges.empty());
    CHECK(fh.evalHistory.back().second == CarNames::DestroyScript());
}
