#include <doctest/doctest.h>

#include <string>

#include "core/ui_scripts.hpp"

TEST_CASE("UI HTML, boot script and JS state builders stay within Gameface/host bounds")
{
    wsguns::GunsCatalog cat;
    REQUIRE(wsguns::ParseCatalogJson(R"({
      "version": 1,
      "atlas_crosshairs": {"file": "atlas_crosshairs.png", "cols": 26, "rows": 20, "cell_w": 48, "cell_h": 48, "width": 1248, "height": 960},
      "atlas_sniper": {"file": "atlas_sniper.png", "cols": 4, "rows": 3, "cell_w": 160, "cell_h": 90, "width": 640, "height": 270},
      "atlas_skins": {"file": "atlas_skins.png", "cols": 6, "rows": 4, "cell_w": 112, "cell_h": 112, "width": 672, "height": 448},
      "crosshairs": [{"id": "549", "file": "crosshairs/549.png", "idx": 0, "w": 512, "h": 512}],
      "sniper": [{"id": "01", "name": "Classic Mil-Dot", "file": "sniper/01_classic_mildot.png", "idx": 0}],
      "skins": [{"id": "04", "name": "Asiimov", "file": "skins/04_asiimov.png", "idx": 3}]
    })", cat));

    const std::string pageHtml = wsguns::SettingsPageHtml();
    CHECK(pageHtml.size() < wsguns::kMaxUiPayloadBytes);
    CHECK(pageHtml.find("<script") == std::string::npos);
    CHECK(pageHtml.find("id=\"wsguns-css\" data-ws-mod=\"sokolovds.gun-pack\"") != std::string::npos);
    CHECK(pageHtml.find("<div id=\"wsguns-modal\" class=\"wsg-bg-dark\" data-ws-mod=\"sokolovds.gun-pack\">") != std::string::npos);
    CHECK(pageHtml.find("wsguns-modal") != std::string::npos);
    CHECK(pageHtml.find("Прицелы") != std::string::npos);
    CHECK(pageHtml.find("Оружие") != std::string::npos);
    CHECK(pageHtml.find("Основной") == std::string::npos);
    CHECK(pageHtml.find("Убийство") == std::string::npos);
    CHECK(pageHtml.find("display: grid") == std::string::npos);
    CHECK(pageHtml.find("inline-flex") == std::string::npos);
    CHECK(pageHtml.find("backdrop-filter") == std::string::npos);

    const std::string boot = wsguns::SettingsBootScript();
    CHECK(boot.size() < wsguns::kMaxUiPayloadBytes);
    CHECK(boot.find("(root);") != std::string::npos);
    CHECK(boot.find("toggle_sniper") != std::string::npos);
    CHECK(boot.find("__wsgunsDragBound") != std::string::npos);
    CHECK(boot.find("data-ws-mod") != std::string::npos);
    CHECK(boot.find("__wsgunsCleanup") != std::string::npos);
    CHECK(boot.find("removeEventListener") != std::string::npos);

    const std::string cleanup = wsguns::SettingsCleanupScript();
    CHECK(cleanup == "try{if(window.__wsgunsCleanup)window.__wsgunsCleanup();}catch(e){}");

    const std::string catJs = wsguns::BuildCatalogScript(cat);
    CHECK(catJs.size() < wsguns::kMaxUiPayloadBytes);
    CHECK(catJs.find("\"549\"") != std::string::npos);
    CHECK(catJs.find("\"Asiimov\"") != std::string::npos);

    std::string bigB64(wsguns::kAtlasChunkBytes * 2u + 123u, 'A');
    const auto chunks = wsguns::BuildAtlasChunkScripts("sk", bigB64);
    REQUIRE(chunks.size() == 3u);
    for (const auto& c : chunks) {
        CHECK(c.size() < wsguns::kMaxUiPayloadBytes);
    }

    wsguns::UiStateSnapshot snap;
    snap.mode = "skins";
    snap.chType = "sniper";
    snap.filter = "fav";
    snap.skinFilter = "assigned";
    snap.pickerKind = "sk";
    snap.pickerId = "04";
    snap.slotSniper = "01";
    snap.slotWeapons["24"] = "100";
    snap.skinMap["desert_eagle"] = "01";
    snap.favorites = {"549"};
    snap.favSniper = {"01"};
    snap.favSkins = {"04"};
    const std::string stJs = wsguns::BuildStateScript(snap);
    CHECK(stJs.size() < wsguns::kMaxUiPayloadBytes);
    CHECK(stJs.find("cht:\"sniper\"") != std::string::npos);
    CHECK(stJs.find("sflt:\"assigned\"") != std::string::npos);
    CHECK(stJs.find("pk:\"sk\"") != std::string::npos);
    CHECK(stJs.find("pid:\"04\"") != std::string::npos);
    CHECK(stJs.find("\"desert_eagle\":\"01\"") != std::string::npos);
    CHECK(stJs.find("favs:[\"01\"]") != std::string::npos);
    CHECK(stJs.find("favk:[\"04\"]") != std::string::npos);
}
