#include "plugin/gun_pack_plugin.hpp"

#include "core/catalog.hpp"
#include "core/ui_scripts.hpp"
#include "runtime/file_cache.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace wsguns {

void GunPackPlugin::PushUiState()
{
    if (!host_.valid()) return;

    std::string script;
    std::string catScript;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!st_.settingsPageRegistered || !st_.settingsOpen) return;
        if (st_.catalogLoaded && !st_.catSentToJs) {
            catScript = BuildCatalogScript(st_.catalog);
            st_.catSentToJs = true;
        }
        script = BuildStateScript(MakeUiSnapshot(st_));
    }
    if (!catScript.empty()) {
        host_.ui_page_eval(kSettingsPageId, catScript);
    }
    host_.ui_page_eval(kSettingsPageId, script);
}

void GunPackPlugin::QueueAtlasesIfNeeded()
{
    std::string chB64;
    std::string snB64;
    std::string skB64;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!st_.settingsOpen) return;
        chB64 = st_.chAtlasB64;
        snB64 = st_.snAtlasB64;
        skB64 = st_.skAtlasB64;
    }
    atlasStreamer_.QueueIfNeeded(chB64, snB64, skB64);
}

void GunPackPlugin::ShowSettingsModal()
{
    if (!host_.valid()) return;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!st_.settingsPageRegistered) return;
    }
    if (host_.ui_page_show(kSettingsPageId) != WS_OK) return;

    {
        std::lock_guard<std::mutex> lk(mu_);
        st_.settingsOpen = true;
        st_.catSentToJs = false;
    }
    atlasStreamer_.SetOpen(true);
    host_.ui_page_eval(kSettingsPageId, SettingsBootScript());
    PushUiState();
    scope_.task_post(host_, [this]() { assetLoader_.EnsureAssetsLoaded(/*forceRefresh=*/false); });
}

void GunPackPlugin::HideSettingsModal()
{
    atlasStreamer_.SetOpen(false);
    {
        std::lock_guard<std::mutex> lk(mu_);
        st_.settingsOpen = false;
        st_.pickerKind.clear();
        st_.pickerId.clear();
    }
    if (host_.valid()) {
        host_.ui_page_hide(kSettingsPageId);
    }
}

void GunPackPlugin::SetEnabled(bool en)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        st_.enabled = en;
        st_.statusText = en ? "Замена прицелов включена" : "Замена прицелов выключена";
    }
    host_.prefs_set_bool(kPrefEnabled, en);
    PushUiState();
    scope_.task_post(host_, [this]() { assetLoader_.ApplyAllCrosshairs(/*allowDownload=*/true); });
}

void GunPackPlugin::SetSkinsEnabled(bool en)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        st_.skinsEnabled = en;
        st_.statusText = en ? "3D-скины оружия включены" : "3D-скины оружия выключены";
    }
    host_.prefs_set_bool(kPrefSkinsEnabled, en);
    PushUiState();
    scope_.task_post(host_, [this]() { assetLoader_.ApplyAllSkins(/*allowDownload=*/true); });
}

void GunPackPlugin::SetSizePx(double rawSize)
{
    const int clamped = ClampSizePx(rawSize);
    {
        std::lock_guard<std::mutex> lk(mu_);
        st_.sizePx = clamped;
        st_.statusText = "Размер прицела: " + std::to_string(clamped) + " px";
    }
    host_.prefs_set_int(kPrefSizePx, clamped);
    PushUiState();
    scope_.task_post(host_, [this]() { assetLoader_.ApplyAllCrosshairs(/*allowDownload=*/false); });
}

