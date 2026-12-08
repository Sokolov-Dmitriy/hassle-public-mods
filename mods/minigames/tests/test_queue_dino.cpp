#include <doctest/doctest.h>

#include <cstring>
#include <limits>
#include <ostream>
#include <string>

#include "core/queue_dino.hpp"

namespace {

bool IsAscii(const std::string& s)
{
    for (unsigned char c : s) {
        if (c >= 0x80u) return false;
    }
    return true;
}

void CheckSafeForGamefaceAndCi(const std::string& text)
{
    CHECK(text.size() < 65536u);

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

    // Запрещённые Unicode-глифы, дающие квадраты в шрифте игры
    CHECK(text.find("\xC2\xB7") == std::string::npos);     // ·
    CHECK(text.find("\xE2\x88\x92") == std::string::npos); // −
    CHECK(text.find("\xE2\x89\xA4") == std::string::npos); // ≤
    CHECK(text.find("\xE2\x89\xA5") == std::string::npos); // ≥
    CHECK(text.find("\xE2\x86\x92") == std::string::npos); // →
    CHECK(text.find("\xE2\x86\x90") == std::string::npos); // ←
    CHECK(text.find("\xE2\x86\x91") == std::string::npos); // ↑
    CHECK(text.find("\xE2\x86\x93") == std::string::npos); // ↓
    CHECK(text.find("\xE2\x86\xBA") == std::string::npos); // ↺
    CHECK(text.find("\xE2\x82\xBD") == std::string::npos); // ₽

    // Строки запрещённых паттернов собраны конкатенацией, чтобы сканер исходников не срабатывал на тест
    const std::string badEval = std::string("ev") + "al(";
    const std::string badNewFn = std::string("new Func") + "tion(";
    const std::string badFetch = std::string("fet") + "ch(";
    const std::string badXhr = std::string("XMLHttp") + "Request";
    const std::string badWs = std::string("Web") + "Socket";
    const std::string badMut = std::string("Mutation") + "Observer";
    const std::string badScriptTag = std::string("<scr") + "ipt";
    const std::string badHttp = std::string("ht") + "tp://";
    const std::string badHttps = std::string("ht") + "tps://";

    CHECK(text.find(badEval) == std::string::npos);
    CHECK(text.find(badNewFn) == std::string::npos);
    CHECK(text.find(badFetch) == std::string::npos);
    CHECK(text.find(badXhr) == std::string::npos);
    CHECK(text.find(badWs) == std::string::npos);
    CHECK(text.find(badMut) == std::string::npos);
    CHECK(text.find(badScriptTag) == std::string::npos);
    CHECK(text.find(badHttp) == std::string::npos);
    CHECK(text.find(badHttps) == std::string::npos);
}

} // namespace

TEST_CASE("sokolovds.minigames: разбор места в очереди из чата")
{
    CHECK(wsminigames::ParseQueuePlace("[15:27:47] На сервере нет свободных мест. У вас {FCD227}44 место{FFFFFF} в очереди") == 44);
    CHECK(wsminigames::ParseQueuePlace("На сервере нет свободных мест. У вас 1 место в очереди") == 1);
    CHECK(wsminigames::ParseQueuePlace("На сервере нет свободных мест. У вас 13 место\xC2\xA0в очереди") == 13);
    CHECK(wsminigames::ParseQueuePlace("На сервере нет свободных мест. У вас 0 место в очереди") == 0);
    CHECK(wsminigames::ParseQueuePlace("На сервере нет актуальной версии") == 0);
    CHECK(wsminigames::ParseQueuePlace("На сервере нет свободных мест. У вас место в очереди") == 0);
    CHECK(wsminigames::ParseQueuePlace("") == 0);
}

TEST_CASE("sokolovds.minigames: показ игры по порогу (дефолт 20) и удержание до входа")
{
    wsminigames::QueueDinoState st;
    using A = wsminigames::QueueDinoState::Action;

    CHECK(st.OnQueuePlace(0, true, 20) == A::None);
    CHECK(st.OnQueuePlace(20, true, 20) == A::None);
    CHECK_FALSE(st.active);

    CHECK(st.OnQueuePlace(21, true, 20) == A::Show);
    CHECK(st.active);

    CHECK(st.OnQueuePlace(15, true, 20) == A::Update);
    CHECK(st.active);

    CHECK(st.OnLeaveQueue() == A::Hide);
    CHECK_FALSE(st.active);
    CHECK(st.lastPlace == 0);

    CHECK(st.OnQueuePlace(15, true, 20) == A::None);
    CHECK_FALSE(st.active);
}

