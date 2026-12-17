#pragma once
// Чистая логика радиального колеса оружия (без WinAPI и хоста).
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "rh_workshop_sdk.hpp"

namespace wswheel {

inline constexpr double kWheelPi = 3.14159265358979323846;
inline constexpr uint32_t kDefaultHotkey = 20u; // CapsLock (VK_CAPITAL)
inline constexpr bool kDefaultOpenOnScroll = true;
inline constexpr bool kDefaultCompactHud = true;
inline constexpr int kDefaultScrollAutoCloseSec = 2;
inline constexpr int kMinScrollAutoCloseSec = 1;
inline constexpr int kMaxScrollAutoCloseSec = 5;
inline constexpr int kDefaultScale = 100;
inline constexpr int kMinScale = 70;
inline constexpr int kMaxScale = 140;
inline constexpr int kDefaultBgDim = 0;
inline constexpr int kMinBgDim = 0;
inline constexpr int kMaxBgDim = 80;
inline constexpr const char* kDefaultAccent = "#8CE68C";

struct WheelSettings {
    bool enabled = true;
    bool openOnScroll = kDefaultOpenOnScroll;
    bool compactHud = kDefaultCompactHud;
    int scrollAutoCloseSec = kDefaultScrollAutoCloseSec;
    uint32_t hotkey = kDefaultHotkey;
    uint32_t hotkeyMods = WS_MOD_NONE;
    int mode = 0;   // 0 = удержание (hold), 1 = нажатие (toggle)
    int layout = 0; // 0 = фиксированные сектора (GTA 5), 1 = только доступные
    int scale = kDefaultScale;
    int bgDim = kDefaultBgDim;
    std::string accent = kDefaultAccent;
};

struct WheelSector {
    uint8_t slot = 0u;
    bool available = false;
    bool active = false;
    uint8_t weaponId = 0u;
    int32_t ammoInClip = -1;
    int32_t totalAmmo = 0;
    int32_t maxClip = 0;
    int32_t ammoMain = -1;
    int32_t ammoClip = -1;
    std::string label;
    std::string category;
    std::string caliber;
    std::string ammoText;
};

inline int ClampScale(double raw)
{
    if (raw < static_cast<double>(kMinScale)) return kMinScale;
    if (raw > static_cast<double>(kMaxScale)) return kMaxScale;
    return static_cast<int>(std::lround(raw));
}

inline int ClampBgDim(double raw)
{
    if (raw < static_cast<double>(kMinBgDim)) return kMinBgDim;
    if (raw > static_cast<double>(kMaxBgDim)) return kMaxBgDim;
    return static_cast<int>(std::lround(raw));
}

inline int ClampScrollAutoCloseSec(double raw)
{
    if (raw < static_cast<double>(kMinScrollAutoCloseSec)) return kMinScrollAutoCloseSec;
    if (raw > static_cast<double>(kMaxScrollAutoCloseSec)) return kMaxScrollAutoCloseSec;
    return static_cast<int>(std::lround(raw));
}

inline int NormalizeMode(double raw)
{
    return (static_cast<int>(std::lround(raw)) == 1) ? 1 : 0;
}

inline int NormalizeLayout(double raw)
{
    return (static_cast<int>(std::lround(raw)) == 1) ? 1 : 0;
}

inline std::string SanitizeAccent(std::string_view raw)
{
    if (raw.size() != 7u || raw[0] != '#') return kDefaultAccent;
    for (size_t i = 1u; i < 7u; ++i) {
        const unsigned char c = static_cast<unsigned char>(raw[i]);
        if (!std::isxdigit(c)) return kDefaultAccent;
    }
    std::string out(raw);
    for (size_t i = 1u; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[i])));
    }
    return out;
}

