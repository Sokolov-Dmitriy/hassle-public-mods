#pragma once
// Таблица соответствия model_id транспорта и темы приборной панели (без WinAPI).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bmwcsl {

enum class ClusterTheme : int {
    Standard = 0,
    Bmw = 1,
    Mercedes = 2,
    Vag = 3
};

enum class ClusterThemeMode : int {
    Auto = 0,
    Standard = 1,
    Bmw = 2,
    Mercedes = 3,
    Vag = 4
};

struct VehicleThemeEntry {
    uint16_t modelId;
    ClusterTheme theme;
};

// Отсортированный список 170 моделей из CarShopInfo.js + vehicles.json (BMW: 63, Mercedes/Maybach: 74, VAG: 33).
// Модель 580 (ЗИЛ «Чайка») исключена; 529 (W126) и 15199 (mb212e) добавлены к Mercedes;
// 15108 (bmw97f) и 15197 (bmw6m12f) отнесены к BMW; 15200 (por970ts, Porsche) исключена.
inline constexpr VehicleThemeEntry kVehicleThemeDb[] = {
    {402u, ClusterTheme::Mercedes}, {405u, ClusterTheme::Vag}, {410u, ClusterTheme::Mercedes}, {412u, ClusterTheme::Mercedes},
    {429u, ClusterTheme::Mercedes}, {445u, ClusterTheme::Vag}, {458u, ClusterTheme::Vag}, {459u, ClusterTheme::Mercedes},
    {466u, ClusterTheme::Bmw}, {474u, ClusterTheme::Vag}, {475u, ClusterTheme::Bmw}, {480u, ClusterTheme::Vag},
    {507u, ClusterTheme::Bmw}, {527u, ClusterTheme::Vag}, {529u, ClusterTheme::Mercedes}, {533u, ClusterTheme::Vag},
    {534u, ClusterTheme::Bmw}, {540u, ClusterTheme::Mercedes}, {544u, ClusterTheme::Mercedes}, {547u, ClusterTheme::Vag},
    {551u, ClusterTheme::Bmw}, {552u, ClusterTheme::Mercedes}, {558u, ClusterTheme::Bmw}, {573u, ClusterTheme::Mercedes},
    {579u, ClusterTheme::Mercedes}, {582u, ClusterTheme::Bmw}, {585u, ClusterTheme::Mercedes}, {587u, ClusterTheme::Vag},
    {589u, ClusterTheme::Vag}, {612u, ClusterTheme::Bmw}, {614u, ClusterTheme::Bmw}, {793u, ClusterTheme::Vag},
    {794u, ClusterTheme::Bmw}, {795u, ClusterTheme::Mercedes}, {796u, ClusterTheme::Mercedes}, {798u, ClusterTheme::Mercedes},
    {907u, ClusterTheme::Bmw}, {908u, ClusterTheme::Bmw}, {965u, ClusterTheme::Mercedes}, {1326u, ClusterTheme::Mercedes},
    {15066u, ClusterTheme::Vag}, {15067u, ClusterTheme::Bmw}, {15073u, ClusterTheme::Bmw}, {15081u, ClusterTheme::Vag},
    {15082u, ClusterTheme::Mercedes}, {15089u, ClusterTheme::Vag}, {15091u, ClusterTheme::Mercedes}, {15093u, ClusterTheme::Mercedes},
    {15094u, ClusterTheme::Bmw}, {15095u, ClusterTheme::Mercedes}, {15105u, ClusterTheme::Bmw}, {15106u, ClusterTheme::Bmw},
    {15107u, ClusterTheme::Bmw}, {15108u, ClusterTheme::Bmw}, {15109u, ClusterTheme::Bmw}, {15114u, ClusterTheme::Mercedes}, {15120u, ClusterTheme::Mercedes},
    {15122u, ClusterTheme::Bmw}, {15127u, ClusterTheme::Bmw}, {15138u, ClusterTheme::Bmw}, {15140u, ClusterTheme::Mercedes},
    {15141u, ClusterTheme::Mercedes}, {15142u, ClusterTheme::Mercedes}, {15143u, ClusterTheme::Mercedes}, {15144u, ClusterTheme::Vag},
    {15147u, ClusterTheme::Mercedes}, {15149u, ClusterTheme::Vag}, {15153u, ClusterTheme::Bmw}, {15155u, ClusterTheme::Mercedes},
    {15158u, ClusterTheme::Bmw}, {15160u, ClusterTheme::Mercedes}, {15161u, ClusterTheme::Bmw}, {15164u, ClusterTheme::Bmw},
    {15165u, ClusterTheme::Bmw}, {15166u, ClusterTheme::Mercedes}, {15167u, ClusterTheme::Mercedes}, {15168u, ClusterTheme::Bmw},
    {15175u, ClusterTheme::Bmw}, {15176u, ClusterTheme::Mercedes}, {15178u, ClusterTheme::Mercedes}, {15180u, ClusterTheme::Bmw},
    {15181u, ClusterTheme::Bmw}, {15183u, ClusterTheme::Vag}, {15185u, ClusterTheme::Vag}, {15186u, ClusterTheme::Vag},
    {15188u, ClusterTheme::Bmw}, {15190u, ClusterTheme::Mercedes}, {15197u, ClusterTheme::Bmw}, {15199u, ClusterTheme::Mercedes},
    {15204u, ClusterTheme::Vag}, {15206u, ClusterTheme::Bmw}, {15207u, ClusterTheme::Bmw}, {15209u, ClusterTheme::Bmw},
    {15210u, ClusterTheme::Bmw}, {15211u, ClusterTheme::Bmw}, {15212u, ClusterTheme::Bmw}, {15228u, ClusterTheme::Mercedes},
    {15229u, ClusterTheme::Mercedes}, {15231u, ClusterTheme::Mercedes}, {15232u, ClusterTheme::Mercedes}, {15246u, ClusterTheme::Vag},
    {15247u, ClusterTheme::Vag}, {15248u, ClusterTheme::Vag}, {15249u, ClusterTheme::Bmw}, {15264u, ClusterTheme::Mercedes},
    {15265u, ClusterTheme::Mercedes}, {15266u, ClusterTheme::Mercedes}, {15268u, ClusterTheme::Mercedes}, {15269u, ClusterTheme::Mercedes},
    {15270u, ClusterTheme::Mercedes}, {15276u, ClusterTheme::Vag}, {15278u, ClusterTheme::Mercedes}, {15280u, ClusterTheme::Mercedes},
    {15286u, ClusterTheme::Mercedes}, {15288u, ClusterTheme::Vag}, {15289u, ClusterTheme::Bmw}, {15294u, ClusterTheme::Mercedes},
    {15297u, ClusterTheme::Mercedes}, {15602u, ClusterTheme::Mercedes}, {15606u, ClusterTheme::Mercedes}, {15608u, ClusterTheme::Bmw},
    {15610u, ClusterTheme::Bmw}, {15622u, ClusterTheme::Bmw}, {15627u, ClusterTheme::Mercedes}, {15630u, ClusterTheme::Mercedes},
    {15633u, ClusterTheme::Bmw}, {15634u, ClusterTheme::Mercedes}, {15636u, ClusterTheme::Bmw}, {15637u, ClusterTheme::Vag},
    {15643u, ClusterTheme::Mercedes}, {15645u, ClusterTheme::Mercedes}, {15651u, ClusterTheme::Bmw}, {15652u, ClusterTheme::Bmw},
    {15653u, ClusterTheme::Bmw}, {15655u, ClusterTheme::Vag}, {15659u, ClusterTheme::Bmw}, {15662u, ClusterTheme::Mercedes},
    {15664u, ClusterTheme::Mercedes}, {15666u, ClusterTheme::Bmw}, {15667u, ClusterTheme::Bmw}, {15668u, ClusterTheme::Bmw},
    {15669u, ClusterTheme::Bmw}, {15676u, ClusterTheme::Bmw}, {15678u, ClusterTheme::Mercedes}, {15679u, ClusterTheme::Mercedes},
    {15684u, ClusterTheme::Mercedes}, {15685u, ClusterTheme::Mercedes}, {15696u, ClusterTheme::Bmw}, {15697u, ClusterTheme::Bmw},
    {15698u, ClusterTheme::Vag}, {17404u, ClusterTheme::Vag}, {17406u, ClusterTheme::Mercedes}, {17415u, ClusterTheme::Vag},
    {17416u, ClusterTheme::Mercedes}, {17417u, ClusterTheme::Mercedes}, {17418u, ClusterTheme::Mercedes}, {17422u, ClusterTheme::Mercedes},
    {17424u, ClusterTheme::Bmw}, {17428u, ClusterTheme::Mercedes}, {17429u, ClusterTheme::Mercedes}, {17430u, ClusterTheme::Mercedes},
    {17433u, ClusterTheme::Bmw}, {17443u, ClusterTheme::Mercedes}, {17445u, ClusterTheme::Mercedes}, {17447u, ClusterTheme::Bmw},
    {17450u, ClusterTheme::Vag}, {17451u, ClusterTheme::Vag}, {17460u, ClusterTheme::Vag}, {17463u, ClusterTheme::Bmw},
    {17465u, ClusterTheme::Bmw}
};

