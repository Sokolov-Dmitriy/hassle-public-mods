#include <doctest/doctest.h>

#include <string>

#include <nlohmann/json.hpp>

#include "core/cluster_logic.hpp"
#include "fake_host.hpp"
#include "plugin/cluster_plugin.hpp"

namespace {

void CheckGamefaceCssSafe(const std::string& text)
{
    CHECK(text.find("font-family:inherit") == std::string::npos);
    CHECK(text.find("font-family: inherit") == std::string::npos);
    CHECK(text.find("Consolas") == std::string::npos);
    CHECK(text.find("monospace") == std::string::npos);
    CHECK(text.find("Courier New") == std::string::npos);
    CHECK(text.find("ui-monospace") == std::string::npos);
    CHECK(text.find("inline-flex") == std::string::npos);
    CHECK(text.find("inline-block") == std::string::npos);
    CHECK(text.find("type=\"range\"") == std::string::npos);
    CHECK(text.find("<button") == std::string::npos);
    CHECK(text.find("<select") == std::string::npos);
    CHECK(text.find("gap:") == std::string::npos);
    CHECK(text.find("display:grid") == std::string::npos);
    CHECK(text.find("display: grid") == std::string::npos);
    CHECK(text.find("margin:auto") == std::string::npos);
    CHECK(text.find("margin: auto") == std::string::npos);
    CHECK(text.find("clip-path") == std::string::npos);
    CHECK(text.find("backdrop-filter") == std::string::npos);
    CHECK(text.find("clamp(") == std::string::npos);
    CHECK(text.find("min(") == std::string::npos);
    CHECK(text.find("max(") == std::string::npos);
    CHECK(text.find("text-transform") == std::string::npos);
    CHECK(text.find("nodeValue") == std::string::npos);
}

void CheckScriptAndGlyphSafety(const std::string& text)
{
    CHECK(text.size() < 48000u);

    // Запрещённые Unicode-глифы
    CHECK(text.find("\xC2\xB7") == std::string::npos);     // ·
    CHECK(text.find("\xE2\x88\x92") == std::string::npos); // −
    CHECK(text.find("\xE2\x89\xA4") == std::string::npos); // ≤
    CHECK(text.find("\xE2\x89\xA5") == std::string::npos); // ≥
    CHECK(text.find("\xE2\x86\x92") == std::string::npos); // →
    CHECK(text.find("\xE2\x86\x90") == std::string::npos); // ←
    CHECK(text.find("\xE2\x86\xBA") == std::string::npos); // ↺
    CHECK(text.find("\xE2\x82\xBD") == std::string::npos); // ₽
    CHECK(text.find("\xE2\x9A\xA0") == std::string::npos); // ⚠
    CHECK(text.find("\xC3\x98") == std::string::npos);     // Ø
    CHECK(text.find("\xE2\x9C\x93") == std::string::npos); // ✓

    const std::string badEval = std::string("ev") + "al(";
    const std::string badNewFn = std::string("new Func") + "tion(";
    const std::string badFetch = std::string("fet") + "ch(";
    const std::string badXhr = std::string("XMLHttp") + "Request";
    const std::string badScriptTag = std::string("<scr") + "ipt";
    const std::string badHttp = std::string("ht") + "tp://";
    const std::string badHttps = std::string("ht") + "tps://";
    const std::string badMutObs = std::string("Mutation") + "Observer";

    CHECK(text.find(badEval) == std::string::npos);
    CHECK(text.find(badNewFn) == std::string::npos);
    CHECK(text.find(badFetch) == std::string::npos);
    CHECK(text.find(badXhr) == std::string::npos);
    CHECK(text.find(badScriptTag) == std::string::npos);
    CHECK(text.find(badHttp) == std::string::npos);
    CHECK(text.find(badHttps) == std::string::npos);
    CHECK(text.find(badMutObs) == std::string::npos);
}

} // namespace