size_t GunPackPlugin::CountFilteredRegularCrosshairsLocked() const
{
    if (!st_.catalogLoaded) return 0u;
    if (st_.filter == "all") return st_.catalog.crosshairs.size();

    size_t n = 0u;
    for (const auto& it : st_.catalog.crosshairs) {
        if (st_.filter == "fav") {
            if (std::find(st_.favorites.begin(), st_.favorites.end(), it.id) != st_.favorites.end()) {
                ++n;
            }
        } else if (st_.filter == "assigned") {
            bool used = false;
            for (const auto& kv : st_.slotWeapons) {
                if (kv.second == it.id) {
                    used = true;
                    break;
                }
            }
            if (used) ++n;
        }
    }
    return n;
}

void GunPackPlugin::ClearAllSlots()
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        st_.slotSniper.clear();
        st_.slotWeapons.clear();
        st_.statusText = "Все прицелы сброшены";
    }
    host_.prefs_set_str(kPrefSlotDefault, "");
    host_.prefs_set_str(kPrefSlotKill, "");
    host_.prefs_set_str(kPrefSlotSniper, "");
    host_.prefs_set_str(kPrefSlotWeapons, "");
    host_.crosshair_clear(WS_CROSSHAIR_ALL);
    PushUiState();
}

void GunPackPlugin::ClearAllSkins()
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        st_.skinMap.clear();
        st_.statusText = "Все 3D-скины сброшены";
    }
    host_.prefs_set_str(kPrefSkinMap, "");
    host_.weapon_skin_clear();
    PushUiState();
}

void GunPackPlugin::ToggleCrosshairWeapon(std::string_view weaponId, std::string_view chId)
{
    if (!IsWeaponSlotId(weaponId) || !IsValidCrosshairId(chId)) return;

    bool removed = false;
    std::string wmapStr;
    SlotApplyReq req;
    const std::string wid(weaponId);
    const std::string cid(chId);
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!st_.catalogLoaded) {
            st_.statusText = "Каталог ещё не загружен";
            return;
        }
        const auto* ch = FindCrosshair(st_.catalog, cid);
        if (!ch) return;
        auto it = st_.slotWeapons.find(wid);
        if (it != st_.slotWeapons.end() && it->second == cid) {
            st_.slotWeapons.erase(it);
            removed = true;
            st_.statusText = "Прицел #" + cid + " снят с оружия";
        } else {
            st_.slotWeapons[wid] = cid;
            req.sdkSlot = WS_CROSSHAIR_WEAPON;
            req.weaponId = wid;
            req.itemId = cid;
            req.relFile = ch->file;
            req.slotName = wid;
            st_.statusText = "Назначен прицел #" + cid;
        }
        wmapStr = SerializeWeaponMap(st_.slotWeapons);
    }

    host_.prefs_set_str(kPrefSlotWeapons, wmapStr);
    if (removed) {
        host_.crosshair_clear(WS_CROSSHAIR_WEAPON, wid);
    } else if (!req.relFile.empty()) {
        scope_.task_post(host_, [this, req]() { assetLoader_.ApplySlot(req, /*allowDownload=*/true); });
    }
    PushUiState();
}

void GunPackPlugin::ApplyCrosshairAllWeapons(std::string_view chId)
{
    if (!IsValidCrosshairId(chId)) return;

    std::string wmapStr;
    std::vector<SlotApplyReq> reqs;
    const std::string cid(chId);
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!st_.catalogLoaded) {
            st_.statusText = "Каталог ещё не загружен";
            return;
        }
        const auto* ch = FindCrosshair(st_.catalog, cid);
        if (!ch) return;
        for (const auto& def : kWeaponSlots) {
            st_.slotWeapons[def.id] = cid;
            reqs.push_back(SlotApplyReq{WS_CROSSHAIR_WEAPON, def.id, cid, ch->file, def.id});
        }
        wmapStr = SerializeWeaponMap(st_.slotWeapons);
        st_.statusText = "Прицел #" + cid + " установлен на всё оружие";
    }

    host_.prefs_set_str(kPrefSlotWeapons, wmapStr);
    PushUiState();
    if (!reqs.empty()) {
        scope_.task_post(host_, [this, reqs]() {
            for (const auto& req : reqs) {
                assetLoader_.ApplySlot(req, /*allowDownload=*/true);
            }
        });
    }
}

