#pragma once
// ─────────────────────────────────────────────────────────────────
//  queue_dino.hpp — чистая кроссплатформенная логика мода
//  sokolovds.minigames (разбор очереди, состояние показа, HTML/JS).
//
//  Без <windows.h> и зависимостей от WsHostV1; покрыто tests/test_queue_dino.cpp.
// ─────────────────────────────────────────────────────────────────
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>

#include "ws_embedded_assets.hpp"

namespace wsminigames {

namespace detail {

inline std::string_view TrimTrailingWs(std::string_view sv)
{
    while (!sv.empty() && (sv.back() == '\n' || sv.back() == '\r' || sv.back() == ' ' || sv.back() == '\t')) {
        sv.remove_suffix(1);
    }
    return sv;
}

inline std::string StripTagsAndNbsp(std::string_view raw)
{
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size();) {
        if (raw[i] == '{') {
            const size_t e = raw.find('}', i + 1);
            if (e != std::string_view::npos) {
                i = e + 1;
                continue;
            }
        }
        if (i + 1 < raw.size() && static_cast<unsigned char>(raw[i]) == 0xC2u &&
            static_cast<unsigned char>(raw[i + 1]) == 0xA0u) {
            out += ' ';
            i += 2;
            continue;
        }
        out += raw[i++];
    }
    return out;
}

} // namespace detail

inline constexpr int  kMinThreshold     = 0;
inline constexpr int  kMaxThreshold     = 200;
inline constexpr int  kDefaultThreshold = 20;
inline constexpr bool kDefaultEnabled   = true;

inline constexpr const char* kPageId        = "dino_overlay";
inline constexpr const char* kPrefEnabled   = "enabled";
inline constexpr const char* kPrefThreshold = "queue_threshold";
inline constexpr const char* kCtrlPreview   = "preview_toggle";

inline int SanitizeThreshold(int v)
{
    return (v >= kMinThreshold && v <= kMaxThreshold) ? v : kDefaultThreshold;
}

inline int ClampThreshold(double value)
{
    if (!std::isfinite(value)) return kDefaultThreshold;
    return std::clamp(static_cast<int>(std::lround(value)), kMinThreshold, kMaxThreshold);
}

inline int ThresholdFromPref(double value)
{
    if (!std::isfinite(value)) return kDefaultThreshold;
    return SanitizeThreshold(static_cast<int>(std::lround(value)));
}

// Извлекает место в очереди из строки чата («На сервере нет свободных мест. У вас 44 место в очереди»).
// Возвращает 0, если строка не про очередь или номер некорректен.
inline int ParseQueuePlace(std::string_view raw)
{
    if (raw.empty()) return 0;
    const std::string s = detail::StripTagsAndNbsp(raw);
    if (s.find("\xD0\x9D\xD0\xB0 \xD1\x81\xD0\xB5\xD1\x80\xD0\xB2\xD0\xB5\xD1\x80\xD0\xB5 \xD0\xBD\xD0\xB5\xD1\x82") == std::string::npos) {
        return 0; // "На сервере нет"
    }
    if (s.find("\xD0\xB2 \xD0\xBE\xD1\x87\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB4\xD0\xB8") == std::string::npos) {
        return 0; // "в очереди"
    }
    const std::string_view placeKey = " \xD0\xBC\xD0\xB5\xD1\x81\xD1\x82\xD0\xBE "; // " место "
    const size_t placePos = s.find(placeKey);
    if (placePos == std::string::npos) return 0;

    const size_t numEnd = placePos;
    size_t numStart = numEnd;
    while (numStart > 0 && std::isdigit(static_cast<unsigned char>(s[numStart - 1]))) {
        --numStart;
    }
    if (numStart == numEnd) return 0;

    const int place = std::atoi(s.substr(numStart, numEnd - numStart).c_str());
    return place > 0 ? place : 0;
}

struct QueueDinoState {
    enum class Action { None, Show, Update, Hide };

    bool active    = false;
    bool preview   = false;
    bool dismissed = false;
    int  lastPlace = 0;

    Action OnQueuePlace(int place, bool enabled, int threshold)
    {
        if (place <= 0) return Action::None;
        lastPlace = place;
        const int thr = SanitizeThreshold(threshold);

        if (dismissed && !preview) {
            return Action::None;
        }
        if (!enabled && !preview) {
            if (active) {
                active = false;
                return Action::Hide;
            }
            return Action::None;
        }
        if (!active) {
            if (place > thr) {
                active = true;
                return Action::Show;
            }
            return Action::None;
        }
        return Action::Update;
    }

    Action OnLeaveQueue()
    {
        lastPlace = 0;
        preview = false;
        dismissed = false;
        if (active) {
            active = false;
            return Action::Hide;
        }
        return Action::None;
    }

    void OnDismissed()
    {
        active = false;
        preview = false;
        dismissed = true;
    }

    Action OnSettingsChanged(bool enabled, int threshold)
    {
        if (!enabled && !preview) {
            if (active) {
                active = false;
                return Action::Hide;
            }
            return Action::None;
        }
        const int thr = SanitizeThreshold(threshold);
        if (!active && !dismissed && lastPlace > 0 && lastPlace > thr) {
            active = true;
            return Action::Show;
        }
        return Action::None;
    }

    Action TogglePreview(bool enabled, int threshold)
    {
        preview = !preview;
        if (preview) {
            dismissed = false;
            active = true;
            return Action::Show;
        }
        const int thr = SanitizeThreshold(threshold);
        if (enabled && !dismissed && lastPlace > 0 && lastPlace > thr) {
            active = true;
            return Action::None;
        }
        if (active) {
            active = false;
            return Action::Hide;
        }
        return Action::None;
    }
};

inline std::string DinoPageHtml()
{
    std::string out = "<style id=\"sokolovds-dino-style\">";
    out.append(detail::TrimTrailingWs(ws_assets::ui_dino_overlay_css));
    out += "</style>";
    out.append(detail::TrimTrailingWs(ws_assets::ui_dino_overlay_html));
    return out;
}

inline std::string DinoInitScript(bool enabled, int threshold, bool dismissed = false)
{
    std::string js(detail::TrimTrailingWs(ws_assets::ui_dino_overlay_js));
    js += "(" + std::string(enabled ? "1" : "0") + ","
       + std::to_string(SanitizeThreshold(threshold)) + ","
       + std::string(dismissed ? "1" : "0") + ");";
    return js;
}

inline std::string DinoSetCfgScript(bool enabled, int threshold)
{
    return std::string("try{if(window.sokolovdsDinoSetCfg)window.sokolovdsDinoSetCfg(")
         + (enabled ? "1" : "0") + ","
         + std::to_string(SanitizeThreshold(threshold)) + ");}catch(e){}";
}

inline std::string DinoSetQueueScript(int place)
{
    return "try{if(window.sokolovdsDinoSetQueue)window.sokolovdsDinoSetQueue("
         + std::to_string(place) + ");}catch(e){}";
}

inline std::string DinoHideScript()
{
    return "try{if(window.sokolovdsDinoHide)window.sokolovdsDinoHide();}catch(e){}";
}

inline std::string DinoPreviewScript(bool on)
{
    return std::string("try{if(window.sokolovdsDinoPreview)window.sokolovdsDinoPreview(")
         + (on ? "1" : "0") + ");}catch(e){}";
}

inline std::string DinoCleanupScript()
{
    return "try{if(window.__sokolovdsDinoStop)window.__sokolovdsDinoStop();}catch(e){}";
}

} // namespace wsminigames