inline constexpr const char* ThemeToId(ClusterTheme t)
{
    switch (t) {
        case ClusterTheme::Bmw: return "bmw";
        case ClusterTheme::Mercedes: return "mercedes";
        case ClusterTheme::Vag: return "vag";
        case ClusterTheme::Standard:
        default: return "standard";
    }
}

inline std::vector<std::string> ThemeModeOptions()
{
    return {
        "\xD0\x90\xD0\xB2\xD1\x82\xD0\xBE \xD0\xBF\xD0\xBE \xD0\xBC\xD0\xB0\xD1\x80\xD0\xBA\xD0\xB5", // "Авто по марке"
        "\xD0\xA1\xD1\x82\xD0\xB0\xD0\xBD\xD0\xB4\xD0\xB0\xD1\x80\xD1\x82\xD0\xBD\xD0\xB0\xD1\x8F", // "Стандартная"
        "BMW M",
        "Mercedes-AMG",
        "VAG"
    };
}

inline ClusterThemeMode ThemeModeFromInt(int idx)
{
    switch (idx) {
        case 1: return ClusterThemeMode::Standard;
        case 2: return ClusterThemeMode::Bmw;
        case 3: return ClusterThemeMode::Mercedes;
        case 4: return ClusterThemeMode::Vag;
        case 0:
        default: return ClusterThemeMode::Auto;
    }
}

