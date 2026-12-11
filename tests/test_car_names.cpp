#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "core/car_names_util.hpp"
#include "ws_embedded_assets.hpp"

TEST_CASE("CarNames DefaultRules conversion and guards")
{
    const CarNames::Rules& r = CarNames::DefaultRules();
    CHECK(!r.phrases.empty());
    CHECK(!r.whole.empty());
    CHECK(!r.aliases.empty());
    CHECK(!r.ids.empty());

    CHECK(CarNames::Convert(r, "WMC M5 F90 CS") == "BMW M5 F90 CS");
    CHECK(CarNames::Convert(r, "TAZ 2107") == "LADA 2107");
    CHECK(CarNames::Convert(r, "WMC") == "BMW");
    CHECK(CarNames::Convert(r, "WMC X3M F97 LCI") == "BMW X3M F97 LCI");

    CHECK(CarNames::Convert(r, "Desert Eagle 50") == "Desert Eagle 50");
    CHECK(CarNames::Convert(r, "Ivan_WMC") == "Ivan_WMC");
}

TEST_CASE("CarNames ambiguous ID learning and CarsShop learning")
{
    const CarNames::Rules& r = CarNames::DefaultRules();
    CarNames::Learned learned;
    CHECK(CarNames::Convert(r, "TAZ Hooligan (17420)", &learned) == "KAMAZ Hooligan (17420)");
    REQUIRE(learned.count("TAZ Hooligan") == 1u);
    CHECK(learned["TAZ Hooligan"] == "KAMAZ");
    CHECK(CarNames::Convert(r, "TAZ Hooligan", &learned) == "KAMAZ Hooligan");

    CarNames::Learned shopLearned;
    const std::string shopScript =
        "window.openInterface('CarsShop', '[1,[[401,\"2715\",0,0,0,0,0,0,0,0,18,1997]],0]')";
    CHECK(CarNames::LearnCarsShop(shopScript, shopLearned));
    CHECK(shopLearned["TAZ 2715"] == "IG");

    CarNames::Learned addLearned;
    const std::string addScript =
        "interface('CarsShop').addCars([[402,\"2717\",0,0,0,0,0,0,0,0,18,2000]])";
    CHECK(CarNames::LearnCarsShop(addScript, addLearned));
    CHECK(addLearned["TAZ 2717"] == "IG");
}

TEST_CASE("CarNames script builders stay well under ui_page_eval 65KB limit")
{
    const CarNames::Rules& r = CarNames::DefaultRules();
    const std::string initJs = CarNames::BuildInitDataScript(r, true, true);
    CHECK(initJs.rfind("window.__wsOldCars&&window.__wsOldCars.initData(", 0) == 0u);
    CHECK(initJs.size() <= 55000u);

    CarNames::Learned many;
    for (int i = 0; i < 600; ++i) {
        many["TAZ Model_" + std::to_string(i)] = "LADA";
    }
    const auto scripts = CarNames::BuildAddLearnedScripts(many, 4000u);
    CHECK(scripts.size() > 1u);
    for (const auto& s : scripts) {
        CHECK(s.size() <= 4000u);
    }
    CHECK(CarNames::SetNamesScript(false).find("setNames(0)") != std::string::npos);
    CHECK(CarNames::SetLogosScript(true).find("setLogos(1)") != std::string::npos);
    CHECK(CarNames::DestroyScript().find("destroy()") != std::string::npos);
}

TEST_CASE("old_cars_rt.js avoids DOM observers and global prototype patches, scopes to ui_modify")
{
    const std::string_view rt = ws_assets::ui_old_cars_rt_js;
    const std::string mo = std::string("Mutation") + "Observer";
    const std::string wkMo = std::string("WebKit") + mo;
    CHECK(!rt.empty());
    CHECK(rt.size() <= 55000u);
    CHECK(rt.find(mo) == std::string_view::npos);
    CHECK(rt.find(wkMo) == std::string_view::npos);
    CHECK(rt.find("Element.prototype") == std::string_view::npos);
    CHECK(rt.find("Node.prototype") == std::string_view::npos);
    CHECK(rt.find("HTMLImageElement.prototype") == std::string_view::npos);
    CHECK(rt.find("CharacterData.prototype") == std::string_view::npos);
    CHECK(rt.find("document.body") == std::string_view::npos);

    CHECK(rt.find("window.__wsHook") != std::string_view::npos);
    CHECK(rt.find("window.__wsUnhookMod") != std::string_view::npos);
    CHECK(rt.find("window.getInterface") != std::string_view::npos);
    CHECK(rt.find("ALLOWED_WINDOWS") != std::string_view::npos);
    CHECK(rt.find("data-ws-mod") != std::string_view::npos);
    CHECK(rt.find("openInterface") != std::string_view::npos);
    CHECK(rt.find("addDialogInQueue") != std::string_view::npos);

    for (const char* w : {"'CarsShop'", "'Window'", "'MainMenu'", "'InventoryNew'",
                          "'Stall'", "'TradeItems'", "'CarKey'", "'Diagnostics'", "'Tablet'"}) {
        CHECK(rt.find(w) != std::string_view::npos);
    }
}