TEST_CASE("BMW Cluster: расчёт damage, wash, топлива и температуры")
{
    CHECK(bmwcsl::ComputeDamageHpPercent(0.0f) == 100);
    CHECK(bmwcsl::ComputeDamageHpPercent(0.25f) == 75);
    CHECK(bmwcsl::ComputeDamageHpPercent(1.0f) == 0);
    CHECK(bmwcsl::ComputeDamageHpPercent(40.0f) == 60);

    CHECK(bmwcsl::ComputeCleanPercent(0.0f) == 100);
    CHECK(bmwcsl::ComputeCleanPercent(0.18f) == 82);
    CHECK(bmwcsl::ComputeCleanPercent(1.0f) == 0);
    CHECK(bmwcsl::ComputeCleanPercent(82.0f) == 18);

    CHECK(bmwcsl::ComputeFuelPercent(50.0f, 100.0f) == doctest::Approx(50.0f));
    CHECK(bmwcsl::ComputeFuelPercent(0.0f, 0.0f) == doctest::Approx(0.0f));

    CHECK(bmwcsl::ComputeEngineTempC(false, 0.0f, 8000.0f, 0.0f) == 54);
    CHECK(bmwcsl::ComputeEngineTempC(true, 800.0f, 8000.0f, 0.0f) >= 85);
    CHECK(bmwcsl::ComputeEngineTempC(true, 7600.0f, 8000.0f, 290.0f) >= 115);
}

TEST_CASE("BMW Cluster: фильтр транспорта, передача и уведомления")
{
    bmwcsl::ClusterSettings st;
    bmwcsl::TelemetrySnapshot veh;
    veh.inVehicle = true;
    veh.isDriver = true;
    veh.vehicleType = WS_VEH_TYPE_AUTOMOBILE;
    CHECK(bmwcsl::ShouldDisplayCluster(st, veh));

    veh.vehicleType = WS_VEH_TYPE_BMX;
    CHECK_FALSE(bmwcsl::ShouldDisplayCluster(st, veh));

    veh.vehicleType = WS_VEH_TYPE_AUTOMOBILE;
    veh.isDriver = false;
    CHECK_FALSE(bmwcsl::ShouldDisplayCluster(st, veh));

    CHECK(bmwcsl::FormatGear(0, 0.0f, true) == "P");
    CHECK(bmwcsl::FormatGear(-1, 10.0f, true) == "R");
    CHECK(bmwcsl::FormatGear(4, 132.0f, true) == "M4");

    int sev = 0;
    bool door = false;
    veh.doorsLocked = false;
    CHECK(bmwcsl::SelectStatusAlert(veh, 100, 100, 80.0f, sev, door) == "Дверь открыта.");
    CHECK(door);
    CHECK(sev == 1);

    veh.doorsLocked = true;
    veh.engineOn = true;
    veh.beltOn = true;
    veh.speedKmh = 210.0f;
    CHECK(bmwcsl::SelectStatusAlert(veh, 90, 85, 70.0f, sev, door) == "M MODE: TRACK");
    CHECK_FALSE(door);
    CHECK(sev == 0);
}