void GunPackPlugin::ClearCrosshairItem(std::string_view chId)
{
    if (!IsValidCrosshairId(chId)) return;

    std::vector<std::string> cleared;
    std::string wmapStr;
    const std::string cid(chId);
    {
        std::lock_guard<std::mutex> lk(mu_);
        for (auto it = st_.slotWeapons.begin(); it != st_.slotWeapons.end();) {
            if (it->second == cid) {
                cleared.push_back(it->first);
                it = st_.slotWeapons.erase(it);
            } else {
                ++it;
            }
        }
        wmapStr = SerializeWeaponMap(st_.slotWeapons);
        st_.statusText = cleared.empty() ? "Нечего снимать" : ("Прицел #" + cid + " снят со всех пушек");
    }

    if (!cleared.empty()) {
        host_.prefs_set_str(kPrefSlotWeapons, wmapStr);
        for (const auto& wid : cleared) {
            host_.crosshair_clear(WS_CROSSHAIR_WEAPON, wid);
        }
    }
    PushUiState();
}

void GunPackPlugin::ApplySniperScope(std::string_view snId)
{
    if (!IsValidCrosshairId(snId)) return;

    SlotApplyReq req;
    const std::string sid(snId);
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!st_.catalogLoaded) {
            st_.statusText = "Каталог ещё не загружен";
            return;
        }
        const auto* sn = FindSniper(st_.catalog, sid);
        if (!sn) return;
        st_.slotSniper = sid;
        req.sdkSlot = WS_CROSSHAIR_SNIPER;
        req.itemId = sid;
        req.relFile = sn->file;
        req.slotName = "sniper";
        st_.statusText = "Снайперский прицел «" + sn->name + "» установлен";
    }

    host_.prefs_set_str(kPrefSlotSniper, sid);
    PushUiState();
    scope_.task_post(host_, [this, req]() { assetLoader_.ApplySlot(req, /*allowDownload=*/true); });
}

void GunPackPlugin::ClearSniperScope()
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        st_.slotSniper.clear();
        st_.statusText = "Снайперский прицел снят";
    }
    host_.prefs_set_str(kPrefSlotSniper, "");
    host_.crosshair_clear(WS_CROSSHAIR_SNIPER);
    PushUiState();
}

void GunPackPlugin::ToggleSkinWeapon(std::string_view weaponName, std::string_view skinId)
{
    if (!IsSkinWeaponName(weaponName) || !IsValidCrosshairId(skinId)) return;

    bool removed = false;
    std::string mapStr;
    SkinApplyReq req;
    const std::string wn(weaponName);
    const std::string sid(skinId);
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!st_.catalogLoaded || !st_.catalog.hasSkins) {
            st_.statusText = "Каталог скинов ещё не загружен";
            return;
        }
        const auto* sk = FindSkin(st_.catalog, sid);
        if (!sk) return;
        auto it = st_.skinMap.find(wn);
        if (it != st_.skinMap.end() && it->second == sid) {
            st_.skinMap.erase(it);
            removed = true;
            st_.statusText = "Скин «" + sk->name + "» снят с " + wn;
        } else {
            st_.skinMap[wn] = sid;
            req.weaponName = wn;
            req.skinId = sid;
            req.relFile = sk->file;
            st_.statusText = "Скин «" + sk->name + "» -> " + wn;
        }
        mapStr = SerializeSkinMap(st_.skinMap);
    }

    host_.prefs_set_str(kPrefSkinMap, mapStr);
    if (removed) {
        host_.weapon_skin_clear(wn);
    } else if (!req.relFile.empty()) {
        scope_.task_post(host_, [this, req]() { assetLoader_.ApplySkin(req, /*allowDownload=*/true); });
    }
    PushUiState();
}

