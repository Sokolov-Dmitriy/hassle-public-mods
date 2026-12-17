#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "core/wheel_logic.hpp"
#include "ws_embedded_assets.hpp"

namespace {

WsWeaponState MakeSampleWeaponState()
{
    WsWeaponState st{};
    st.struct_size = sizeof(st);
    st.valid = 1u;
    st.active_slot = WS_WEAPON_SLOT_RIFLE;
    st.active_weapon_id = 30u;

    st.slots[WS_WEAPON_SLOT_FIST].present = 1u;
    st.slots[WS_WEAPON_SLOT_FIST].weapon_id = 0u;

    st.slots[WS_WEAPON_SLOT_HANDGUN].present = 1u;
    st.slots[WS_WEAPON_SLOT_HANDGUN].weapon_id = 24u;
    st.slots[WS_WEAPON_SLOT_HANDGUN].ammo_in_clip = 7;
    st.slots[WS_WEAPON_SLOT_HANDGUN].total_ammo = 70;
    st.slots[WS_WEAPON_SLOT_HANDGUN].clip_size = 7;

    st.slots[WS_WEAPON_SLOT_RIFLE].present = 1u;
    st.slots[WS_WEAPON_SLOT_RIFLE].weapon_id = 30u;
    st.slots[WS_WEAPON_SLOT_RIFLE].ammo_in_clip = 24;
    st.slots[WS_WEAPON_SLOT_RIFLE].total_ammo = 240;
    st.slots[WS_WEAPON_SLOT_RIFLE].clip_size = 30;

    return st;
}

} // namespace

TEST_CASE("weapon and slot names map cleanly")
{
    CHECK(wswheel::WeaponTypeName(0u) == "Кулаки");
    CHECK(wswheel::WeaponTypeName(1u) == "Кастет");
    CHECK(wswheel::WeaponTypeName(22u) == "Glock 19");
    CHECK(wswheel::WeaponTypeName(24u) == "Desert Eagle");
    CHECK(wswheel::WeaponTypeName(30u) == "АКМ");
    CHECK(wswheel::WeaponTypeName(31u) == "HK416");
    CHECK(wswheel::WeaponTypeName(46u) == "Парашют");
    CHECK(wswheel::WeaponTypeName(99u) == "Оружие #99");
    CHECK(wswheel::WeaponCaliberName(30u) == "7.62x39 мм");
    CHECK(wswheel::WeaponCaliberName(0u).empty());

    CHECK(wswheel::SlotCategoryName(WS_WEAPON_SLOT_FIST) == "Кулаки");
    CHECK(wswheel::SlotCategoryName(WS_WEAPON_SLOT_HANDGUN) == "Пистолеты");
    CHECK(wswheel::SlotCategoryName(WS_WEAPON_SLOT_PARACHUTE) == "Парашют");
}

TEST_CASE("GTA 5 layout preserves monotonic clockwise ScrollWeapon order with Fist at bottom")
{
    WsWeaponState st = MakeSampleWeaponState();
    const auto base = wswheel::BuildWheelSectors(st, 0);
    REQUIRE(base.size() == 8u);
    // Строгий порядок по часовой стрелке [4, 5, 6, 8, 0, 1, 2, 3]: Кулаки (0) снизу на 6 часов (индекс 4)
    CHECK(base[0].slot == WS_WEAPON_SLOT_SMG);
    CHECK(!base[0].available);
    CHECK(base[1].slot == WS_WEAPON_SLOT_RIFLE);
    CHECK(base[1].active);
    CHECK(base[1].caliber == "7.62x39 мм");
    CHECK(base[4].slot == WS_WEAPON_SLOT_FIST);
    CHECK(base[4].available);
    CHECK(base[6].slot == WS_WEAPON_SLOT_HANDGUN);
    CHECK(base[6].available);
    CHECK(base[6].label == "Desert Eagle");

    // Занятые доп. слоты 7, 9, 10, 11 встраиваются по возрастанию slot ID: [6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5]
    st.slots[WS_WEAPON_SLOT_HEAVY].present = 1u;
    st.slots[WS_WEAPON_SLOT_HEAVY].weapon_id = 35u;
    st.slots[WS_WEAPON_SLOT_SPECIAL].present = 1u;
    st.slots[WS_WEAPON_SLOT_SPECIAL].weapon_id = 41u;
    st.slots[WS_WEAPON_SLOT_GIFT].present = 1u;
    st.slots[WS_WEAPON_SLOT_GIFT].weapon_id = 14u;
    st.slots[WS_WEAPON_SLOT_PARACHUTE].present = 1u;
    st.slots[WS_WEAPON_SLOT_PARACHUTE].weapon_id = 46u;

    const auto full = wswheel::BuildWheelSectors(st, 0);
    REQUIRE(full.size() == 12u);
    CHECK(full[0].slot == WS_WEAPON_SLOT_SNIPER);
    CHECK(full[1].slot == WS_WEAPON_SLOT_HEAVY);
    CHECK(full[3].slot == WS_WEAPON_SLOT_SPECIAL);
    CHECK(full[4].slot == WS_WEAPON_SLOT_GIFT);
    CHECK(full[5].slot == WS_WEAPON_SLOT_PARACHUTE);
    CHECK(full[6].slot == WS_WEAPON_SLOT_FIST);
}