inline const char* ThemeModeToId(ClusterThemeMode m)
{
    switch (m) {
        case ClusterThemeMode::Standard: return "standard";
        case ClusterThemeMode::Bmw: return "bmw";
        case ClusterThemeMode::Mercedes: return "mercedes";
        case ClusterThemeMode::Vag: return "vag";
        case ClusterThemeMode::Auto:
        default: return "auto";
    }
}

inline ClusterThemeMode ThemeModeFromId(std::string_view id)
{
    if (id == "standard") return ClusterThemeMode::Standard;
    if (id == "bmw") return ClusterThemeMode::Bmw;
    if (id == "mercedes") return ClusterThemeMode::Mercedes;
    if (id == "vag") return ClusterThemeMode::Vag;
    return ClusterThemeMode::Auto;
}

inline ClusterTheme LookupVehicleTheme(int32_t modelId)
{
    if (modelId <= 0 || modelId > 65535) {
        return ClusterTheme::Standard;
    }
    const uint16_t key = static_cast<uint16_t>(modelId);
    constexpr size_t n = sizeof(kVehicleThemeDb) / sizeof(kVehicleThemeDb[0]);
    const auto* end = kVehicleThemeDb + n;
    const auto* it = std::lower_bound(
        kVehicleThemeDb, end, key,
        [](const VehicleThemeEntry& e, uint16_t k) { return e.modelId < k; });
    if (it != end && it->modelId == key) {
        return it->theme;
    }
    return ClusterTheme::Standard;
}

inline ClusterTheme ResolveEffectiveTheme(ClusterThemeMode mode, int32_t modelId)
{
    switch (mode) {
        case ClusterThemeMode::Standard: return ClusterTheme::Standard;
        case ClusterThemeMode::Bmw: return ClusterTheme::Bmw;
        case ClusterThemeMode::Mercedes: return ClusterTheme::Mercedes;
        case ClusterThemeMode::Vag: return ClusterTheme::Vag;
        case ClusterThemeMode::Auto:
        default: return LookupVehicleTheme(modelId);
    }
}

} // namespace bmwcsl