TEST_CASE("BMW Cluster: JSON состояния и проверка Gameface UI")
{
    bmwcsl::ClusterSettings st;
    bmwcsl::TelemetrySnapshot veh;
    veh.inVehicle = true;
    veh.isDriver = true;
    veh.engineOn = true;
    veh.doorsLocked = true;
    veh.beltOn = true;
    veh.speedKmh = 142.0f;
    veh.rpm = 4800.0f;
    veh.fuel = 60.0f;
    veh.maxFuel = 100.0f;
    veh.damage = 0.12f;
    veh.wash = 0.22f;
    veh.gear = 4;

    st.opacityPct = 75;
    st.mapOpacityPct = 90;
    st.bgStyle = bmwcsl::ClusterBgStyle::Oled;
    st.dynamicFade = true;
    st.align = bmwcsl::ClusterAlign::Right;

    const std::string raw = bmwcsl::BuildStateJson(st, veh, true);
    const auto parsed = nlohmann::json::parse(raw);
    CHECK(parsed["visible"] == true);
    CHECK(parsed["theme"] == "standard");
    CHECK(parsed["model_id"] == 0);
    CHECK(parsed["speed"] == 142);
    CHECK(parsed["hp_pct"] == 88);
    CHECK(parsed["clean_pct"] == 78);
    CHECK(parsed["gear"] == "D4");
    CHECK(parsed["opacity"] == 75);
    CHECK(parsed["map_opacity"] == 90);
    CHECK(parsed["bg_style"] == 0);
    CHECK(parsed["dynamic_fade"] == true);
    CHECK(parsed["align"] == 2);
    CHECK_FALSE(parsed.contains("embed_map"));
    CHECK_FALSE(parsed.contains("hide_stock"));
    CHECK_FALSE(parsed.contains("badge"));

    CHECK(bmwcsl::ClampOpacityPct(-5.0) == 0);
    CHECK(bmwcsl::ClampOpacityPct(10.0) == 10);
    CHECK(bmwcsl::ClampOpacityPct(140.0) == bmwcsl::kMaxOpacityPct);
    CHECK(bmwcsl::ClampMapOpacityPct(10.0) == bmwcsl::kMinMapOpacityPct);
    CHECK(bmwcsl::ClampMapOpacityPct(140.0) == bmwcsl::kMaxMapOpacityPct);
    CHECK(bmwcsl::BgStyleOptions().size() == 2u);
    CHECK(bmwcsl::BgStyleFromInt(0) == bmwcsl::ClusterBgStyle::Oled);
    CHECK(bmwcsl::BgStyleFromInt(1) == bmwcsl::ClusterBgStyle::Glass);
    CHECK(bmwcsl::BgStyleFromInt(2) == bmwcsl::ClusterBgStyle::Glass);
    CHECK(bmwcsl::BgStyleFromInt(99) == bmwcsl::ClusterBgStyle::Glass);
    CHECK(bmwcsl::BgStyleFromId("oled") == bmwcsl::ClusterBgStyle::Oled);
    CHECK(bmwcsl::BgStyleFromId("frameless") == bmwcsl::ClusterBgStyle::Glass);
    CHECK(bmwcsl::BgStyleToId(bmwcsl::ClusterBgStyle::Glass) == std::string("glass"));
    CHECK(bmwcsl::AlignFromId("left") == bmwcsl::ClusterAlign::Left);
    CHECK(bmwcsl::AlignFromId("right") == bmwcsl::ClusterAlign::Right);
    CHECK(bmwcsl::AlignFromInt(99) == bmwcsl::ClusterAlign::Center);
    CHECK(bmwcsl::AlignToId(bmwcsl::ClusterAlign::Left) == std::string("left"));

    const std::string htmlCode(ws_assets::ui_cluster_html);
    CHECK(htmlCode.find("M Performance") != std::string::npos);
    CHECK(htmlCode.find("csl-spd-needle") == std::string::npos);
    CHECK(htmlCode.find("csl-rpm-needle") == std::string::npos);
    CHECK(htmlCode.find("csl-fuel-needle") == std::string::npos);
    CHECK(htmlCode.find("csl-temp-needle") == std::string::npos);
    CHECK(htmlCode.find("cslSapphire") == std::string::npos);
    CHECK(htmlCode.find("cslFacetL") == std::string::npos);
    CHECK(htmlCode.find("cslFacetR") == std::string::npos);
    CHECK(htmlCode.find("csl-shell-bg") != std::string::npos);
    CHECK(htmlCode.find("csl-glass-sheen") != std::string::npos);
    CHECK(htmlCode.find("csl-glass-bottom") != std::string::npos);
    CHECK(htmlCode.find("csl-engine-ico") != std::string::npos);
    CHECK(htmlCode.find("csl-belt") != std::string::npos);
    CHECK(htmlCode.find("csl-lock-ico") != std::string::npos);
    CHECK(htmlCode.find("csl-turn-l") != std::string::npos);
    CHECK(htmlCode.find("csl-turn-r") != std::string::npos);

    const std::string pageHtml = bmwcsl::BuildClusterPageHtml();
    const std::string jsCode(ws_assets::ui_cluster_js);
    const std::string resetJs = bmwcsl::BuildClusterResetScript();
    const std::string resetJsDeferred = bmwcsl::BuildClusterResetScript(false);

    CHECK(resetJs.find("__sokolovdsSpeedometersReset(true)") != std::string::npos);
    CHECK(resetJsDeferred.find("__sokolovdsSpeedometersReset(false)") != std::string::npos);
    CHECK(jsCode.find("scheduleSpeedoRestore") != std::string::npos);

    CHECK(jsCode.find("window.Speedometer") != std::string::npos);
    CHECK(jsCode.find(".hud-radmir-radar") != std::string::npos);
    CHECK(jsCode.find(".hud-hassle-map") != std::string::npos);
    CHECK(jsCode.find("smoothZoom") != std::string::npos);
    CHECK(jsCode.find("isRadarScaledNow") != std::string::npos);
    CHECK(jsCode.find("isHudVisibleNow") != std::string::npos);
    CHECK(jsCode.find("isNodeVisible") != std::string::npos);
    CHECK(jsCode.find("leftTurnLight") != std::string::npos);
    CHECK(jsCode.find("rightTurnLight") != std::string::npos);
    CHECK(jsCode.find("readFlag") != std::string::npos);
    CHECK(jsCode.find("removeProperty") != std::string::npos);
    CHECK(jsCode.find("removeAttribute('style')") != std::string::npos);
    CHECK(jsCode.find(">3.0<") == std::string::npos);
    CHECK(jsCode.find("renderBadge") == std::string::npos);

    CHECK(pageHtml.find("z-index: 2;") != std::string::npos);
    CHECK(pageHtml.find("z-index: 90000;") == std::string::npos);
    CHECK(pageHtml.find("rh-dyn-svg") != std::string::npos);
    CHECK(pageHtml.find("rh-dyn-content") != std::string::npos);
    CHECK(pageHtml.find("bmw-csl-svg-hidden") != std::string::npos);
    CHECK(pageHtml.find("#bmw-csl-svg.bmw-csl-svg-hidden") != std::string::npos);
    CHECK(pageHtml.find("id=\"stdBg\"") != std::string::npos);
    CHECK(pageHtml.find("id=\"mbCh\"") != std::string::npos);
    CHECK(pageHtml.find("id=\"vagHalo\"") != std::string::npos);
    CHECK(jsCode.find("setSvgVisible") != std::string::npos);
    CHECK(jsCode.find("style.display") != std::string::npos);
    CHECK(jsCode.find("mountClusterIntoHud") != std::string::npos);
    CHECK(jsCode.find("restoreClusterHost") != std::string::npos);
    CHECK(jsCode.find("clearModChildren") != std::string::npos);
    CHECK(jsCode.find("line.setAttribute('data-ws-mod', MOD_ID)") != std::string::npos);
    CHECK(jsCode.find("txt.setAttribute('data-ws-mod', MOD_ID)") != std::string::npos);
    CHECK(jsCode.find("data-ws-mod-hide") != std::string::npos);
    CHECK(jsCode.find("data-ws-mod-radar") != std::string::npos);
    CHECK(jsCode.find("isPageDetached") != std::string::npos);
    const size_t syncHudPos = jsCode.find("function syncGameHud(");
    REQUIRE(syncHudPos != std::string::npos);
    const size_t syncHudEnd = jsCode.find("function pad2(", syncHudPos);
    REQUIRE(syncHudEnd != std::string::npos);
    const std::string syncHudBody = jsCode.substr(syncHudPos, syncHudEnd - syncHudPos);
    CHECK(syncHudBody.find("setAttribute('data-ws-mod'") == std::string::npos);
    CHECK(resetJs.find("data-ws-mod-radar") != std::string::npos);
    CHECK(resetJs.find("data-ws-mod-hide") != std::string::npos);

    const std::string themesCode(ws_assets::ui_themes_js);
    CHECK(themesCode.find("sokolovds.speedometers") != std::string::npos);
    CHECK(themesCode.find("n.setAttribute('data-ws-mod', MOD_ID)") != std::string::npos);
    CHECK(themesCode.find("data-ws-mod") != std::string::npos);
    CHECK(jsCode.find("zIndex = '1'") != std::string::npos);
    CHECK(jsCode.find("89999") == std::string::npos);
    CHECK(jsCode.find("root.querySelector('#csl-") == std::string::npos);
    CHECK(resetJs.find("data-ws-page") != std::string::npos);
    CHECK(resetJsDeferred.find("data-ws-page") != std::string::npos);

    const std::string themesJs(ws_assets::ui_themes_js);
    CHECK(themesJs.find("__sokolovdsClusterThemes") != std::string::npos);
    CHECK(themesJs.find("alertTxt") == std::string::npos);
    CHECK(themesJs.find("standard:") != std::string::npos);
    CHECK(themesJs.find("mercedes:") != std::string::npos);
    CHECK(themesJs.find("vag:") != std::string::npos);
    CHECK(themesJs.find("mercSpeedToFrac") != std::string::npos);
    CHECK(themesJs.find("vagSpeedToFrac") != std::string::npos);

    CheckGamefaceCssSafe(pageHtml);
    CheckGamefaceCssSafe(jsCode);
    CheckGamefaceCssSafe(themesJs);
    CheckScriptAndGlyphSafety(pageHtml);
    CheckScriptAndGlyphSafety(jsCode);
    CheckScriptAndGlyphSafety(themesJs);
    CheckScriptAndGlyphSafety(resetJs);
    CheckScriptAndGlyphSafety(resetJsDeferred);
}