void GunPackPlugin::ApplySkinAllWeapons(std::string_view skinId)
{
    if (!IsValidCrosshairId(skinId)) return;

    std::string mapStr;
    std::vector<SkinApplyReq> reqs;
    const std::string sid(skinId);
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!st_.catalogLoaded || !st_.catalog.hasSkins) {
            st_.statusText = "Каталог скинов ещё не загружен";
            return;
        }
        const auto* sk = FindSkin(st_.catalog, sid);
        if (!sk) return;
        for (const auto& def : kSkinWeapons) {
            st_.skinMap[def.id] = sid;
            reqs.push_back(SkinApplyReq{def.id, sid, sk->file});
        }
        mapStr = SerializeSkinMap(st_.skinMap);
        st_.statusText = "Скин «" + sk->name + "» установлен на всё оружие";
    }

    host_.prefs_set_str(kPrefSkinMap, mapStr);
    PushUiState();
    if (!reqs.empty()) {
        scope_.task_post(host_, [this, reqs]() {
            for (const auto& req : reqs) {
                assetLoader_.ApplySkin(req, /*allowDownload=*/true);
            }
        });
    }
}

void GunPackPlugin::ClearSkinItem(std::string_view skinId)
{
    if (!IsValidCrosshairId(skinId)) return;

    std::vector<std::string> cleared;
    std::string mapStr;
    const std::string sid(skinId);
    {
        std::lock_guard<std::mutex> lk(mu_);
        for (auto it = st_.skinMap.begin(); it != st_.skinMap.end();) {
            if (it->second == sid) {
                cleared.push_back(it->first);
                it = st_.skinMap.erase(it);
            } else {
                ++it;
            }
        }
        mapStr = SerializeSkinMap(st_.skinMap);
        st_.statusText = cleared.empty() ? "Нечего снимать" : ("Скин #" + sid + " снят со всех пушек");
    }

    if (!cleared.empty()) {
        host_.prefs_set_str(kPrefSkinMap, mapStr);
        for (const auto& wn : cleared) {
            host_.weapon_skin_clear(wn);
        }
    }
    PushUiState();
}