TEST_CASE("sokolovds.minigames: порог 0, переключение настроек и предпросмотр")
{
    wsminigames::QueueDinoState st;
    using A = wsminigames::QueueDinoState::Action;

    CHECK(st.OnQueuePlace(1, true, 0) == A::Show);
    CHECK(st.active);

    CHECK(st.OnSettingsChanged(false, 0) == A::Hide);
    CHECK_FALSE(st.active);

    CHECK(st.OnSettingsChanged(true, 0) == A::Show);
    CHECK(st.active);

    CHECK(st.OnSettingsChanged(false, 0) == A::Hide);
    CHECK(st.TogglePreview(false, 20) == A::Show);
    CHECK(st.preview);
    CHECK(st.active);

    CHECK(st.TogglePreview(false, 20) == A::Hide);
    CHECK_FALSE(st.preview);
    CHECK_FALSE(st.active);

    CHECK(st.OnQueuePlace(35, true, 20) == A::Show);
    CHECK(st.active);
    st.OnDismissed();
    CHECK_FALSE(st.active);
    CHECK(st.dismissed);
    CHECK(st.OnQueuePlace(30, true, 20) == A::None);
    CHECK(st.OnSettingsChanged(true, 10) == A::None);
    CHECK(st.TogglePreview(true, 20) == A::Show);
    CHECK_FALSE(st.dismissed);
    CHECK(st.OnLeaveQueue() == A::Hide);
    CHECK_FALSE(st.dismissed);
}

TEST_CASE("sokolovds.minigames: валидация порога 0..200 и дефолт 20")
{
    CHECK(wsminigames::kDefaultEnabled == true);
    CHECK(wsminigames::kDefaultThreshold == 20);
    CHECK(wsminigames::SanitizeThreshold(0) == 0);
    CHECK(wsminigames::SanitizeThreshold(20) == 20);
    CHECK(wsminigames::SanitizeThreshold(200) == 200);
    CHECK(wsminigames::SanitizeThreshold(-1) == 20);
    CHECK(wsminigames::SanitizeThreshold(201) == 20);

    CHECK(wsminigames::ClampThreshold(-5.0) == 0);
    CHECK(wsminigames::ClampThreshold(42.4) == 42);
    CHECK(wsminigames::ClampThreshold(500.0) == 200);
    CHECK(wsminigames::ClampThreshold(std::numeric_limits<double>::quiet_NaN()) == 20);

    CHECK(wsminigames::ThresholdFromPref(15.0) == 15);
    CHECK(wsminigames::ThresholdFromPref(250.0) == 20);
    CHECK(wsminigames::ThresholdFromPref(std::numeric_limits<double>::infinity()) == 20);
}