inline uint32_t ParseHexRgb(std::string_view hex)
{
    const std::string clean = SanitizeAccent(hex);
    uint32_t rgb = 0x8CE68Cu;
    for (size_t i = 1u; i < 7u; ++i) {
        const char c = clean[i];
        uint32_t digit = 0u;
        if (c >= '0' && c <= '9') digit = static_cast<uint32_t>(c - '0');
        else if (c >= 'A' && c <= 'F') digit = static_cast<uint32_t>(10 + (c - 'A'));
        rgb = (i == 1u) ? digit : ((rgb << 4u) | digit);
    }
    return rgb;
}

inline std::string FormatHexRgb(uint32_t rgb)
{
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "#%06X", rgb & 0xFFFFFFu);
    return buf;
}

inline std::string SlotCategoryName(uint8_t slot)
{
    switch (slot) {
        case WS_WEAPON_SLOT_FIST: return "Кулаки";
        case WS_WEAPON_SLOT_MELEE: return "Ближний бой";
        case WS_WEAPON_SLOT_HANDGUN: return "Пистолеты";
        case WS_WEAPON_SLOT_SHOTGUN: return "Дробовики";
        case WS_WEAPON_SLOT_SMG: return "Пистолеты-пулемёты";
        case WS_WEAPON_SLOT_RIFLE: return "Штурмовые винтовки";
        case WS_WEAPON_SLOT_SNIPER: return "Снайперские винтовки";
        case WS_WEAPON_SLOT_HEAVY: return "Тяжёлое оружие";
        case WS_WEAPON_SLOT_THROWN: return "Метательное";
        case WS_WEAPON_SLOT_SPECIAL: return "Специальное";
        case WS_WEAPON_SLOT_GIFT: return "Предметы";
        case WS_WEAPON_SLOT_PARACHUTE: return "Парашют";
        default: return "Слот #" + std::to_string(slot);
    }
}

inline std::string WeaponTypeName(uint8_t type)
{
    switch (type) {
        case 0: return "Кулаки";
        case 1: return "Кастет";
        case 2: return "Коса";
        case 3: return "Дубинка";
        case 4: return "Нож";
        case 5: return "Бита";
        case 6: return "Лопата";
        case 7: return "Кий";
        case 8: return "Катана";
        case 9: return "Бензопила";
        case 10: return "Фиолетовый дилдо";
        case 11: return "Дилдо";
        case 12: return "Вибратор";
        case 13: return "Серебряный вибратор";
        case 14: return "Цветы";
        case 15: return "Топор";
        case 16: return "Граната";
        case 17: return "Слезоточивый газ";
        case 18: return "Коктейль Молотова";
        case 22: return "Glock 19";
        case 23: return "Тайзер";
        case 24: return "Desert Eagle";
        case 25: return "Remington 870";
        case 26: return "Обрез";
        case 27: return "Сайга-12";
        case 28: return "ОЦ-14 Гроза";
        case 29: return "АКС-74У";
        case 30: return "АКМ";
        case 31: return "HK416";
        case 32: return "Tec-9";
        case 33: return "MSR";
        case 34: return "AWM";
        case 35: return "РПГ-7";
        case 36: return "Ракетница с наведением";
        case 37: return "Огнемёт";
        case 38: return "Миниган";
        case 39: return "Взрывпакет";
        case 40: return "Детонатор";
        case 41: return "Перцовый баллончик";
        case 42: return "Огнетушитель";
        case 43: return "Фотоаппарат";
        case 46: return "Парашют";
        default: return "Оружие #" + std::to_string(type);
    }
}

inline std::string WeaponCaliberName(uint8_t type)
{
    switch (type) {
        case 22: return "9x19 мм";
        case 24: return ".44 Magnum";
        case 25:
        case 26:
        case 27: return "12x70 мм";
        case 28:
        case 29: return "5.45x39 мм";
        case 30: return "7.62x39 мм";
        case 31: return "5.56x45 мм";
        case 33:
        case 34: return ".338 Magnum";
        case 35: return "40 мм";
        default: return {};
    }
}