TEST_CASE("Available-only layout places Fist at bottom in cyclic ScrollWeapon order")
{
    WsWeaponState st = MakeSampleWeaponState();
    st.slots[WS_WEAPON_SLOT_PARACHUTE].present = 1u;
    st.slots[WS_WEAPON_SLOT_PARACHUTE].weapon_id = 46u;

    const auto sectors = wswheel::BuildWheelSectors(st, 1);
    REQUIRE(sectors.size() == 4u);
    // [5, 11, 0, 2]: 0 на позиции 4/2 = 2 (6 часов)
    CHECK(sectors[0].slot == WS_WEAPON_SLOT_RIFLE);
    CHECK(sectors[1].slot == WS_WEAPON_SLOT_PARACHUTE);
    CHECK(sectors[2].slot == WS_WEAPON_SLOT_FIST);
    CHECK(sectors[3].slot == WS_WEAPON_SLOT_HANDGUN);
}

TEST_CASE("PickSectorByAngle respects deadzone and 12-o-clock origin")
{
    CHECK(wswheel::PickSectorByAngle(10.0, 10.0, 28.0, 8u) == -1);
    CHECK(wswheel::PickSectorByAngle(50.0, 0.0, 28.0, 0u) == -1);

    // Строго вверх (12 часов) -> сектор 0
    CHECK(wswheel::PickSectorByAngle(0.0, -100.0, 28.0, 8u) == 0);
    // Вправо (3 часа) -> сектор 2
    CHECK(wswheel::PickSectorByAngle(100.0, 0.0, 28.0, 8u) == 2);
    // Вниз (6 часов) -> сектор 4
    CHECK(wswheel::PickSectorByAngle(0.0, 100.0, 28.0, 8u) == 4);
    // Влево (9 часов) -> сектор 6
    CHECK(wswheel::PickSectorByAngle(-100.0, 0.0, 28.0, 8u) == 6);
}

TEST_CASE("FormatAmmo formats melee, reserve, and clip counts in GTA5 order")
{
    WsWeaponSlot s{};
    CHECK(wswheel::FormatAmmo(s, WS_WEAPON_SLOT_FIST).empty());

    s.ammo_in_clip = 7;
    s.total_ammo = 70;
    s.clip_size = 7;
    CHECK(wswheel::FormatAmmo(s, WS_WEAPON_SLOT_HANDGUN) == "70 / 7");
    CHECK(wswheel::FormatAmmo(s, WS_WEAPON_SLOT_MELEE).empty());
    CHECK(wswheel::FormatAmmo(s, WS_WEAPON_SLOT_PARACHUTE).empty());

    s.ammo_in_clip = -1;
    s.total_ammo = 300;
    s.clip_size = 30;
    CHECK(wswheel::FormatAmmo(s, WS_WEAPON_SLOT_RIFLE) == "300 / 30");

    s.ammo_in_clip = -1;
    s.total_ammo = 10;
    s.clip_size = 30;
    CHECK(wswheel::FormatAmmo(s, WS_WEAPON_SLOT_RIFLE) == "10 / 10");

    s.ammo_in_clip = -1;
    s.total_ammo = 5;
    s.clip_size = 7;
    CHECK(wswheel::FormatAmmo(s, WS_WEAPON_SLOT_HANDGUN) == "5 / 5");

    s.ammo_in_clip = -1;
    s.total_ammo = 15;
    s.clip_size = 0;
    CHECK(wswheel::FormatAmmo(s, WS_WEAPON_SLOT_THROWN) == "15");
}

