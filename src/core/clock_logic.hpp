#pragma once
// ─────────────────────────────────────────────────────────────────
//  clock_logic.hpp — чистая кроссплатформенная логика плагина sokolovds.clock
//  (генерация HTML/JS для Gameface и валидация настроек).
//
//  Без <windows.h> и зависимостей от WsHostV1; покрыто tests/test_clock_logic.cpp.
// ─────────────────────────────────────────────────────────────────
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

#include "ws_embedded_assets.hpp"

namespace wsclock {

namespace detail {

inline std::string_view TrimTrailingWs(std::string_view sv)
{
    while (!sv.empty() && (sv.back() == '\n' || sv.back() == '\r' || sv.back() == ' ' || sv.back() == '\t')) {
        sv.remove_suffix(1);
    }
    return sv;
}

} // namespace detail

inline constexpr int kMinFontSize = 12;
inline constexpr int kMaxFontSize = 30;
inline constexpr int kDefaultFontSize = 15;
inline constexpr bool kDefaultEnabled = true;
inline constexpr bool kDefaultHideWithHud = true;

enum class ClockStyle : int {
    Hassle = 0,
    Workshop = 1,
    Reseller = 2
};

enum class ClockPos : int {
    BottomCenter = 0,
    UnderMap = 1
};

inline constexpr ClockStyle kDefaultStyle = ClockStyle::Hassle;
inline constexpr ClockPos kDefaultPos = ClockPos::BottomCenter;

inline constexpr const char* kPageId = "clock_hud";
inline constexpr const char* kSettingsPageId = "clock_settings";
inline constexpr const char* kPrefEnabled = "clock";
inline constexpr const char* kPrefSize = "clock_size";
inline constexpr const char* kPrefStyle = "clock_style";
inline constexpr const char* kPrefPos = "clock_pos";
inline constexpr const char* kPrefHideWithHud = "clock_hide_with_hud";
inline constexpr const char* kCtrlOpenSettings = "clock_open_settings";

struct ClockSettings {
    bool enabled = kDefaultEnabled;
    bool hideWithHud = kDefaultHideWithHud;
    int size = kDefaultFontSize;
    ClockStyle style = kDefaultStyle;
    ClockPos pos = kDefaultPos;
};

inline int SanitizeSize(int size)
{
    return (size >= kMinFontSize && size <= kMaxFontSize) ? size : kDefaultFontSize;
}

inline int SizeFromPref(double value)
{
    if (!std::isfinite(value)) return kDefaultFontSize;
    return SanitizeSize(static_cast<int>(std::lround(value)));
}

inline int ClampSize(double value)
{
    if (!std::isfinite(value)) return kDefaultFontSize;
    return std::clamp(static_cast<int>(std::lround(value)), kMinFontSize, kMaxFontSize);
}

inline const char* StyleToId(ClockStyle style)
{
    switch (style) {
        case ClockStyle::Workshop: return "workshop";
        case ClockStyle::Reseller: return "reseller";
        case ClockStyle::Hassle:
        default: return "hassle";
    }
}

inline ClockStyle StyleFromId(std::string_view id)
{
    if (id == "workshop") return ClockStyle::Workshop;
    if (id == "reseller") return ClockStyle::Reseller;
    if (id == "hassle") return ClockStyle::Hassle;
    return kDefaultStyle;
}

inline ClockStyle StyleFromInt(int v)
{
    switch (v) {
        case 1: return ClockStyle::Workshop;
        case 2: return ClockStyle::Reseller;
        case 0: return ClockStyle::Hassle;
        default: return kDefaultStyle;
    }
}

inline const char* PosToId(ClockPos pos)
{
    switch (pos) {
        case ClockPos::UnderMap: return "under_map";
        case ClockPos::BottomCenter:
        default: return "bottom_center";
    }
}

inline ClockPos PosFromId(std::string_view id)
{
    if (id == "under_map") return ClockPos::UnderMap;
    if (id == "bottom_center") return ClockPos::BottomCenter;
    return kDefaultPos;
}

inline ClockPos PosFromInt(int v)
{
    switch (v) {
        case 1: return ClockPos::UnderMap;
        case 0: return ClockPos::BottomCenter;
        default: return kDefaultPos;
    }
}

inline std::string ClockPageHtml()
{
    std::string out = "<style id=\"sokolovds-clock-style\" data-ws-mod=\"sokolovds.clock\">";
    out.append(detail::TrimTrailingWs(ws_assets::ui_clock_hud_css));
    out += "</style>";
    out.append(detail::TrimTrailingWs(ws_assets::ui_clock_hud_html));
    return out;
}

inline std::string ClockInitScript(bool on, int size,
                                   ClockStyle style = kDefaultStyle,
                                   ClockPos pos = kDefaultPos,
                                   bool hideWithHud = kDefaultHideWithHud)
{
    std::string js(detail::TrimTrailingWs(ws_assets::ui_clock_hud_js));
    js += "(" + std::string(on ? "1" : "0") + ","
       + std::to_string(SanitizeSize(size)) + ","
       + std::to_string(static_cast<int>(style)) + ","
       + std::to_string(static_cast<int>(pos)) + ","
       + std::string(hideWithHud ? "1" : "0") + ");";
    return js;
}

inline std::string ClockSetScript(bool on, int size,
                                  ClockStyle style = kDefaultStyle,
                                  ClockPos pos = kDefaultPos,
                                  bool hideWithHud = kDefaultHideWithHud)
{
    return std::string("try{if(window.sokolovdsClockSet)window.sokolovdsClockSet(")
         + (on ? "1" : "0") + ","
         + std::to_string(SanitizeSize(size)) + ","
         + std::to_string(static_cast<int>(style)) + ","
         + std::to_string(static_cast<int>(pos)) + ","
         + (hideWithHud ? "1" : "0") + ")}catch(e){}";
}

inline std::string ClockResetLiftScript()
{
    return "try{if(window.__sokolovdsClockResetLift)window.__sokolovdsClockResetLift();}catch(e){}";
}

inline std::string SettingsPageHtml()
{
    std::string out = "<style id=\"wsclk-set-css\" data-ws-mod=\"sokolovds.clock\">\n";
    out.append(detail::TrimTrailingWs(ws_assets::ui_clock_settings_css));
    out += "\n</style>\n";
    out.append(detail::TrimTrailingWs(ws_assets::ui_clock_settings_html));
    return out;
}

inline std::string SettingsStateScript(bool on, int size, ClockStyle style, ClockPos pos,
                                        bool hideWithHud = kDefaultHideWithHud)
{
    std::string js(detail::TrimTrailingWs(ws_assets::ui_clock_settings_js));
    js += "(" + std::string(on ? "1" : "0") + ","
       + std::to_string(SanitizeSize(size)) + ","
       + std::to_string(static_cast<int>(style)) + ","
       + std::to_string(static_cast<int>(pos)) + ","
       + std::string(hideWithHud ? "1" : "0") + ");";
    return js;
}

} // namespace wsclock