TEST_CASE("Multi-Cluster: таблица model_id, режимы тем и форматирование")
{
    constexpr size_t n = sizeof(bmwcsl::kVehicleThemeDb) / sizeof(bmwcsl::kVehicleThemeDb[0]);
    CHECK(n == 170u);
    for (size_t i = 1; i < n; ++i) {
        CHECK(bmwcsl::kVehicleThemeDb[i - 1].modelId < bmwcsl::kVehicleThemeDb[i].modelId);
    }

    // BMW
    CHECK(bmwcsl::LookupVehicleTheme(466) == bmwcsl::ClusterTheme::Bmw);
    CHECK(bmwcsl::LookupVehicleTheme(15108) == bmwcsl::ClusterTheme::Bmw); // bmw97f (BMW X3M F97)
    CHECK(bmwcsl::LookupVehicleTheme(15122) == bmwcsl::ClusterTheme::Bmw);
    CHECK(bmwcsl::LookupVehicleTheme(15197) == bmwcsl::ClusterTheme::Bmw); // bmw6m12f (BMW M6 F12)
    CHECK(bmwcsl::LookupVehicleTheme(15210) == bmwcsl::ClusterTheme::Bmw);
    CHECK(bmwcsl::LookupVehicleTheme(15653) == bmwcsl::ClusterTheme::Bmw);
    CHECK(bmwcsl::LookupVehicleTheme(15659) == bmwcsl::ClusterTheme::Bmw);
    CHECK(bmwcsl::LookupVehicleTheme(17433) == bmwcsl::ClusterTheme::Bmw);
    CHECK(bmwcsl::LookupVehicleTheme(17465) == bmwcsl::ClusterTheme::Bmw);

    // Mercedes + Maybach + W126 (529), без ЗИЛ «Чайка» (580)
    CHECK(bmwcsl::LookupVehicleTheme(402) == bmwcsl::ClusterTheme::Mercedes);
    CHECK(bmwcsl::LookupVehicleTheme(529) == bmwcsl::ClusterTheme::Mercedes);
    CHECK(bmwcsl::LookupVehicleTheme(15199) == bmwcsl::ClusterTheme::Mercedes); // mb212e (Mercedes W212)
    CHECK(bmwcsl::LookupVehicleTheme(15280) == bmwcsl::ClusterTheme::Mercedes);
    CHECK(bmwcsl::LookupVehicleTheme(15645) == bmwcsl::ClusterTheme::Mercedes);
    CHECK(bmwcsl::LookupVehicleTheme(15678) == bmwcsl::ClusterTheme::Mercedes);
    CHECK(bmwcsl::LookupVehicleTheme(17445) == bmwcsl::ClusterTheme::Mercedes);
    CHECK(bmwcsl::LookupVehicleTheme(580) == bmwcsl::ClusterTheme::Standard);

    // VAG (Audi + VW + Skoda); por970ts (15200, Porsche Panamera) -> Standard
    CHECK(bmwcsl::LookupVehicleTheme(405) == bmwcsl::ClusterTheme::Vag);
    CHECK(bmwcsl::LookupVehicleTheme(589) == bmwcsl::ClusterTheme::Vag);
    CHECK(bmwcsl::LookupVehicleTheme(445) == bmwcsl::ClusterTheme::Vag);
    CHECK(bmwcsl::LookupVehicleTheme(15200) == bmwcsl::ClusterTheme::Standard);
    CHECK(bmwcsl::LookupVehicleTheme(15655) == bmwcsl::ClusterTheme::Vag);
    CHECK(bmwcsl::LookupVehicleTheme(17450) == bmwcsl::ClusterTheme::Vag);
    CHECK(bmwcsl::LookupVehicleTheme(17460) == bmwcsl::ClusterTheme::Vag);

    // Остальные и невалидные ID -> Standard
    CHECK(bmwcsl::LookupVehicleTheme(0) == bmwcsl::ClusterTheme::Standard);
    CHECK(bmwcsl::LookupVehicleTheme(-1) == bmwcsl::ClusterTheme::Standard);
    CHECK(bmwcsl::LookupVehicleTheme(439) == bmwcsl::ClusterTheme::Standard);
    CHECK(bmwcsl::LookupVehicleTheme(597) == bmwcsl::ClusterTheme::Standard);
    CHECK(bmwcsl::LookupVehicleTheme(70000) == bmwcsl::ClusterTheme::Standard);

    // Режимы тем и настройки
    CHECK(bmwcsl::ThemeModeOptions().size() == 5u);
    CHECK(bmwcsl::ThemeModeFromInt(0) == bmwcsl::ClusterThemeMode::Auto);
    CHECK(bmwcsl::ThemeModeFromInt(1) == bmwcsl::ClusterThemeMode::Standard);
    CHECK(bmwcsl::ThemeModeFromInt(2) == bmwcsl::ClusterThemeMode::Bmw);
    CHECK(bmwcsl::ThemeModeFromInt(3) == bmwcsl::ClusterThemeMode::Mercedes);
    CHECK(bmwcsl::ThemeModeFromInt(4) == bmwcsl::ClusterThemeMode::Vag);
    CHECK(bmwcsl::ThemeModeFromInt(99) == bmwcsl::ClusterThemeMode::Auto);
    CHECK(bmwcsl::ThemeModeFromId("mercedes") == bmwcsl::ClusterThemeMode::Mercedes);
    CHECK(bmwcsl::ThemeModeFromId("unknown") == bmwcsl::ClusterThemeMode::Auto);
    CHECK(bmwcsl::ThemeModeToId(bmwcsl::ClusterThemeMode::Vag) == std::string("vag"));

    CHECK(bmwcsl::ResolveEffectiveTheme(bmwcsl::ClusterThemeMode::Auto, 402) == bmwcsl::ClusterTheme::Mercedes);
    CHECK(bmwcsl::ResolveEffectiveTheme(bmwcsl::ClusterThemeMode::Bmw, 402) == bmwcsl::ClusterTheme::Bmw);
    CHECK(bmwcsl::ResolveEffectiveTheme(bmwcsl::ClusterThemeMode::Standard, 466) == bmwcsl::ClusterTheme::Standard);
    CHECK(bmwcsl::ResolveEffectiveTheme(bmwcsl::ClusterThemeMode::Mercedes, 405) == bmwcsl::ClusterTheme::Mercedes);
    CHECK(bmwcsl::ResolveEffectiveTheme(bmwcsl::ClusterThemeMode::Vag, 0) == bmwcsl::ClusterTheme::Vag);

    // Передачи и JSON по темам
    CHECK(bmwcsl::FormatGearForTheme(bmwcsl::ClusterTheme::Bmw, 4, 120.0f, true) == "M4");
    CHECK(bmwcsl::FormatGearForTheme(bmwcsl::ClusterTheme::Mercedes, 6, 150.0f, true) == "6");
    CHECK(bmwcsl::FormatGearForTheme(bmwcsl::ClusterTheme::Vag, 4, 120.0f, true) == "D4");
    CHECK(bmwcsl::FormatGearForTheme(bmwcsl::ClusterTheme::Standard, 4, 120.0f, true) == "D4");
    CHECK(bmwcsl::FormatGearForTheme(bmwcsl::ClusterTheme::Mercedes, 0, 0.0f, false) == "P");

    bmwcsl::ClusterSettings st;
    bmwcsl::TelemetrySnapshot veh;
    veh.inVehicle = true;
    veh.isDriver = true;
    veh.engineOn = true;
    veh.doorsLocked = true;
    veh.beltOn = true;
    veh.fuel = 80.0f;
    veh.maxFuel = 100.0f;
    veh.gear = 6;
    veh.speedKmh = 152.0f;
    veh.modelId = 402;
    const auto mbJson = nlohmann::json::parse(bmwcsl::BuildStateJson(st, veh, true));
    CHECK(mbJson["theme"] == "mercedes");
    CHECK(mbJson["model_id"] == 402);
    CHECK(mbJson["gear"] == "6");
    CHECK(mbJson["alert_text"] == "SPORT");

    veh.modelId = 405;
    const auto vagJson = nlohmann::json::parse(bmwcsl::BuildStateJson(st, veh, true));
    CHECK(vagJson["theme"] == "vag");
    CHECK(vagJson["gear"] == "D6");
    CHECK(vagJson["alert_text"] == "READY");

    veh.modelId = 466;
    const auto bmwJson = nlohmann::json::parse(bmwcsl::BuildStateJson(st, veh, true));
    CHECK(bmwJson["theme"] == "bmw");
    CHECK(bmwJson["gear"] == "M6");
    CHECK(bmwJson["alert_text"] == "M DRIVE READY");
}