TEST_CASE("sokolovds.minigames: HTML, CSS и JS безопасны для Gameface и CI")
{
    const std::string html = wsminigames::DinoPageHtml();
    const std::string initJs = wsminigames::DinoInitScript(true, 20);
    const std::string initJsDism = wsminigames::DinoInitScript(true, 20, true);
    const std::string cfgJs = wsminigames::DinoSetCfgScript(false, 35);
    const std::string qJs = wsminigames::DinoSetQueueScript(44);
    const std::string hideJs = wsminigames::DinoHideScript();
    const std::string prevJs = wsminigames::DinoPreviewScript(true);
    const std::string stopJs = wsminigames::DinoCleanupScript();

    CHECK(IsAscii(std::string(ws_assets::ui_dino_overlay_css)));
    CHECK(IsAscii(std::string(ws_assets::ui_dino_overlay_js)));
    CHECK(IsAscii(initJs));
    CHECK(IsAscii(initJsDism));
    CHECK(IsAscii(cfgJs));
    CHECK(IsAscii(qJs));
    CHECK(IsAscii(hideJs));
    CHECK(IsAscii(prevJs));
    CHECK(IsAscii(stopJs));

    CheckSafeForGamefaceAndCi(html);
    CheckSafeForGamefaceAndCi(initJs);
    CheckSafeForGamefaceAndCi(initJsDism);
    CheckSafeForGamefaceAndCi(cfgJs);
    CheckSafeForGamefaceAndCi(qJs);
    CheckSafeForGamefaceAndCi(hideJs);
    CheckSafeForGamefaceAndCi(prevJs);
    CheckSafeForGamefaceAndCi(stopJs);

    CHECK(html.find("id=\"ws-dino-wrap\"") != std::string::npos);
    CHECK(html.find("id=\"ws-dino-stage\"") != std::string::npos);
    CHECK(html.find("id=\"ws-dino-trex\"") != std::string::npos);
    CHECK(html.find("id=\"ws-dino-gotxt\"") != std::string::npos);
    CHECK(html.find("data:image/png;base64,") != std::string::npos);
    CHECK(html.find("<canvas") == std::string::npos);
    CHECK(html.find("id=\"ws-dino-hint\"") != std::string::npos);
    CHECK(html.find("tabindex=\"0\"") != std::string::npos);
    CHECK(html.find("Нажмите SPACE для старта забега") != std::string::npos);
    CHECK(html.find("'Hassle Open Sans'") == std::string::npos);
    CHECK(html.find("\"Hassle Open Sans\"") != std::string::npos);

    CHECK(initJs.find("window.sokolovdsDinoSetQueue=function(place)") != std::string::npos);
    CHECK(initJs.find("window.__sokolovdsDinoStop=stopAll") != std::string::npos);
    CHECK(initJs.find("removeEventListener('keydown',onKeyDown,true)") != std::string::npos);
    CHECK(initJs.find("removeEventListener('keyup',onKeyUp,true)") != std::string::npos);
    CHECK(initJs.find("getContext") == std::string::npos);
    CHECK(initJs.find("ws-dino-night") != std::string::npos);
    CHECK(initJs.find("translate(") != std::string::npos);
    CHECK(initJs.find("ws.style.display!=='none'") == std::string::npos);
    CHECK(initJs.find("root.style.cssText") == std::string::npos);
    CHECK(initJs.find("getComputedStyle") != std::string::npos);
    CHECK(initJs.find("hassleWorkshopUI") != std::string::npos);
    CHECK(initJs.find("keyToVk") != std::string::npos);
    CHECK(initJs.substr(initJs.size() - 11) == "})(1,20,0);");
    CHECK(initJsDism.substr(initJsDism.size() - 11) == "})(1,20,1);");

    CHECK(cfgJs == "try{if(window.sokolovdsDinoSetCfg)window.sokolovdsDinoSetCfg(0,35);}catch(e){}");
    CHECK(qJs == "try{if(window.sokolovdsDinoSetQueue)window.sokolovdsDinoSetQueue(44);}catch(e){}");
    CHECK(hideJs == "try{if(window.sokolovdsDinoHide)window.sokolovdsDinoHide();}catch(e){}");
    CHECK(prevJs == "try{if(window.sokolovdsDinoPreview)window.sokolovdsDinoPreview(1);}catch(e){}");
    CHECK(stopJs == "try{if(window.__sokolovdsDinoStop)window.__sokolovdsDinoStop();}catch(e){}");
}

TEST_CASE("sokolovds.minigames: встроенные ассеты build.embed")
{
    CHECK(ws_assets::kCount == 3u);
    CHECK(ws_assets::Get("ui/dino_overlay.css") == ws_assets::ui_dino_overlay_css);
    CHECK(ws_assets::Get("ui/dino_overlay.html") == ws_assets::ui_dino_overlay_html);
    CHECK(ws_assets::Get("ui/dino_overlay.js") == ws_assets::ui_dino_overlay_js);
    CHECK(ws_assets::Get("ui/missing.js").empty());
    for (std::size_t i = 0; i < ws_assets::kCount; ++i) {
        CHECK(ws_assets::kAll[i].content.find('\r') == std::string_view::npos);
        CHECK(std::strlen(ws_assets::kAll[i].c_str) == ws_assets::kAll[i].content.size());
    }
}