void GunPackPlugin::OnPageEvent(std::string_view pageId, std::string_view event, std::string_view payload)
{
    if (!host_.valid() || pageId != kSettingsPageId) return;

    if (event == "close") {
        HideSettingsModal();
    } else if (event == "refresh") {
        atlasStreamer_.InvalidateAll();
        scope_.task_post(host_, [this]() { assetLoader_.EnsureAssetsLoaded(/*forceRefresh=*/true); });
    } else if (event == "mode") {
        {
            std::lock_guard<std::mutex> lk(mu_);
            st_.mode = SanitizeMode(payload);
            st_.pickerKind.clear();
            st_.pickerId.clear();
        }
        PushUiState();
    } else if (event == "ch_type") {
        {
            std::lock_guard<std::mutex> lk(mu_);
            st_.chType = SanitizeChType(payload);
            st_.page = 0;
            st_.pickerKind.clear();
            st_.pickerId.clear();
        }
        PushUiState();
    } else if (event == "toggle") {
        bool next = true;
        {
            std::lock_guard<std::mutex> lk(mu_);
            next = !st_.enabled;
        }
        SetEnabled(next);
    } else if (event == "toggle_skins") {
        bool next = true;
        {
            std::lock_guard<std::mutex> lk(mu_);
            next = !st_.skinsEnabled;
        }
        SetSkinsEnabled(next);
    } else if (event == "size_dec" || event == "size_inc") {
        int cur = kDefaultSizePx;
        {
            std::lock_guard<std::mutex> lk(mu_);
            cur = st_.sizePx;
        }
        const int delta = (event == "size_inc") ? kSizeStepPx : -kSizeStepPx;
        SetSizePx(static_cast<double>(cur + delta));
    } else if (event == "bg") {
        const std::string clean = SanitizeBg(payload);
        {
            std::lock_guard<std::mutex> lk(mu_);
            st_.bg = clean;
        }
        host_.prefs_set_str(kPrefBg, clean);
        PushUiState();
    } else if (event == "filter") {
        const std::string flt = SanitizeFilter(payload);
        {
            std::lock_guard<std::mutex> lk(mu_);
            st_.filter = flt;
            st_.page = 0;
        }
        PushUiState();
    } else if (event == "skin_filter") {
        const std::string flt = SanitizeFilter(payload);
        {
            std::lock_guard<std::mutex> lk(mu_);
            st_.skinFilter = flt;
        }
        PushUiState();
    } else if (event == "page") {
        {
            std::lock_guard<std::mutex> lk(mu_);
            const size_t totalItems = CountFilteredRegularCrosshairsLocked();
            constexpr size_t perPg = kCrosshairsPerPage;
            const int maxPg = totalItems > 0u ? static_cast<int>((totalItems - 1u) / perPg) : 0;
            if (payload == "first") st_.page = 0;
            else if (payload == "prev") st_.page = std::max(0, st_.page - 1);
            else if (payload == "next") st_.page = std::min(maxPg, st_.page + 1);
            else if (payload == "last") st_.page = maxPg;
        }
        PushUiState();
    } else if (event == "open_picker") {
        std::string kind, id;
        if (!ParseTaggedId(payload, kind, id)) return;
        const std::string cleanKind = SanitizePickerKind(kind);
        if (cleanKind != "ch" && cleanKind != "sk") return;
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (!st_.catalogLoaded) return;
            const bool exists = (cleanKind == "ch") ? (FindCrosshair(st_.catalog, id) != nullptr)
                                                    : (FindSkin(st_.catalog, id) != nullptr);
            if (!exists) return;
            st_.pickerKind = cleanKind;
            st_.pickerId = std::move(id);
        }
        PushUiState();
    } else if (event == "toggle_sniper") {
        bool alreadyActive = false;
        {
            std::lock_guard<std::mutex> lk(mu_);
            alreadyActive = (!payload.empty() && st_.slotSniper == payload);
        }
        if (alreadyActive) {
            ClearSniperScope();
        } else {
            ApplySniperScope(payload);
        }
    } else if (event == "close_picker") {
        {
            std::lock_guard<std::mutex> lk(mu_);
            st_.pickerKind.clear();
            st_.pickerId.clear();
        }
        PushUiState();
    } else if (event == "fav") {
        std::string kind, id;
        if (!ParseTaggedId(payload, kind, id)) return;
        const std::string cleanKind = SanitizePickerKind(kind);
        if (cleanKind.empty()) return;
        const char* prefKey = kPrefFavorites;
        std::string favStr;
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (cleanKind == "sn") {
                ToggleFavorite(st_.favSniper, id);
                favStr = SerializeFavorites(st_.favSniper);
                prefKey = kPrefFavSniper;
            } else if (cleanKind == "sk") {
                ToggleFavorite(st_.favSkins, id);
                favStr = SerializeFavorites(st_.favSkins);
                prefKey = kPrefFavSkins;
            } else {
                ToggleFavorite(st_.favorites, id);
                favStr = SerializeFavorites(st_.favorites);
                prefKey = kPrefFavorites;
            }
        }
        host_.prefs_set_str(prefKey, favStr);
        PushUiState();
    } else if (event == "toggle_ch_weapon") {
        std::string weaponId, chId;
        if (ParseTaggedId(payload, weaponId, chId)) {
            ToggleCrosshairWeapon(weaponId, chId);
        }
    } else if (event == "apply_ch_all") {
        ApplyCrosshairAllWeapons(payload);
    } else if (event == "clear_ch_item") {
        ClearCrosshairItem(payload);
    } else if (event == "apply_sniper") {
        ApplySniperScope(payload);
    } else if (event == "clear_sniper") {
        ClearSniperScope();
    } else if (event == "clear_all") {
        ClearAllSlots();
    } else if (event == "toggle_skin_weapon") {
        std::string weaponName, skinId;
        if (ParseTaggedId(payload, weaponName, skinId)) {
            ToggleSkinWeapon(weaponName, skinId);
        }
    } else if (event == "apply_skin_all") {
        ApplySkinAllWeapons(payload);
    } else if (event == "clear_skin_item") {
        ClearSkinItem(payload);
    } else if (event == "clear_all_skins") {
        ClearAllSkins();
    }
}

