#include <doctest/doctest.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "core/catalog.hpp"
#include "core/ui_scripts.hpp"
#include "fake_host.hpp"
#include "plugin/gun_pack_plugin.hpp"
#include "runtime/atlas_streamer.hpp"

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

std::string MakeValidPng(uint32_t w = 256u, uint32_t h = 256u)
{
    std::string png = {
        '\x89', 'P', 'N', 'G', '\x0D', '\x0A', '\x1A', '\x0A',
        '\x00', '\x00', '\x00', '\x0D', 'I', 'H', 'D', 'R',
        static_cast<char>((w >> 24) & 0xFFu),
        static_cast<char>((w >> 16) & 0xFFu),
        static_cast<char>((w >> 8) & 0xFFu),
        static_cast<char>(w & 0xFFu),
        static_cast<char>((h >> 24) & 0xFFu),
        static_cast<char>((h >> 16) & 0xFFu),
        static_cast<char>((h >> 8) & 0xFFu),
        static_cast<char>(h & 0xFFu),
    };
    png.append(64u, '\x01');
    return png;
}

std::string SampleCatalog()
{
    return R"({
      "version": 1,
      "atlas_crosshairs": {"file": "atlas_crosshairs.png", "cols": 26, "rows": 20, "cell_w": 48, "cell_h": 48, "width": 1248, "height": 960},
      "atlas_sniper": {"file": "atlas_sniper.png", "cols": 4, "rows": 3, "cell_w": 160, "cell_h": 90, "width": 640, "height": 270},
      "atlas_skins": {"file": "atlas_skins.png", "cols": 6, "rows": 4, "cell_w": 112, "cell_h": 112, "width": 672, "height": 448},
      "crosshairs": [
        {"id": "549", "file": "crosshairs/549.png", "idx": 0, "w": 512, "h": 512}
      ],
      "sniper": [
        {"id": "01", "name": "Classic Mil-Dot", "file": "sniper/01_classic_mildot.png", "idx": 0}
      ],
      "skins": [
        {"id": "04", "name": "Asiimov", "file": "skins/04_asiimov.png", "idx": 3}
      ]
    })";
}

} // namespace

TEST_CASE("AtlasStreamer retries failed chunks via task_timer and finishes cleanly")
{
    testutil::FakeHost fh;
    fh.raw.ui_page_register(&fh.raw, "p", "<div></div>");

    int drainedCount = 0;
    wsguns::AtlasStreamer streamer;
    streamer.Configure(fh.host(), "p", [&drainedCount]() { ++drainedCount; });
    streamer.SetOpen(true);

    const std::string bigB64(wsguns::kAtlasChunkBytes + 50u, 'A');
    fh.nextEvalRc = WS_ERR_STATE;
    streamer.QueueIfNeeded(bigB64, "", "");
    CHECK(streamer.HasPending());
    CHECK(streamer.StateOf('c') == wsguns::AtlasStreamer::SendState::Queued);
    CHECK(fh.timers.size() == 1u);

    fh.nextEvalRc = WS_OK;
    fh.TriggerTimers();
    CHECK_FALSE(streamer.HasPending());
    CHECK(streamer.StateOf('c') == wsguns::AtlasStreamer::SendState::Sent);
    CHECK(drainedCount == 1);
    CHECK(fh.timers.empty());

    streamer.Reset();
}

TEST_CASE("GunPackPlugin loads catalog/atlases, applies crosshairs and 3D skins, and cleans up")
{
    TempDirGuard tmp("hpm_gun_pack_test");
    testutil::FakeHost fh;
    fh.dataDir = tmp.path.u8string();
    fh.numPrefs[wsguns::kPrefSizePx] = 64.0;

    const std::string png = MakeValidPng();
    const std::string base = wsguns::kAssetsBaseUrl;
    fh.httpResponses[base + "catalog.json"] = SampleCatalog();
    fh.httpResponses[base + "atlas_crosshairs.png"] = png;
    fh.httpResponses[base + "atlas_sniper.png"] = png;
    fh.httpResponses[base + "atlas_skins.png"] = png;
    fh.httpResponses[base + "crosshairs/549.png"] = png;
    fh.httpResponses[base + "sniper/01_classic_mildot.png"] = png;
    fh.httpResponses[base + "skins/04_asiimov.png"] = png;

    wsguns::GunPackPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);
    CHECK(fh.pages.count(wsguns::kSettingsPageId) == 1u);
    CHECK(fh.settings.count(wsguns::kCtrlOpen) == 1u);
    CHECK(fh.rawCommands.count("/guns") == 1u);
    CHECK(fh.commands.count("open") == 1u);
    fh.DrainTasksAndHttp();

    // Open modal via /guns -> downloads catalog + 3 atlases + pushes chunks to UI
    REQUIRE(fh.TriggerRawCommand("/guns"));
    CHECK(fh.pages[wsguns::kSettingsPageId].shown);
    fh.DrainTasksAndHttp();
    CHECK(fs::is_regular_file(tmp.path / "catalog.json"));
    CHECK(fs::is_regular_file(tmp.path / "atlas_crosshairs.png"));

    // Toggle crosshair on Deagle (24)
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "toggle_ch_weapon", "24:549");
    fh.DrainTasksAndHttp();
    CHECK(fh.strPrefs[wsguns::kPrefSlotWeapons] == "24:549");
    REQUIRE(fh.weaponCrosshairs.count("24") == 1u);
    CHECK(fh.weaponCrosshairs["24"].sizePx == 64u);

    // Apply crosshair to all weapons, then clear one item
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "apply_ch_all", "549");
    fh.DrainTasksAndHttp();
    CHECK(fh.weaponCrosshairs.size() == 11u);
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "clear_ch_item", "549");
    CHECK(fh.weaponCrosshairs.empty());

    // Toggle sniper crosshair on/off
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "toggle_sniper", "01");
    fh.DrainTasksAndHttp();
    CHECK(fh.strPrefs[wsguns::kPrefSlotSniper] == "01");
    CHECK_FALSE(fh.sniperCrosshair.empty());
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "toggle_sniper", "01");
    CHECK(fh.sniperCrosshair.empty());

    // Toggle 3D skin & apply to all weapons
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "toggle_skin_weapon", "desert_eagle:04");
    fh.DrainTasksAndHttp();
    CHECK(fh.strPrefs[wsguns::kPrefSkinMap] == "desert_eagle:04");
    CHECK(fh.weaponSkins.count("desert_eagle") == 1u);
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "apply_skin_all", "04");
    fh.DrainTasksAndHttp();
    CHECK(fh.weaponSkins.size() == 18u);

    // Favorites, size step, MainMenu auto-close
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "fav", "ch:549");
    CHECK(fh.strPrefs[wsguns::kPrefFavorites] == "549");
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "size_inc");
    CHECK(fh.numPrefs[wsguns::kPrefSizePx] == 68.0);
    fh.TriggerEvent(WS_EV_WINDOW_OPEN, "MainMenu");
    CHECK_FALSE(fh.pages[wsguns::kSettingsPageId].shown);

    // Clear all & Shutdown
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "clear_all");
    fh.TriggerPageEvent(wsguns::kSettingsPageId, "clear_all_skins");
    CHECK(fh.weaponSkins.empty());

    plugin.Shutdown();
    CHECK(fh.activeHandles.empty());
    CHECK(fh.pages.empty());
    CHECK(fh.crosshairClearAllCount >= 2);
    CHECK(fh.skinClearAllCount >= 2);
}
