#include <doctest/doctest.h>

#include <cstring>
#include <limits>
#include <ostream>
#include <string>

#include "core/clock_logic.hpp"

namespace {

bool IsAscii(const std::string& s)
{
    for (unsigned char c : s) {
        if (c >= 0x80u) return false;
    }
    return true;
}

void CheckGamefaceCss(const std::string& text)
{
    // Запрещённые паттерны Coherent Gameface (.agents/rules/gameface-ui.md)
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

void CheckScriptSafety(const std::string& text)
{
    // Хост принимает скрипт до 65536 байт
    CHECK(text.size() < 32000u);

    // Запрещённые Unicode-глифы, дающие квадраты в шрифте игры
    CHECK(text.find("\xC2\xB7") == std::string::npos);     // ·
    CHECK(text.find("\xE2\x88\x92") == std::string::npos); // −
    CHECK(text.find("\xE2\x89\xA4") == std::string::npos); // ≤
    CHECK(text.find("\xE2\x89\xA5") == std::string::npos); // ≥
    CHECK(text.find("\xE2\x86\x92") == std::string::npos); // →
    CHECK(text.find("\xE2\x86\x90") == std::string::npos); // ←
    CHECK(text.find("\xE2\x86\xBA") == std::string::npos); // ↺
    CHECK(text.find("\xE2\x82\xBD") == std::string::npos); // ₽

    // Строки запрещённых паттернов собраны конкатенацией, чтобы сканер исходников не срабатывал на тест
    const std::string badEval = std::string("ev") + "al(";
    const std::string badNewFn = std::string("new Func") + "tion(";
    const std::string badFetch = std::string("fet") + "ch(";
    const std::string badXhr = std::string("XMLHttp") + "Request";
    const std::string badWs = std::string("Web") + "Socket";
    const std::string badScriptTag = std::string("<scr") + "ipt";
    const std::string badHttp = std::string("ht") + "tp://";
    const std::string badHttps = std::string("ht") + "tps://";
    const std::string badMutObs = std::string("Mutation") + "Observer";

    CHECK(text.find(badEval) == std::string::npos);
    CHECK(text.find(badNewFn) == std::string::npos);
    CHECK(text.find(badFetch) == std::string::npos);
    CHECK(text.find(badXhr) == std::string::npos);
    CHECK(text.find(badWs) == std::string::npos);
    CHECK(text.find(badScriptTag) == std::string::npos);
    CHECK(text.find(badHttp) == std::string::npos);
    CHECK(text.find(badHttps) == std::string::npos);
    CHECK(text.find(badMutObs) == std::string::npos);
    CHECK(text.find("marginBottom") == std::string::npos);
    CHECK(text.find("translateY(-") == std::string::npos);
}

} // namespace

TEST_CASE("Часы sokolovds.clock: HTML и скрипты безопасны для Gameface и CI")
{
    const std::string hudHtml = wsclock::ClockPageHtml();
    const std::string hudInit = wsclock::ClockInitScript(true, 15, wsclock::ClockStyle::Workshop, wsclock::ClockPos::UnderMap);
    const std::string hudSet = wsclock::ClockSetScript(true, 18, wsclock::ClockStyle::Reseller, wsclock::ClockPos::BottomCenter);
    const std::string hudReset = wsclock::ClockResetLiftScript();

    CHECK(IsAscii(hudHtml));
    CHECK(IsAscii(hudInit));
    CHECK(IsAscii(hudSet));
    CHECK(IsAscii(hudReset));

    CheckGamefaceCss(hudHtml);
    CheckScriptSafety(hudHtml);
    CheckScriptSafety(hudInit);
    CheckScriptSafety(hudSet);
    CheckScriptSafety(hudReset);
}

TEST_CASE("Часы sokolovds.clock: страница HUD")
{
    const std::string html = wsclock::ClockPageHtml();

    CHECK(html.find("id=\"sokolovds-clock\"") != std::string::npos);
    CHECK(html.find("id=\"sokolovds-clock-frame\"") != std::string::npos);
    CHECK(html.find("id=\"sokolovds-clock-body\"") != std::string::npos);
    CHECK(html.find("id=\"sokolovds-clock-ico\"") != std::string::npos);
    CHECK(html.find("id=\"sokolovds-clock-txt\"") != std::string::npos);
    CHECK(html.find("id=\"sokolovds-clock-hms\"") != std::string::npos);
    CHECK(html.find("id=\"sokolovds-clock-ms\"") != std::string::npos);
    CHECK(html.find("data-ws-mod=\"sokolovds.clock\"") != std::string::npos);
    CHECK(html.find(".wsclk-hassle") != std::string::npos);
    CHECK(html.find(".wsclk-workshop") != std::string::npos);
    CHECK(html.find(".wsclk-reseller") != std::string::npos);
    CHECK(html.find("'Hassle Open Sans'") != std::string::npos);
}

TEST_CASE("Часы sokolovds.clock: контракт init-скрипта")
{
    const std::string js = wsclock::ClockInitScript(true, 15);

    CHECK(js.find("}))(") == std::string::npos);
    CHECK(js.size() >= 15u);
    CHECK(js.substr(js.size() - 15u) == "})(1,15,0,0,1);");

    CHECK(js.find("window.sokolovdsClockSet") != std::string::npos);
    CHECK(js.find("window.__sokolovdsClockResetLift") != std::string::npos);
    CHECK(js.find("window.__sokolovdsClockIv") != std::string::npos);
    CHECK(js.find("root.__sokolovdsClockReady") != std::string::npos);
    CHECK(js.find("TICK_MS = 25") != std::string::npos);
    CHECK(js.find("setInterval(tick, TICK_MS)") != std::string::npos);
    CHECK(js.find("clearInterval(") != std::string::npos);
    CHECK(js.find("interface('Hud')") != std::string::npos);
    CHECK(js.find("data-ws-mod-lift") != std::string::npos);
    CHECK(js.find(".hud-radmir-radar") != std::string::npos);
    CHECK(js.find(".hud-hassle-radar__map") != std::string::npos);
}

TEST_CASE("Часы sokolovds.clock: сериализация и валидация стиля и расположения")
{
    CHECK(std::string(wsclock::StyleToId(wsclock::ClockStyle::Hassle)) == "hassle");
    CHECK(std::string(wsclock::StyleToId(wsclock::ClockStyle::Workshop)) == "workshop");
    CHECK(std::string(wsclock::StyleToId(wsclock::ClockStyle::Reseller)) == "reseller");

    CHECK(wsclock::StyleFromId("hassle") == wsclock::ClockStyle::Hassle);
    CHECK(wsclock::StyleFromId("workshop") == wsclock::ClockStyle::Workshop);
    CHECK(wsclock::StyleFromId("reseller") == wsclock::ClockStyle::Reseller);
    CHECK(wsclock::StyleFromId("") == wsclock::ClockStyle::Hassle);
    CHECK(wsclock::StyleFromId("unknown") == wsclock::ClockStyle::Hassle);

    CHECK(wsclock::StyleFromInt(0) == wsclock::ClockStyle::Hassle);
    CHECK(wsclock::StyleFromInt(1) == wsclock::ClockStyle::Workshop);
    CHECK(wsclock::StyleFromInt(2) == wsclock::ClockStyle::Reseller);
    CHECK(wsclock::StyleFromInt(-1) == wsclock::ClockStyle::Hassle);
    CHECK(wsclock::StyleFromInt(99) == wsclock::ClockStyle::Hassle);

    CHECK(std::string(wsclock::PosToId(wsclock::ClockPos::BottomCenter)) == "bottom_center");
    CHECK(std::string(wsclock::PosToId(wsclock::ClockPos::UnderMap)) == "under_map");

    CHECK(wsclock::PosFromId("bottom_center") == wsclock::ClockPos::BottomCenter);
    CHECK(wsclock::PosFromId("under_map") == wsclock::ClockPos::UnderMap);
    CHECK(wsclock::PosFromId("") == wsclock::ClockPos::BottomCenter);
    CHECK(wsclock::PosFromId("top_right") == wsclock::ClockPos::BottomCenter);

    CHECK(wsclock::PosFromInt(0) == wsclock::ClockPos::BottomCenter);
    CHECK(wsclock::PosFromInt(1) == wsclock::ClockPos::UnderMap);
    CHECK(wsclock::PosFromInt(5) == wsclock::ClockPos::BottomCenter);
}

TEST_CASE("Часы sokolovds.clock: пункты выпадающих списков совпадают с enum")
{
    const auto st = wsclock::StyleOptions();
    REQUIRE(st.size() == 3u);
    CHECK(wsclock::StyleFromInt(0) == wsclock::ClockStyle::Hassle);
    CHECK(st[0] == "Hassle");
    CHECK(st[1] == "Workshop");
    CHECK(st[2] == "Reseller Helper");
    const auto po = wsclock::PosOptions();
    REQUIRE(po.size() == 2u);
    CHECK(wsclock::PosFromInt(1) == wsclock::ClockPos::UnderMap);
}

TEST_CASE("Часы sokolovds.clock: границы размера 12..30, дефолт 15 и скрипты")
{
    CHECK(wsclock::kDefaultHideWithHud == true);
    CHECK(wsclock::SanitizeSize(12) == 12);
    CHECK(wsclock::SanitizeSize(24) == 24);
    CHECK(wsclock::SanitizeSize(30) == 30);
    CHECK(wsclock::SanitizeSize(11) == 15);
    CHECK(wsclock::SanitizeSize(31) == 15);
    CHECK(wsclock::SanitizeSize(-5) == 15);

    CHECK(wsclock::SizeFromPref(20.0) == 20);
    CHECK(wsclock::SizeFromPref(19.6) == 20);
    CHECK(wsclock::SizeFromPref(7.0) == 15);
    CHECK(wsclock::SizeFromPref(99.0) == 15);
    CHECK(wsclock::SizeFromPref(std::numeric_limits<double>::quiet_NaN()) == 15);
    CHECK(wsclock::SizeFromPref(std::numeric_limits<double>::infinity()) == 15);

    CHECK(wsclock::ClampSize(5.0) == 12);
    CHECK(wsclock::ClampSize(18.4) == 18);
    CHECK(wsclock::ClampSize(42.0) == 30);
    CHECK(wsclock::ClampSize(std::numeric_limits<double>::quiet_NaN()) == 15);

    const std::string on24 = wsclock::ClockInitScript(true, 24, wsclock::ClockStyle::Workshop, wsclock::ClockPos::UnderMap, true);
    CHECK(on24.substr(on24.size() - 14u) == ")(1,24,1,1,1);");
    const std::string off12 = wsclock::ClockInitScript(false, 12, wsclock::ClockStyle::Hassle, wsclock::ClockPos::BottomCenter, false);
    CHECK(off12.substr(off12.size() - 14u) == ")(0,12,0,0,0);");
    const std::string low = wsclock::ClockInitScript(true, 7, wsclock::ClockStyle::Reseller, wsclock::ClockPos::UnderMap);
    CHECK(low.substr(low.size() - 14u) == ")(1,15,2,1,1);");

    CHECK(wsclock::ClockSetScript(true, 20, wsclock::ClockStyle::Workshop, wsclock::ClockPos::UnderMap, true) ==
          "try{if(window.sokolovdsClockSet)window.sokolovdsClockSet(1,20,1,1,1)}catch(e){}");
    CHECK(wsclock::ClockSetScript(false, 5, wsclock::ClockStyle::Hassle, wsclock::ClockPos::BottomCenter, false) ==
          "try{if(window.sokolovdsClockSet)window.sokolovdsClockSet(0,15,0,0,0)}catch(e){}");
    CHECK(wsclock::ClockResetLiftScript() ==
          "try{if(window.__sokolovdsClockResetLift)window.__sokolovdsClockResetLift();}catch(e){}");
}

TEST_CASE("Часы sokolovds.clock: встроенные ассеты build.embed (ws_embedded_assets.hpp)")
{
    CHECK(ws_assets::kCount == 3u);
    CHECK(ws_assets::Get("ui/clock_hud.html") == ws_assets::ui_clock_hud_html);
    CHECK(ws_assets::GetCStr("ui/clock_hud.html") == ws_assets::ui_clock_hud_html_cstr);
    CHECK(std::strlen(ws_assets::ui_clock_hud_js_cstr) == ws_assets::ui_clock_hud_js.size());
    CHECK(ws_assets::Get("ui/missing.html").empty());
    CHECK(ws_assets::GetCStr("ui/missing.html") == nullptr);

    for (std::size_t i = 0; i < ws_assets::kCount; ++i) {
        CHECK(ws_assets::kAll[i].content.find('\r') == std::string_view::npos);
        CHECK(std::strlen(ws_assets::kAll[i].c_str) == ws_assets::kAll[i].content.size());
    }
}