inline std::string ComputeAmmoDisplay(const WsWeaponSlot& slotInfo, uint8_t slotId,
                                       int32_t& outMain, int32_t& outClip)
{
    outMain = -1;
    outClip = -1;
    if (slotId == WS_WEAPON_SLOT_FIST ||
        slotId == WS_WEAPON_SLOT_MELEE ||
        slotId == WS_WEAPON_SLOT_GIFT ||
        slotId == WS_WEAPON_SLOT_PARACHUTE) {
        return {};
    }
    if (slotInfo.total_ammo <= 0 && slotInfo.ammo_in_clip <= 0) {
        return {};
    }
    const int32_t mainVal = (slotInfo.total_ammo >= 0) ? slotInfo.total_ammo : slotInfo.ammo_in_clip;
    if (mainVal < 0) {
        return {};
    }
    int32_t clip = (slotInfo.ammo_in_clip >= 0)
                       ? slotInfo.ammo_in_clip
                       : ((slotInfo.clip_size > 0) ? slotInfo.clip_size : -1);
    if (slotInfo.ammo_in_clip < 0 && clip > mainVal) {
        clip = mainVal;
    }
    outMain = mainVal;
    outClip = clip;
    if (clip > 0) {
        return std::to_string(mainVal) + " / " + std::to_string(clip);
    }
    return std::to_string(mainVal);
}

inline std::string FormatAmmo(const WsWeaponSlot& slotInfo, uint8_t slotId)
{
    int32_t m = -1;
    int32_t c = -1;
    return ComputeAmmoDisplay(slotInfo, slotId, m, c);
}

inline WheelSector MakeSector(const WsWeaponState& st, uint8_t slotId)
{
    WheelSector sec{};
    sec.slot = slotId;
    sec.category = SlotCategoryName(slotId);
    if (slotId >= WS_WEAPON_SLOT_COUNT) return sec;

    const WsWeaponSlot& raw = st.slots[slotId];
    const bool isActive = (st.valid != 0u && st.active_slot == slotId);
    const bool present = (slotId == WS_WEAPON_SLOT_FIST) || (raw.present != 0u) || isActive;

    sec.available = present;
    sec.active = isActive;
    if (present) {
        sec.weaponId = (raw.present != 0u) ? static_cast<uint8_t>(raw.weapon_id)
                                           : (isActive ? static_cast<uint8_t>(st.active_weapon_id) : 0u);
        if (slotId == WS_WEAPON_SLOT_FIST && raw.present == 0u) {
            sec.weaponId = 0u;
        }
        sec.ammoInClip = raw.ammo_in_clip;
        sec.totalAmmo = raw.total_ammo;
        sec.maxClip = raw.clip_size;
        sec.label = WeaponTypeName(sec.weaponId);
        sec.caliber = WeaponCaliberName(sec.weaponId);
        sec.ammoText = ComputeAmmoDisplay(raw, slotId, sec.ammoMain, sec.ammoClip);
    } else {
        sec.weaponId = 0u;
        sec.label = sec.category;
    }
    return sec;
}