void GunPackPlugin::OnSettingsEvent(std::string_view controlId)
{
    if (!host_.valid()) return;
    if (controlId == kCtrlOpen) {
        ShowSettingsModal();
    }
}

void GunPackPlugin::OnLifecycleEvent(uint32_t event, std::string_view payload)
{
    if (!host_.valid()) return;

    if (event == WS_EV_UI_READY) {
        atlasStreamer_.SetOpen(false);
        atlasStreamer_.InvalidateAll();
        {
            std::lock_guard<std::mutex> lk(mu_);
            st_.settingsOpen = false;
            st_.catSentToJs = false;
        }
        scope_.task_post(host_, [this]() {
            assetLoader_.ApplyAllCrosshairs(/*allowDownload=*/true);
            assetLoader_.ApplyAllSkins(/*allowDownload=*/true);
        });
    } else if (event == WS_EV_PAGE_HIDDEN) {
        if (payload == kSettingsPageId) {
            atlasStreamer_.SetOpen(false);
            std::lock_guard<std::mutex> lk(mu_);
            st_.settingsOpen = false;
            st_.pickerKind.clear();
            st_.pickerId.clear();
        }
    } else if (event == WS_EV_WINDOW_OPEN) {
        if (payload == "MainMenu") {
            HideSettingsModal();
        }
    }
}

