#pragma once
// Чистая логика приборных панелей (Standard, BMW M, Mercedes-AMG, VAG) без WinAPI.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/vehicle_theme_db.hpp"
#include "rh_workshop_sdk.hpp"
#include "ws_embedded_assets.hpp"

namespace bmwcsl {

inline constexpr const char* kModId = "sokolovds.speedometers";
inline constexpr const char* kPageId = "speedometers";

inline constexpr const char* kPrefEnabled = "enabled";
inline constexpr const char* kPrefThemeMode = "theme_mode";
inline constexpr const char* kPrefScale = "scale";
inline constexpr const char* kPrefBottom = "bottom";
inline constexpr const char* kPrefOpacity = "opacity";
inline constexpr const char* kPrefBgStyle = "bg_style";
inline constexpr const char* kPrefMapOpacity = "map_opacity";
inline constexpr const char* kPrefDynamicFade = "dynamic_fade";
inline constexpr const char* kPrefAlign = "align";

inline constexpr int kMinScalePct = 70;
inline constexpr int kMaxScalePct = 125;
inline constexpr int kDefaultScalePct = 100;

inline constexpr int kMinBottomPx = 0;
inline constexpr int kMaxBottomPx = 90;
inline constexpr int kDefaultBottomPx = 18;

inline constexpr int kMinOpacityPct = 0;
inline constexpr int kMaxOpacityPct = 100;
inline constexpr int kDefaultOpacityPct = 85;

inline constexpr int kMinMapOpacityPct = 35;
inline constexpr int kMaxMapOpacityPct = 100;
inline constexpr int kDefaultMapOpacityPct = 100;

enum class ClusterBgStyle : int {
    Oled = 0,
    Glass = 1
};

inline std::vector<std::string> BgStyleOptions()
{
    return {"OLED (Классика)", "Тонированное стекло"};
}

enum class ClusterAlign : int {
    Center = 0,
    Left = 1,
    Right = 2
};

inline std::vector<std::string> AlignOptions()
{
    return {"По центру", "Слева", "Справа"};
}

struct ClusterSettings {
    bool enabled = true;
    ClusterThemeMode themeMode = ClusterThemeMode::Auto;
    int scalePct = kDefaultScalePct;
    int bottomPx = kDefaultBottomPx;
    int opacityPct = kDefaultOpacityPct;
    int mapOpacityPct = kDefaultMapOpacityPct;
    ClusterBgStyle bgStyle = ClusterBgStyle::Glass;
    bool dynamicFade = false;
    ClusterAlign align = ClusterAlign::Center;
};

struct TelemetrySnapshot {
    uint32_t vehicleType = WS_VEH_TYPE_UNKNOWN;
    int32_t modelId = 0;
    bool inVehicle = false;
    bool isDriver = false;
    bool beltOn = false;
    bool doorsLocked = false;
    bool engineOn = false;
    bool lightsOn = false;
    bool isElectro = false;
    bool turnLeft = false;
    bool turnRight = false;
    float speedKmh = 0.0f;
    float maxSpeed = 330.0f;
    float fuel = 0.0f;
    float maxFuel = 100.0f;
    float mileage = 0.0f;
    float damage = 0.0f;
    float wash = 0.0f;
    float rpm = 0.0f;
    float maxRpm = 8000.0f;
    int32_t gear = 0;
    int32_t gearsCount = 6;
};

inline TelemetrySnapshot FromSdkVehicleState(const WsVehicleState& s)
{
    TelemetrySnapshot out;
    out.vehicleType = s.vehicle_type;
    out.modelId = s.model_id;
    out.inVehicle = (s.in_vehicle != 0u);
    out.isDriver = (s.is_driver != 0u);
    out.beltOn = (s.belt_on != 0u);
    out.doorsLocked = (s.doors_locked != 0u);
    out.engineOn = (s.engine_on != 0u);
    out.lightsOn = (s.lights_on != 0u);
    out.isElectro = (s.is_electro != 0u);
    out.turnLeft = (s.turn_left != 0u);
    out.turnRight = (s.turn_right != 0u);
    out.speedKmh = std::isfinite(s.speed_kmh) ? std::max(0.0f, s.speed_kmh) : 0.0f;
    out.maxSpeed = (std::isfinite(s.max_speed) && s.max_speed > 20.0f) ? s.max_speed : 330.0f;
    out.fuel = std::isfinite(s.fuel) ? std::max(0.0f, s.fuel) : 0.0f;
    out.maxFuel = (std::isfinite(s.max_fuel) && s.max_fuel > 0.5f) ? s.max_fuel : 100.0f;
    out.mileage = std::isfinite(s.mileage) ? std::max(0.0f, s.mileage) : 0.0f;
    out.damage = std::isfinite(s.damage) ? s.damage : 0.0f;
    out.wash = std::isfinite(s.wash) ? s.wash : 0.0f;
    out.rpm = std::isfinite(s.rpm) ? std::max(0.0f, s.rpm) : 0.0f;
    out.maxRpm = (std::isfinite(s.max_rpm) && s.max_rpm > 500.0f) ? s.max_rpm : 8000.0f;
    out.gear = s.gear;
    out.gearsCount = (s.gears_count > 0) ? s.gears_count : 6;
    return out;
}

inline int ClampScalePct(double v)
{
    if (!std::isfinite(v)) return kDefaultScalePct;
    return std::clamp(static_cast<int>(std::lround(v)), kMinScalePct, kMaxScalePct);
}

inline int ClampBottomPx(double v)
{
    if (!std::isfinite(v)) return kDefaultBottomPx;
    return std::clamp(static_cast<int>(std::lround(v)), kMinBottomPx, kMaxBottomPx);
}

inline int ClampOpacityPct(double v)
{
    if (!std::isfinite(v)) return kDefaultOpacityPct;
    return std::clamp(static_cast<int>(std::lround(v)), kMinOpacityPct, kMaxOpacityPct);
}

inline int ClampMapOpacityPct(double v)
{
    if (!std::isfinite(v)) return kDefaultMapOpacityPct;
    return std::clamp(static_cast<int>(std::lround(v)), kMinMapOpacityPct, kMaxMapOpacityPct);
}

inline ClusterBgStyle BgStyleFromInt(int idx)
{
    switch (idx) {
        case 0: return ClusterBgStyle::Oled;
        case 1:
        default: return ClusterBgStyle::Glass;
    }
}

inline const char* BgStyleToId(ClusterBgStyle s)
{
    switch (s) {
        case ClusterBgStyle::Oled: return "oled";
        case ClusterBgStyle::Glass:
        default: return "glass";
    }
}

inline ClusterBgStyle BgStyleFromId(std::string_view id)
{
    if (id == "oled") return ClusterBgStyle::Oled;
    return ClusterBgStyle::Glass;
}

inline ClusterAlign AlignFromInt(int idx)
{
    switch (idx) {
        case 1: return ClusterAlign::Left;
        case 2: return ClusterAlign::Right;
        case 0:
        default: return ClusterAlign::Center;
    }
}

inline const char* AlignToId(ClusterAlign a)
{
    switch (a) {
        case ClusterAlign::Left: return "left";
        case ClusterAlign::Right: return "right";
        case ClusterAlign::Center:
        default: return "center";
    }
}

inline ClusterAlign AlignFromId(std::string_view id)
{
    if (id == "left") return ClusterAlign::Left;
    if (id == "right") return ClusterAlign::Right;
    return ClusterAlign::Center;
}

inline bool IsLandMotorVehicle(uint32_t vehType)
{
    switch (vehType) {
        case WS_VEH_TYPE_BMX:
        case WS_VEH_TYPE_BOAT:
        case WS_VEH_TYPE_PLANE:
        case WS_VEH_TYPE_HELICOPTER:
        case WS_VEH_TYPE_TRAIN:
        case WS_VEH_TYPE_TRAILER:
            return false;
        case WS_VEH_TYPE_UNKNOWN:
        case WS_VEH_TYPE_AUTOMOBILE:
        case WS_VEH_TYPE_QUAD:
        case WS_VEH_TYPE_BIKE:
        default:
            return true;
    }
}

inline bool ShouldDisplayCluster(const ClusterSettings& st, const TelemetrySnapshot& v)
{
    if (!st.enabled || !v.inVehicle || !v.isDriver) return false;
    return IsLandMotorVehicle(v.vehicleType);
}

inline int ComputeDamageHpPercent(float damage)
{
    if (!std::isfinite(damage)) return 100;
    float norm = damage;
    if (norm > 1.5f) {
        norm /= 100.0f;
    }
    norm = std::clamp(norm, 0.0f, 1.0f);
    return std::clamp(static_cast<int>(std::lround((1.0f - norm) * 100.0f)), 0, 100);
}

inline int ComputeCleanPercent(float wash)
{
    if (!std::isfinite(wash)) return 100;
    float norm = wash;
    if (norm > 1.5f) {
        norm /= 100.0f;
    }
    norm = std::clamp(norm, 0.0f, 1.0f);
    return std::clamp(static_cast<int>(std::lround((1.0f - norm) * 100.0f)), 0, 100);
}

inline float ComputeFuelPercent(float fuel, float maxFuel)
{
    if (!std::isfinite(fuel) || !std::isfinite(maxFuel) || maxFuel <= 0.01f) {
        return 0.0f;
    }
    return std::clamp((fuel / maxFuel) * 100.0f, 0.0f, 100.0f);
}

inline int ComputeEngineTempC(bool engineOn, float rpm, float maxRpm, float speedKmh)
{
    if (!engineOn) return 54;
    const float safeMaxRpm = (maxRpm > 500.0f) ? maxRpm : 8000.0f;
    const float rpmRatio = std::clamp(rpm / safeMaxRpm, 0.0f, 1.0f);
    const float spdRatio = std::clamp(speedKmh / 300.0f, 0.0f, 1.0f);
    const float temp = 86.0f + rpmRatio * 28.0f + spdRatio * 10.0f;
    return std::clamp(static_cast<int>(std::lround(temp)), 50, 150);
}

inline std::string FormatGearForTheme(ClusterTheme theme, int gear, float speedKmh, bool engineOn)
{
    if (!engineOn && speedKmh < 2.0f) return "P";
    if (gear < 0) return "R";
    if (gear == 0) {
        return (speedKmh < 2.0f) ? "P" : "N";
    }
    const int g = (gear > 12) ? 12 : gear;
    switch (theme) {
        case ClusterTheme::Bmw:
            return "M" + std::to_string(g);
        case ClusterTheme::Mercedes:
            return std::to_string(g);
        case ClusterTheme::Vag:
        case ClusterTheme::Standard:
        default:
            return "D" + std::to_string(g);
    }
}

inline std::string FormatGear(int gear, float speedKmh, bool engineOn)
{
    return FormatGearForTheme(ClusterTheme::Bmw, gear, speedKmh, engineOn);
}

inline std::string SelectStatusAlert(const TelemetrySnapshot& v,
                                     int hpPct,
                                     int cleanPct,
                                     float fuelPct,
                                     int& outSeverity,
                                     bool& outDoorAlert,
                                     ClusterTheme theme = ClusterTheme::Bmw)
{
    outDoorAlert = false;
    if (!v.doorsLocked) {
        outSeverity = 1;
        outDoorAlert = true;
        return "\xD0\x94\xD0\xB2\xD0\xB5\xD1\x80\xD1\x8C \xD0\xBE\xD1\x82\xD0\xBA\xD1\x80\xD1\x8B\xD1\x82\xD0\xB0."; // "Дверь открыта."
    }
    if (!v.engineOn) {
        outSeverity = 1;
        return "\xD0\x94\xD0\xB2\xD0\xB8\xD0\xB3\xD0\xB0\xD1\x82\xD0\xB5\xD0\xBB\xD1\x8C \xD0\xB7\xD0\xB0\xD0\xB3\xD0\xBB\xD1\x83\xD1\x88\xD0\xB5\xD0\xBD."; // "Двигатель заглушен."
    }
    if (fuelPct <= 15.0f) {
        outSeverity = 2;
        return "\xD0\x9D\xD0\xB8\xD0\xB7\xD0\xBA\xD0\xB8\xD0\xB9 \xD1\x83\xD1\x80\xD0\xBE\xD0\xB2\xD0\xB5\xD0\xBD\xD1\x8C \xD1\x82\xD0\xBE\xD0\xBF\xD0\xBB\xD0\xB8\xD0\xB2\xD0\xB0!"; // "Низкий уровень топлива!"
    }
    if (hpPct <= 35) {
        outSeverity = 2;
        return "\xD0\x9F\xD0\xBE\xD0\xB2\xD1\x80\xD0\xB5\xD0\xB6\xD0\xB4\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB5 \xD0\xB0\xD0\xB2\xD1\x82\xD0\xBE\xD0\xBC\xD0\xBE\xD0\xB1\xD0\xB8\xD0\xBB\xD1\x8F!"; // "Повреждение автомобиля!"
    }
    if (!v.beltOn && v.speedKmh > 15.0f) {
        outSeverity = 2;
        return "\xD0\x9F\xD1\x80\xD0\xB8\xD1\x81\xD1\x82\xD0\xB5\xD0\xB3\xD0\xBD\xD0\xB8\xD1\x82\xD0\xB5 \xD1\x80\xD0\xB5\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x8C."; // "Пристегните ремень."
    }
    if (cleanPct <= 25) {
        outSeverity = 1;
        return "\xD0\xA2\xD1\x80\xD0\xB5\xD0\xB1\xD1\x83\xD0\xB5\xD1\x82\xD1\x81\xD1\x8F \xD0\xBC\xD0\xBE\xD0\xB9\xD0\xBA\xD0\xB0."; // "Требуется мойка."
    }
    outSeverity = 0;
    switch (theme) {
        case ClusterTheme::Bmw:
            return (v.speedKmh >= 180.0f) ? "M MODE: TRACK" : "M DRIVE READY";
        case ClusterTheme::Mercedes:
            return (v.speedKmh >= 180.0f) ? "SPORT+" : "SPORT";
        case ClusterTheme::Vag:
            return "READY";
        case ClusterTheme::Standard:
        default:
            return "DRIVE READY";
    }
}

inline std::string BuildStateJson(const ClusterSettings& st, const TelemetrySnapshot& v, bool visible)
{
    const ClusterTheme theme = ResolveEffectiveTheme(st.themeMode, v.modelId);
    const int hpPct = ComputeDamageHpPercent(v.damage);
    const int cleanPct = ComputeCleanPercent(v.wash);
    const float fuelPct = ComputeFuelPercent(v.fuel, v.maxFuel);
    const int tempC = ComputeEngineTempC(v.engineOn, v.rpm, v.maxRpm, v.speedKmh);

    int severity = 0;
    bool doorAlert = false;
    const std::string alertText = SelectStatusAlert(v, hpPct, cleanPct, fuelPct, severity, doorAlert, theme);

    nlohmann::json j;
    j["visible"] = visible;
    j["theme"] = ThemeToId(theme);
    j["model_id"] = v.modelId;
    j["scale"] = ClampScalePct(st.scalePct);
    j["bottom"] = ClampBottomPx(st.bottomPx);
    j["opacity"] = ClampOpacityPct(st.opacityPct);
    j["map_opacity"] = ClampMapOpacityPct(st.mapOpacityPct);
    j["bg_style"] = static_cast<int>(st.bgStyle);
    j["dynamic_fade"] = st.dynamicFade;
    j["align"] = static_cast<int>(st.align);

    j["speed"] = static_cast<int>(std::lround(v.speedKmh));
    j["max_speed"] = static_cast<int>(std::lround(v.maxSpeed));
    j["rpm"] = static_cast<int>(std::lround(v.rpm));
    j["max_rpm"] = static_cast<int>(std::lround(v.maxRpm));
    j["fuel_pct"] = static_cast<int>(std::lround(fuelPct));
    j["temp_c"] = tempC;
    j["hp_pct"] = hpPct;
    j["clean_pct"] = cleanPct;
    j["mileage"] = static_cast<int>(std::lround(v.mileage));
    j["gear"] = FormatGearForTheme(theme, v.gear, v.speedKmh, v.engineOn);
    j["lights"] = v.lightsOn;
    j["belt"] = v.beltOn;
    j["doors_locked"] = v.doorsLocked;
    j["engine"] = v.engineOn;
    j["turn_left"] = v.turnLeft;
    j["turn_right"] = v.turnRight;
    j["is_electro"] = v.isElectro;
    j["alert_text"] = alertText;
    j["alert_sev"] = severity;
    j["door_alert"] = doorAlert;
    return j.dump();
}

namespace detail {

inline std::string_view TrimTrailingWs(std::string_view sv)
{
    while (!sv.empty() && (sv.back() == '\n' || sv.back() == '\r' || sv.back() == ' ' || sv.back() == '\t')) {
        sv.remove_suffix(1);
    }
    return sv;
}

} // namespace detail

inline std::string BuildClusterPageHtml()
{
    std::string out = "<style id=\"sokolovds-speedometers-style\" data-ws-mod=\"sokolovds.speedometers\">";
    out.append(detail::TrimTrailingWs(ws_assets::ui_cluster_css));
    out += "</style>";
    out.append(detail::TrimTrailingWs(ws_assets::ui_cluster_html));
    return out;
}

inline std::string BuildClusterResetScript(bool restoreSpeedoNow = true)
{
    std::string out = "try{if(window.__sokolovdsSpeedometersReset)window.__sokolovdsSpeedometersReset(";
    out += (restoreSpeedoNow ? "true" : "false");
    out += ");var cr=document.querySelectorAll('#bmw-csl-root[data-ws-mod=\"sokolovds.speedometers\"]');"
           "for(var k=0;k<cr.length;k++){var p=cr[k].parentNode;"
           "if(p&&(!p.getAttribute||!p.getAttribute('data-ws-page')))p.removeChild(cr[k]);}"
           "var rl=document.querySelectorAll('.hud-radmir-radar,.hud-hassle-radar');"
           "for(var i=0;i<rl.length;i++){var r=rl[i];"
           "if(r.getAttribute&&(r.getAttribute('data-ws-mod-radar')==='sokolovds.speedometers'||r.getAttribute('data-ws-mod')==='sokolovds.speedometers')){"
           "r.removeAttribute('style');r.removeAttribute('data-ws-mod-radar');r.removeAttribute('data-ws-mod');}}";
    if (restoreSpeedoNow) {
        out += "var sl=document.querySelectorAll('.hud-radmir-speedometer,.hud-speedometer,.hud-hassle-speedometer');"
               "for(var j=0;j<sl.length;j++){var e=sl[j];"
               "if(e.getAttribute&&(e.getAttribute('data-ws-mod-hide')==='sokolovds.speedometers'||e.getAttribute('data-ws-mod')==='sokolovds.speedometers')){"
               "e.removeAttribute('style');e.removeAttribute('data-ws-mod-hide');e.removeAttribute('data-ws-mod');}}";
    }
    out += "}catch(e){}";
    return out;
}

} // namespace bmwcsl