inline std::vector<WheelSector> BuildWheelSectors(const WsWeaponState& st, int layout)
{
    std::vector<uint8_t> sortedSlots;
    sortedSlots.reserve(WS_WEAPON_SLOT_COUNT);

    if (NormalizeLayout(layout) == 1) {
        // Режим «Только доступные» в строгом порядке переключения колёсиком 0..11.
        for (uint8_t s = 0u; s < WS_WEAPON_SLOT_COUNT; ++s) {
            const bool isActive = (st.valid != 0u && st.active_slot == s);
            const bool keep = (s == WS_WEAPON_SLOT_FIST) || (st.slots[s].present != 0u) || isActive;
            if (keep) {
                sortedSlots.push_back(s);
            }
        }
    } else {
        // Режим «GTA 5»: 8 базовых секторов + занятые доп. слоты, строго по возрастанию ID (как ScrollWeapon 0..11).
        for (uint8_t s = 0u; s < WS_WEAPON_SLOT_COUNT; ++s) {
            const bool isBase = (s <= WS_WEAPON_SLOT_SNIPER) || (s == WS_WEAPON_SLOT_THROWN);
            const bool isActive = (st.valid != 0u && st.active_slot == s);
            const bool occupied = (st.slots[s].present != 0u) || isActive;
            if (isBase || occupied) {
                sortedSlots.push_back(s);
            }
        }
    }

    // Циклический сдвиг так, чтобы слот 0 (Кулаки) находился снизу на 6 часов (индекс N / 2),
    // а каждый следующий слот колёсика (0 -> 1 -> 2 -> ... -> 11) шёл строго по часовой стрелке.
    std::vector<WheelSector> out;
    const size_t n = sortedSlots.size();
    out.reserve(n);
    if (n > 0u) {
        const size_t shift = n - (n / 2u);
        for (size_t i = 0u; i < n; ++i) {
            out.push_back(MakeSector(st, sortedSlots[(i + shift) % n]));
        }
    }
    return out;
}

inline int PickSectorByAngle(double dx, double dy, double deadzonePx, size_t count)
{
    if (count == 0u) return -1;
    if (dx * dx + dy * dy < deadzonePx * deadzonePx) return -1;

    // 12 часов — угол -PI/2; переводим в [0, 2*PI) по часовой стрелке, центр сектора 0 на 0 rad.
    double rel = std::atan2(dy, dx) + (kWheelPi * 0.5);
    const double twoPi = 2.0 * kWheelPi;
    while (rel < 0.0) rel += twoPi;
    while (rel >= twoPi) rel -= twoPi;

    const double sectorSpan = twoPi / static_cast<double>(count);
    double shifted = rel + sectorSpan * 0.5;
    if (shifted >= twoPi) shifted -= twoPi;

    int idx = static_cast<int>(std::floor(shifted / sectorSpan));
    if (idx < 0) idx = 0;
    if (static_cast<size_t>(idx) >= count) idx = static_cast<int>(count - 1u);
    return idx;
}

inline std::string BuildWheelStateJson(const WsWeaponState& st, const WheelSettings& cfg)
{
    const std::vector<WheelSector> sectors = BuildWheelSectors(st, cfg.layout);
    nlohmann::json j;
    j["valid"] = (st.valid != 0u);
    j["activeSlot"] = static_cast<int>(st.active_slot);
    j["activeWeaponId"] = static_cast<int>(st.active_weapon_id);
    j["switchBlocked"] = (st.switch_blocked != 0u);
    j["inVehicle"] = (st.in_vehicle != 0u);
    j["openOnScroll"] = cfg.openOnScroll;
    j["compactHud"] = (cfg.enabled && cfg.compactHud);
    j["scrollAutoCloseSec"] = ClampScrollAutoCloseSec(cfg.scrollAutoCloseSec);
    j["mode"] = NormalizeMode(cfg.mode);
    j["layout"] = NormalizeLayout(cfg.layout);
    j["scale"] = ClampScale(cfg.scale);
    j["bgDim"] = ClampBgDim(cfg.bgDim);
    j["accent"] = SanitizeAccent(cfg.accent);

    nlohmann::json arr = nlohmann::json::array();
    for (const auto& s : sectors) {
        nlohmann::json item;
        item["slot"] = static_cast<int>(s.slot);
        item["available"] = s.available;
        item["active"] = s.active;
        item["weaponId"] = static_cast<int>(s.weaponId);
        item["label"] = s.label;
        item["category"] = s.category;
        item["caliber"] = s.caliber;
        item["ammo"] = s.ammoText;
        item["ammoMain"] = s.ammoMain;
        item["ammoClip"] = s.ammoClip;
        arr.push_back(std::move(item));
    }
    j["sectors"] = std::move(arr);
    return j.dump();
}

} // namespace wswheel