uint32_t GunPackPlugin::Init(ws::Host host)
{
    Shutdown();

    if (!host.check_abi()) {
        return WS_ERR_UNSUPPORTED;
    }

    const std::string dataDirStr = host.get_data_dir().value_or(std::string{});
    const bool enabled = host.prefs_get_bool(kPrefEnabled, true);
    const bool skinsEnabled = host.prefs_get_bool(kPrefSkinsEnabled, true);
    int sizePx = kDefaultSizePx;
    double sizeVal = 0.0;
    if (host.prefs_get_num(kPrefSizePx, sizeVal) == WS_OK) {
        sizePx = SanitizeSizePx(static_cast<int>(sizeVal + 0.5));
    }

    const std::string bg = SanitizeBg(host.prefs_get_str_or(kPrefBg, ""));
    const std::string sniperId = host.prefs_get_str_or(kPrefSlotSniper, "");
    const auto wmap = ParseWeaponMap(host.prefs_get_str_or(kPrefSlotWeapons, ""));
    const auto smap = ParseSkinMap(host.prefs_get_str_or(kPrefSkinMap, ""));
    const auto favs = ParseFavorites(host.prefs_get_str_or(kPrefFavorites, ""));
    const auto favSn = ParseFavorites(host.prefs_get_str_or(kPrefFavSniper, ""));
    const auto favSk = ParseFavorites(host.prefs_get_str_or(kPrefFavSkins, ""));

    const uint32_t regRc = host.ui_page_register(kSettingsPageId, SettingsPageHtml());
    if (regRc == WS_ERR_UNSUPPORTED) {
        return WS_ERR_UNSUPPORTED;
    }
    const bool pageReg = (regRc == WS_OK);
    if (pageReg) {
        host.ui_page_set_options(kSettingsPageId, WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
    }

    scope_.rearm();
    host_ = host;

    {
        std::lock_guard<std::mutex> lk(mu_);
        st_ = GunPackState{};
        if (!dataDirStr.empty()) st_.dataDir = fs::u8path(dataDirStr);
        st_.settingsPageRegistered = pageReg;
        st_.enabled = enabled;
        st_.skinsEnabled = skinsEnabled;
        st_.sizePx = sizePx;
        st_.bg = bg;
        if (IsValidCrosshairId(sniperId)) st_.slotSniper = sniperId;
        st_.slotWeapons = wmap;
        st_.skinMap = smap;
        st_.favorites = favs;
        st_.favSniper = favSn;
        st_.favSkins = favSk;
    }

    atlasStreamer_.Configure(host_, kSettingsPageId, [this]() { PushUiState(); });
    assetLoader_.Configure(
        host_, &scope_, &mu_, &st_,
        [this]() { PushUiState(); },
        [this]() { QueueAtlasesIfNeeded(); });

    if (pageReg) {
        scope_ += host_.ui_page_on_event(
            [this](std::string_view pid, std::string_view ev, std::string_view pl) {
                OnPageEvent(pid, ev, pl);
            });
    }

    host_.settings_add_button(kCtrlOpen, "Каталог прицелов и скинов");
    scope_ += host_.settings_on_event([this](std::string_view cid, double) {
        OnSettingsEvent(cid);
    });

    ws::Subscription rawCmdSub = host_.command_register_raw("/guns", [this](std::string_view) {
        ShowSettingsModal();
    });
    if (!rawCmdSub) {
        host_.log_warn("command_register_raw(/guns) failed: " + std::to_string(rawCmdSub.error()));
    } else {
        scope_ += std::move(rawCmdSub);
    }

    scope_ += host_.command_register("open", [this](std::string_view) {
        ShowSettingsModal();
    });

    auto evHandler = [this](uint32_t ev, std::string_view pl) { OnLifecycleEvent(ev, pl); };
    scope_ += host_.event_subscribe(WS_EV_UI_READY, evHandler);
    scope_ += host_.event_subscribe(WS_EV_WINDOW_OPEN, evHandler);
    scope_ += host_.event_subscribe(WS_EV_PAGE_HIDDEN, evHandler);

    const uint32_t taskRc = scope_.task_post(host_, [this]() {
        fs::path dataDir;
        {
            std::lock_guard<std::mutex> lk(mu_);
            dataDir = st_.dataDir;
        }
        if (!dataDir.empty()) {
            std::string diskCat;
            GunsCatalog parsed;
            if (ReadFileBytes(dataDir / "catalog.json", diskCat) &&
                ParseCatalogJson(diskCat, parsed, nullptr)) {
                std::lock_guard<std::mutex> lk(mu_);
                st_.catalog = std::move(parsed);
                st_.catalogLoaded = true;
            }
        }
        assetLoader_.ApplyAllCrosshairs(/*allowDownload=*/true);
        assetLoader_.ApplyAllSkins(/*allowDownload=*/true);
    });
    if (taskRc == WS_ERR_UNSUPPORTED) {
        Shutdown();
        return WS_ERR_UNSUPPORTED;
    }

    host_.log_info("sokolovds.gun-pack initialized (crosshairs + 3D skins)");
    return WS_OK;
}

void GunPackPlugin::Shutdown()
{
    scope_.reset();
    atlasStreamer_.Reset();
    assetLoader_.Reset();

    bool pageReg = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        pageReg = st_.settingsPageRegistered;
        st_.settingsPageRegistered = false;
        st_.settingsOpen = false;
        st_.inFlightItems.clear();
    }

    if (host_.valid()) {
        host_.crosshair_clear(WS_CROSSHAIR_ALL);
        host_.weapon_skin_clear();
        if (pageReg) {
            host_.ui_page_eval(kSettingsPageId, SettingsCleanupScript());
            host_.ui_page_hide(kSettingsPageId);
            host_.ui_page_unregister(kSettingsPageId);
        }
        host_ = ws::Host{};
    }
}

} // namespace wsguns