TEST_CASE("ClusterPlugin: отложенный ui_page_hide не стирает сброс спидометра и корректно обрабатывает повторный вход")
{
    testutil::FakeHost fh;
    bmwcsl::ClusterPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);

    auto makeCar = [](int32_t modelId, bool inVeh, bool isDriver) {
        WsVehicleState st{};
        st.struct_size = sizeof(WsVehicleState);
        st.vehicle_type = WS_VEH_TYPE_AUTOMOBILE;
        st.model_id = modelId;
        st.in_vehicle = inVeh ? 1u : 0u;
        st.is_driver = isDriver ? 1u : 0u;
        st.engine_on = 1u;
        st.doors_locked = 1u;
        return st;
    };

    // 1. Вход в BMW X3M F97 (15108): show + 2 скрипта + veh(visible=true, theme=bmw)
    fh.ResetCounters();
    fh.TriggerVehicle(WS_VEH_EV_ENTER, makeCar(15108, true, true));
    CHECK(fh.IsPageShown(bmwcsl::kPageId));
    CHECK(fh.showCount == 1);
    CHECK(fh.hideCount == 0);
    CHECK(fh.pageEvalCount == 2);
    REQUIRE(fh.msgCount == 1);
    REQUIRE(!fh.allOps.empty());
    const auto enterJson = nlohmann::json::parse(fh.allOps.back().payload);
    CHECK(enterJson["visible"] == true);
    CHECK(enterJson["theme"] == "bmw");
    CHECK(enterJson["model_id"] == 15108);

    // 2. Выход из авто: ui_page_hide НЕ вызывается сразу, pendingOps не стёрты
    fh.ResetCounters();
    fh.pendingOps[bmwcsl::kPageId].clear();
    fh.TriggerVehicle(WS_VEH_EV_EXIT, makeCar(15108, false, false));
    CHECK(fh.IsPageShown(bmwcsl::kPageId));
    CHECK(fh.hideCount == 0);
    CHECK(fh.delayedScheduleCount == 1);
    CHECK(fh.lastDelayMs == 200u);
    REQUIRE(fh.pendingOps[bmwcsl::kPageId].size() == 2u);
    CHECK(fh.pendingOps[bmwcsl::kPageId][0].isMessage);
    CHECK(nlohmann::json::parse(fh.pendingOps[bmwcsl::kPageId][0].payload)["visible"] == false);
    CHECK_FALSE(fh.pendingOps[bmwcsl::kPageId][1].isMessage);
    CHECK(fh.pendingOps[bmwcsl::kPageId][1].payload.find("__sokolovdsSpeedometersReset(false)") != std::string::npos);

    // После срабатывания таймера и переброса на игровой поток вызывается ui_page_hide
    fh.FlushDelayed();
    CHECK(fh.hideCount == 0);
    CHECK(fh.IsPageShown(bmwcsl::kPageId));
    fh.FlushMain();
    CHECK(fh.hideCount == 1);
    CHECK_FALSE(fh.IsPageShown(bmwcsl::kPageId));

    // 3. Повторный вход до истечения 200 мс: старый таймер не должен скрыть страницу
    fh.ResetCounters();
    fh.TriggerVehicle(WS_VEH_EV_ENTER, makeCar(15108, true, true));
    CHECK(fh.showCount == 1);
    CHECK(fh.pageEvalCount == 2);
    CHECK(fh.IsPageShown(bmwcsl::kPageId));

    fh.ResetCounters();
    fh.TriggerVehicle(WS_VEH_EV_EXIT, makeCar(15108, false, false));
    CHECK(fh.hideCount == 0);
    CHECK(fh.IsPageShown(bmwcsl::kPageId));

    fh.ResetCounters();
    fh.TriggerVehicle(WS_VEH_EV_ENTER, makeCar(15108, true, true));
    CHECK(fh.showCount == 0);
    CHECK(fh.pageEvalCount == 0);
    CHECK(fh.msgCount == 1);
    CHECK(nlohmann::json::parse(fh.allOps.back().payload)["visible"] == true);

    fh.FlushDelayed();
    fh.FlushMain();
    CHECK(fh.hideCount == 0);
    CHECK(fh.IsPageShown(bmwcsl::kPageId));

    // 4. Выключение enabled во время езды: мгновенный сброс в скрипте и отложенный hide
    fh.ResetCounters();
    fh.pendingOps[bmwcsl::kPageId].clear();
    fh.TriggerSetting(bmwcsl::kPrefEnabled, 0.0);
    CHECK(fh.hideCount == 0);
    CHECK(fh.IsPageShown(bmwcsl::kPageId));
    REQUIRE(fh.pendingOps[bmwcsl::kPageId].size() == 2u);
    CHECK(fh.pendingOps[bmwcsl::kPageId][1].payload.find("__sokolovdsSpeedometersReset(true)") != std::string::npos);
    fh.FlushDelayed();
    fh.FlushMain();
    CHECK(fh.hideCount == 1);
    CHECK_FALSE(fh.IsPageShown(bmwcsl::kPageId));

    // 5. Shutdown отменяет отложенный таймер и чисто выгружает страницу
    fh.TriggerSetting(bmwcsl::kPrefEnabled, 1.0);
    fh.TriggerVehicle(WS_VEH_EV_ENTER, makeCar(15108, true, true));
    fh.ResetCounters();
    fh.TriggerVehicle(WS_VEH_EV_EXIT, makeCar(15108, false, false));
    CHECK_FALSE(fh.delayedTasks.empty());
    plugin.Shutdown();
    CHECK(fh.delayedTasks.empty());
    CHECK(fh.hideCount == 1);
    CHECK_FALSE(fh.IsPageShown(bmwcsl::kPageId));
}