TEST_CASE("BuildWheelStateJson produces valid payload with clamped settings")
{
    CHECK(wswheel::ClampScrollAutoCloseSec(-1.0) == 1);
    CHECK(wswheel::ClampScrollAutoCloseSec(2.0) == 2);
    CHECK(wswheel::ClampScrollAutoCloseSec(99.0) == 5);

    WsWeaponState st = MakeSampleWeaponState();
    wswheel::WheelSettings cfg{};
    cfg.scale = 500;
    cfg.bgDim = -10;
    cfg.scrollAutoCloseSec = 99;
    cfg.accent = "#8ce68c";

    const auto parsed = nlohmann::json::parse(wswheel::BuildWheelStateJson(st, cfg));
    CHECK(parsed["valid"] == true);
    CHECK(parsed["activeSlot"] == WS_WEAPON_SLOT_RIFLE);
    CHECK(parsed["scale"] == wswheel::kMaxScale);
    CHECK(parsed["bgDim"] == wswheel::kMinBgDim);
    CHECK(parsed["openOnScroll"] == true);
    CHECK(parsed["compactHud"] == true);
    CHECK(parsed["scrollAutoCloseSec"] == wswheel::kMaxScrollAutoCloseSec);
    CHECK(parsed["accent"] == "#8CE68C");
    CHECK(parsed["sectors"].size() == 8u);
    CHECK(parsed["sectors"][6]["ammoMain"] == 70);
    CHECK(parsed["sectors"][6]["ammoClip"] == 7);
    CHECK(parsed["sectors"][1]["caliber"] == "7.62x39 мм");
    CHECK(parsed["sectors"][4]["ammoMain"] == -1);

    cfg.compactHud = false;
    const auto compactOff = nlohmann::json::parse(wswheel::BuildWheelStateJson(st, cfg));
    CHECK(compactOff["compactHud"] == false);

    cfg.compactHud = true;
    cfg.enabled = false;
    const auto modOff = nlohmann::json::parse(wswheel::BuildWheelStateJson(st, cfg));
    CHECK(modOff["compactHud"] == false);
}

TEST_CASE("Brass Knuckles in slot 0 preserves weaponId 1 and melee name")
{
    WsWeaponState st = MakeSampleWeaponState();
    st.slots[WS_WEAPON_SLOT_FIST].present = 1u;
    st.slots[WS_WEAPON_SLOT_FIST].weapon_id = 1u;
    st.active_slot = WS_WEAPON_SLOT_FIST;
    st.active_weapon_id = 1u;

    const auto sectors = wswheel::BuildWheelSectors(st, 0);
    REQUIRE(sectors.size() == 8u);
    CHECK(sectors[4].slot == WS_WEAPON_SLOT_FIST);
    CHECK(sectors[4].weaponId == 1u);
    CHECK(sectors[4].label == "Кастет");
    CHECK(sectors[4].ammoText.empty());
    CHECK(sectors[4].ammoMain == -1);
}

TEST_CASE("Embedded wheel UI assets follow Workshop UI hygiene")
{
    const std::string htmlCode(ws_assets::ui_wheel_html);
    CHECK(htmlCode.find("id=\"ws-wheel-root\"") != std::string::npos);
    CHECK(htmlCode.find("id=\"ws-ammo-hud\"") != std::string::npos);
    CHECK(htmlCode.find("data-ws-mod=\"sokolovds.weapon-wheel\"") != std::string::npos);

    const std::string jsCode(ws_assets::ui_wheel_js);
    CHECK(jsCode.find("sokolovds.weapon-wheel") != std::string::npos);
    CHECK(jsCode.find("data-ws-mod") != std::string::npos);
    CHECK(jsCode.find("data-ws-mod-hide") != std::string::npos);
    CHECK(jsCode.find("setAttribute(HIDE_ATTR, MOD_ID)") != std::string::npos);
    CHECK(jsCode.find("isPageDetached") != std::string::npos);
    const size_t syncPos = jsCode.find("function syncHideNativeSelector()");
    REQUIRE(syncPos != std::string::npos);
    const size_t syncEnd = jsCode.find("var disposed = false;", syncPos);
    REQUIRE(syncEnd != std::string::npos);
    const std::string syncFn = jsCode.substr(syncPos, syncEnd - syncPos);
    CHECK(syncFn.find("setAttribute('data-ws-mod'") == std::string::npos);
    CHECK(jsCode.find("syncHideNativeSelector") != std::string::npos);
    CHECK(jsCode.find("restoreNativeSelector") != std::string::npos);
    CHECK(jsCode.find("createModEl") != std::string::npos);
    CHECK(jsCode.find("createModSvgEl") != std::string::npos);
    CHECK(jsCode.find("document.head") == std::string::npos);
    CHECK(jsCode.find("ws-wheel-hide-native-style") == std::string::npos);
}
