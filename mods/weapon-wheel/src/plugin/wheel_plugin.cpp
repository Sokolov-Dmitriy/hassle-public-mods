#include "plugin/wheel_plugin.hpp"

#include <cstdlib>
#include <string>

#include <nlohmann/json.hpp>

#include "ws_embedded_assets.hpp"

namespace wswheel {
namespace {

constexpr const char* kPageId = "wheel";
constexpr const char* kPrefEnabled = "enabled";
constexpr const char* kPrefOpenOnScroll = "open_on_scroll";
constexpr const char* kPrefCompactHud = "compact_hud";
constexpr const char* kPrefScrollAutoClose = "scroll_autoclose";
constexpr const char* kPrefHotkey = "hotkey";
constexpr const char* kPrefMode = "mode";
constexpr const char* kPrefLayout = "layout";
constexpr const char* kPrefScale = "scale";
constexpr const char* kPrefBgDim = "bg_dim";
constexpr const char* kPrefAccent = "accent";
constexpr uint32_t kRefreshIntervalMs = 250u;

std::string ComposePageHtml()
{
    std::string html;
    html.reserve(ws_assets::ui_wheel_css.size() + ws_assets::ui_wheel_html.size() + 128u);
    html += "<style id=\"sokolovds-weapon-wheel-style\" data-ws-mod=\"sokolovds.weapon-wheel\">";
    html.append(ws_assets::ui_wheel_css);
    html += "</style>";
    html.append(ws_assets::ui_wheel_html);
    return html;
}

int ParseSlotPayload(std::string_view payload)
{
    if (payload.empty()) return -1;
    const auto j = nlohmann::json::parse(payload.begin(), payload.end(), nullptr, false);
    if (j.is_discarded()) return -1;
    if (j.is_object() && j.contains("slot") && j["slot"].is_number_integer()) {
        return j["slot"].get<int>();
    }
    if (j.is_number_integer()) {
        return j.get<int>();
    }
    return -1;
}

} // namespace

void WheelPlugin::RegisterSettings()
{
    host_.settings_add_toggle(kPrefEnabled, "Колесо выбора оружия", settings_.enabled);
    host_.settings_add_toggle(kPrefOpenOnScroll, "Открывать колёсиком мыши", settings_.openOnScroll);
    host_.settings_add_slider(kPrefScrollAutoClose, "Автозакрытие после колёсика (сек)",
                              kMinScrollAutoCloseSec, kMaxScrollAutoCloseSec, 1,
                              settings_.scrollAutoCloseSec);
    host_.settings_add_toggle(kPrefCompactHud, "Компактный оружейный HUD",
                              settings_.compactHud);
    host_.settings_add_keybind(kPrefHotkey, "Клавиша колеса", settings_.hotkey, settings_.hotkeyMods);
    host_.settings_add_select(kPrefMode, "Режим клавиши", {"Удержание", "Нажатие"}, settings_.mode);
    host_.settings_add_select(kPrefLayout, "Раскладка секторов",
                              {"GTA 5 (фиксированные)", "Только доступные"}, settings_.layout);
    host_.settings_add_slider(kPrefScale, "Масштаб колеса (%)",
                              kMinScale, kMaxScale, 5, settings_.scale);
    host_.settings_add_slider(kPrefBgDim, "Затемнение фона (%)",
                              kMinBgDim, kMaxBgDim, 5, settings_.bgDim);
    host_.settings_add_color(kPrefAccent, "Акцентный цвет", ParseHexRgb(settings_.accent));

    scope_ += host_.settings_on_event([this](std::string_view cid, double val) {
        OnSettingNumber(cid, val);
    });
    scope_ += host_.settings_on_str(kPrefAccent, [this](std::string_view val) {
        OnSettingString(kPrefAccent, val);
    });
}

void WheelPlugin::RegisterHotkeyLocked()
{
    hotkeySub_.reset();
    if (!host_.valid() || settings_.hotkey == 0u) return;

    const uint32_t flags = (settings_.mode == 0) ? WS_HOTKEY_OPT_ON_RELEASE : WS_HOTKEY_OPT_NONE;
    hotkeySub_ = host_.hotkey_register_ex(
        settings_.hotkey, settings_.hotkeyMods, flags,
        [this](uint32_t key, uint32_t mods, uint32_t ev) {
            return OnHotkeyEvent(key, mods, ev);
        });
}

void WheelPlugin::EnsureMounted()
{
    if (!host_.valid()) return;

    bool registered = false;
    bool alreadyShown = false;
    bool needJs = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = pageRegistered_;
        alreadyShown = pageShown_;
        needJs = !jsInjected_;
    }
    if (!registered) return;

    if (!alreadyShown) {
        if (host_.ui_page_show(kPageId) == WS_OK) {
            std::lock_guard<std::mutex> lk(mu_);
            pageShown_ = true;
        }
    }
    bool injectedNow = false;
    if (needJs) {
        if (host_.ui_page_eval(kPageId, ws_assets::ui_wheel_js) == WS_OK) {
            std::lock_guard<std::mutex> lk(mu_);
            jsInjected_ = true;
            injectedNow = true;
        }
    }
    if (injectedNow) {
        PushPrefsToUi();
    }
}

void WheelPlugin::PushPrefsToUi()
{
    if (!host_.valid()) return;
    bool ready = false;
    bool compact = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        ready = pageRegistered_ && jsInjected_;
        compact = settings_.enabled && settings_.compactHud;
    }
    if (!ready) return;
    nlohmann::json payload;
    payload["compactHud"] = compact;
    host_.ui_page_post_message(kPageId, "prefs", payload.dump());
}

void WheelPlugin::PushStateToUiLocked(const WsWeaponState& st)
{
    if (!host_.valid() || !pageRegistered_) return;
    const std::string payload = BuildWheelStateJson(st, settings_);
    host_.ui_page_post_message(kPageId, "state", payload);
}

void WheelPlugin::ScheduleRefreshTick(std::shared_ptr<std::atomic<bool>> generationAlive)
{
    if (!host_.valid() || !generationAlive || !generationAlive->load(std::memory_order_acquire)) return;
    ws::Host h = host_;
    h.task_post_delayed(kRefreshIntervalMs, [this, h, generationAlive]() {
        if (!generationAlive->load(std::memory_order_acquire)) return;
        h.task_post_main([this, generationAlive]() {
            OnRefreshTickOnMain(generationAlive);
        });
    });
}

void WheelPlugin::OnRefreshTickOnMain(std::shared_ptr<std::atomic<bool>> generationAlive)
{
    if (!generationAlive || !generationAlive->load(std::memory_order_acquire)) return;
    if (!host_.valid()) return;

    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!wheelOpen_ || refreshAlive_.get() != generationAlive.get()) return;
    }

    const auto stOpt = host_.weapon_get_state();
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!wheelOpen_ || refreshAlive_.get() != generationAlive.get()) return;
        if (stOpt.has_value()) {
            PushStateToUiLocked(*stOpt);
        }
    }
    ScheduleRefreshTick(generationAlive);
}

void WheelPlugin::OpenWheel(bool fromScroll)
{
    if (!host_.valid()) return;

    bool needRefresh = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!pageRegistered_ || !settings_.enabled) return;
        if (fromScroll) {
            if (!settings_.openOnScroll) return;
            if (std::chrono::steady_clock::now() < ignoreScrollUntil_) return;
            if (wheelOpen_) needRefresh = true;
        } else if (wheelOpen_ && !openedByScroll_) {
            return;
        }
    }
    if (needRefresh) {
        RefreshFromScroll();
        return;
    }

    const auto stOpt = host_.weapon_get_state();
    if (!stOpt.has_value() || stOpt->valid == 0u || stOpt->switch_blocked != 0u) {
        return;
    }
    // Не открываем поверх модальных окон игры.
    if (host_.window_is_open("Chat") ||
        host_.window_is_open("Inventory") ||
        host_.window_is_open("MainMenu") ||
        host_.window_is_open("Dialog") ||
        host_.window_is_open("InputDialog") ||
        host_.window_is_open("TradeItems")) {
        return;
    }

    EnsureMounted();

    std::shared_ptr<std::atomic<bool>> alive;
    int autoCloseMs = 0;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!pageRegistered_ || !settings_.enabled) return;
        if (refreshAlive_) {
            refreshAlive_->store(false, std::memory_order_release);
        }
        wheelOpen_ = true;
        openedByScroll_ = fromScroll;
        lastActiveSlot_ = static_cast<int>(stOpt->active_slot);
        hoveredSlot_ = static_cast<int>(stOpt->active_slot);
        autoCloseMs = fromScroll ? (ClampScrollAutoCloseSec(settings_.scrollAutoCloseSec) * 1000) : 0;
        refreshAlive_ = std::make_shared<std::atomic<bool>>(true);
        alive = refreshAlive_;
        PushStateToUiLocked(*stOpt);
    }

    nlohmann::json openPayload;
    openPayload["fromScroll"] = fromScroll;
    openPayload["autoCloseMs"] = autoCloseMs;

    const uint32_t opts = fromScroll
                              ? WS_PAGE_OPT_NONE
                              : (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_NO_INPUT_FOCUS | WS_PAGE_OPT_ESC_CLOSE);
    host_.ui_page_set_options(kPageId, opts);
    host_.ui_page_post_message(kPageId, "open", openPayload.dump());
    ScheduleRefreshTick(alive);
}

void WheelPlugin::RefreshFromScroll()
{
    if (!host_.valid()) return;

    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!wheelOpen_) return;
        if (!settings_.enabled || !settings_.openOnScroll) return;
        if (std::chrono::steady_clock::now() < ignoreScrollUntil_) return;
    }

    const auto stOpt = host_.weapon_get_state();
    if (!stOpt.has_value() || stOpt->valid == 0u) return;

    int autoCloseMs = 0;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!wheelOpen_) return;
        lastActiveSlot_ = static_cast<int>(stOpt->active_slot);
        hoveredSlot_ = static_cast<int>(stOpt->active_slot);
        autoCloseMs = ClampScrollAutoCloseSec(settings_.scrollAutoCloseSec) * 1000;
        PushStateToUiLocked(*stOpt);
    }
    nlohmann::json tickPayload;
    tickPayload["autoCloseMs"] = autoCloseMs;
    host_.ui_page_post_message(kPageId, "scroll_tick", tickPayload.dump());
}

void WheelPlugin::CloseWheel(bool applySelection)
{
    if (!host_.valid()) return;

    int chosenSlot = -1;
    int prevActive = -1;
    bool wasOpen = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        wasOpen = wheelOpen_;
        wheelOpen_ = false;
        openedByScroll_ = false;
        chosenSlot = hoveredSlot_;
        prevActive = lastActiveSlot_;
        hoveredSlot_ = -1;
        lastActiveSlot_ = -1;
        if (refreshAlive_) {
            refreshAlive_->store(false, std::memory_order_release);
            refreshAlive_.reset();
        }
    }
    if (!wasOpen) return;

    host_.ui_page_post_message(kPageId, "close", "{}");
    host_.ui_page_set_options(kPageId, WS_PAGE_OPT_NONE);

    if (applySelection &&
        chosenSlot >= 0 &&
        chosenSlot < static_cast<int>(WS_WEAPON_SLOT_COUNT) &&
        chosenSlot != prevActive) {
        {
            std::lock_guard<std::mutex> lk(mu_);
            ignoreScrollUntil_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
        }
        host_.weapon_select_slot(static_cast<uint32_t>(chosenSlot));
    }
}

bool WheelPlugin::OnHotkeyEvent(uint32_t keyCode, uint32_t mods, uint32_t eventKind)
{
    bool enabled = false;
    int mode = 0;
    bool isOpen = false;
    bool wasScrollHud = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (keyCode != settings_.hotkey || mods != settings_.hotkeyMods) return true;
        enabled = settings_.enabled;
        mode = settings_.mode;
        isOpen = wheelOpen_;
        wasScrollHud = openedByScroll_;
    }

    if (!enabled) {
        if (isOpen) CloseWheel(false);
        return true;
    }

    if (isOpen && wasScrollHud && eventKind == WS_HOTKEY_EV_DOWN) {
        OpenWheel(false);
        return true;
    }

    if (mode == 0) {
        // Режим удержания: down открывает колесо, up выбирает наведённый слот и закрывает.
        if (eventKind == WS_HOTKEY_EV_DOWN) {
            if (!isOpen) OpenWheel();
        } else if (eventKind == WS_HOTKEY_EV_UP) {
            if (isOpen) CloseWheel(true);
        }
    } else {
        // Режим переключения: повторное нажатие клавиши закрывает без смены слота (выбор по ЛКМ).
        if (eventKind == WS_HOTKEY_EV_DOWN) {
            if (isOpen) CloseWheel(false);
            else OpenWheel();
        }
    }
    return true;
}

void WheelPlugin::OnPageMessage(std::string_view event, std::string_view payload)
{
    if (event == "hover") {
        const int slot = ParseSlotPayload(payload);
        std::lock_guard<std::mutex> lk(mu_);
        if (wheelOpen_) {
            hoveredSlot_ = slot;
        }
    } else if (event == "select") {
        const int slot = ParseSlotPayload(payload);
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (!wheelOpen_) return;
            if (slot >= 0) hoveredSlot_ = slot;
        }
        CloseWheel(true);
    } else if (event == "cancel") {
        CloseWheel(false);
    } else if (event == "scroll_open") {
        OpenWheel(true);
    } else if (event == "scroll_refresh") {
        RefreshFromScroll();
    }
}

void WheelPlugin::OnLifecycleEvent(uint32_t event, std::string_view payload)
{
    if (event == WS_EV_UI_READY) {
        {
            std::lock_guard<std::mutex> lk(mu_);
            pageShown_ = false;
            jsInjected_ = false;
        }
        EnsureMounted();
        return;
    }

    if (event == WS_EV_SESSION_END) {
        CloseWheel(false);
        return;
    }

    if (event == WS_EV_PAGE_HIDDEN) {
        if (payload == kPageId) {
            {
                std::lock_guard<std::mutex> lk(mu_);
                pageShown_ = false;
                jsInjected_ = false;
                if (refreshAlive_) {
                    refreshAlive_->store(false, std::memory_order_release);
                    refreshAlive_.reset();
                }
                wheelOpen_ = false;
                hoveredSlot_ = -1;
            }
            host_.ui_page_set_options(kPageId, WS_PAGE_OPT_NONE);
            EnsureMounted();
        }
        return;
    }

    if (event == WS_EV_WINDOW_OPEN) {
        if (payload == "Chat" ||
            payload == "Inventory" ||
            payload == "MainMenu" ||
            payload == "Dialog" ||
            payload == "InputDialog" ||
            payload == "TradeItems") {
            CloseWheel(false);
        }
    }
}

void WheelPlugin::OnSettingNumber(std::string_view controlId, double value)
{
    if (!host_.valid()) return;

    if (controlId == kPrefEnabled) {
        const bool en = (value != 0.0);
        host_.prefs_set_bool(kPrefEnabled, en);
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.enabled = en;
        }
        PushPrefsToUi();
        if (!en) CloseWheel(false);
        return;
    }

    if (controlId == kPrefCompactHud) {
        const bool compact = (value != 0.0);
        host_.prefs_set_bool(kPrefCompactHud, compact);
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.compactHud = compact;
        }
        PushPrefsToUi();
        return;
    }

    if (controlId == kPrefOpenOnScroll) {
        const bool scOpen = (value != 0.0);
        host_.prefs_set_bool(kPrefOpenOnScroll, scOpen);
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.openOnScroll = scOpen;
        }
        return;
    }

    if (controlId == kPrefScrollAutoClose) {
        const int sec = ClampScrollAutoCloseSec(value);
        host_.prefs_set_int(kPrefScrollAutoClose, sec);
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.scrollAutoCloseSec = sec;
        }
        return;
    }

    if (controlId == kPrefHotkey) {
        const uint32_t packed = (value >= 0.0) ? static_cast<uint32_t>(value) : 0u;
        const uint32_t vk = WS_KEYBIND_VK(packed);
        const uint32_t mods = WS_KEYBIND_MODS(packed);
        host_.prefs_set_int(kPrefHotkey, static_cast<int>(packed));
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.hotkey = vk;
            settings_.hotkeyMods = mods;
            RegisterHotkeyLocked();
        }
        return;
    }

    if (controlId == kPrefAccent) {
        if (value >= 0.0) {
            OnSettingString(kPrefAccent, FormatHexRgb(static_cast<uint32_t>(value)));
        }
        return;
    }

    if (controlId == kPrefMode) {
        const int m = NormalizeMode(value);
        host_.prefs_set_int(kPrefMode, m);
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.mode = m;
            RegisterHotkeyLocked();
        }
        return;
    }

    if (controlId == kPrefLayout) {
        const int lay = NormalizeLayout(value);
        host_.prefs_set_int(kPrefLayout, lay);
        bool openNow = false;
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.layout = lay;
            openNow = wheelOpen_;
        }
        if (openNow) {
            const auto stOpt = host_.weapon_get_state();
            if (stOpt.has_value()) {
                std::lock_guard<std::mutex> lk(mu_);
                PushStateToUiLocked(*stOpt);
            }
        }
        return;
    }

    if (controlId == kPrefScale) {
        const int sc = ClampScale(value);
        host_.prefs_set_int(kPrefScale, sc);
        bool openNow = false;
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.scale = sc;
            openNow = wheelOpen_;
        }
        if (openNow) {
            const auto stOpt = host_.weapon_get_state();
            if (stOpt.has_value()) {
                std::lock_guard<std::mutex> lk(mu_);
                PushStateToUiLocked(*stOpt);
            }
        }
        return;
    }

    if (controlId == kPrefBgDim) {
        const int bd = ClampBgDim(value);
        host_.prefs_set_int(kPrefBgDim, bd);
        bool openNow = false;
        {
            std::lock_guard<std::mutex> lk(mu_);
            settings_.bgDim = bd;
            openNow = wheelOpen_;
        }
        if (openNow) {
            const auto stOpt = host_.weapon_get_state();
            if (stOpt.has_value()) {
                std::lock_guard<std::mutex> lk(mu_);
                PushStateToUiLocked(*stOpt);
            }
        }
    }
}

void WheelPlugin::OnSettingString(std::string_view controlId, std::string_view value)
{
    if (!host_.valid() || controlId != kPrefAccent) return;
    const std::string clean = SanitizeAccent(value);
    host_.prefs_set_str(kPrefAccent, clean);

    bool openNow = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.accent = clean;
        openNow = wheelOpen_;
    }
    if (openNow) {
        const auto stOpt = host_.weapon_get_state();
        if (stOpt.has_value()) {
            std::lock_guard<std::mutex> lk(mu_);
            PushStateToUiLocked(*stOpt);
        }
    }
}

uint32_t WheelPlugin::Init(ws::Host host)
{
    Shutdown();

    if (!host.check_abi()) {
        return WS_ERR_UNSUPPORTED;
    }

    WheelSettings cfg{};
    cfg.enabled = host.prefs_get_bool(kPrefEnabled, true);
    cfg.openOnScroll = host.prefs_get_bool(kPrefOpenOnScroll, kDefaultOpenOnScroll);
    cfg.compactHud = host.prefs_get_bool(kPrefCompactHud, kDefaultCompactHud);
    double num = 0.0;
    if (host.prefs_get_num(kPrefScrollAutoClose, num) == WS_OK) {
        cfg.scrollAutoCloseSec = ClampScrollAutoCloseSec(num);
    }
    if (host.prefs_get_num(kPrefHotkey, num) == WS_OK && num >= 0.0) {
        const uint32_t packed = static_cast<uint32_t>(num);
        cfg.hotkey = WS_KEYBIND_VK(packed);
        cfg.hotkeyMods = WS_KEYBIND_MODS(packed);
    }
    if (host.prefs_get_num(kPrefMode, num) == WS_OK) cfg.mode = NormalizeMode(num);
    if (host.prefs_get_num(kPrefLayout, num) == WS_OK) cfg.layout = NormalizeLayout(num);
    if (host.prefs_get_num(kPrefScale, num) == WS_OK) cfg.scale = ClampScale(num);
    if (host.prefs_get_num(kPrefBgDim, num) == WS_OK) cfg.bgDim = ClampBgDim(num);
    if (const auto acc = host.prefs_get_str(kPrefAccent); acc.has_value()) {
        cfg.accent = SanitizeAccent(*acc);
    }

    const uint32_t regRc = host.ui_page_register(kPageId, ComposePageHtml());
    if (regRc != WS_OK) {
        return regRc;
    }
    if (host.ui_page_set_options(kPageId, WS_PAGE_OPT_NONE) == WS_ERR_UNSUPPORTED) {
        host.ui_page_unregister(kPageId);
        return WS_ERR_UNSUPPORTED;
    }

    scope_.rearm();
    host_ = host;

    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_ = std::move(cfg);
        pageRegistered_ = true;
        pageShown_ = false;
        jsInjected_ = false;
        wheelOpen_ = false;
        openedByScroll_ = false;
        hoveredSlot_ = -1;
        lastActiveSlot_ = -1;
        refreshAlive_.reset();
        RegisterHotkeyLocked();
    }

    auto evHandler = [this](uint32_t ev, std::string_view pl) { OnLifecycleEvent(ev, pl); };
    ws::Subscription uiReadySub = host_.event_subscribe(WS_EV_UI_READY, evHandler);
    if (!uiReadySub) {
        const uint32_t err = uiReadySub.error();
        Shutdown();
        return err;
    }
    scope_ += std::move(uiReadySub);
    scope_ += host_.event_subscribe(WS_EV_SESSION_END, evHandler);
    scope_ += host_.event_subscribe(WS_EV_WINDOW_OPEN, evHandler);
    scope_ += host_.event_subscribe(WS_EV_PAGE_HIDDEN, evHandler);

    scope_ += host_.ui_page_subscribe(
        kPageId, {}, [this](std::string_view /*pid*/, std::string_view ev, std::string_view payload) {
            OnPageMessage(ev, payload);
        });

    RegisterSettings();
    EnsureMounted();

    host_.log_info("sokolovds.weapon-wheel initialized");
    return WS_OK;
}

void WheelPlugin::Shutdown()
{
    hotkeySub_.reset();
    scope_.reset();

    bool registered = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (refreshAlive_) {
            refreshAlive_->store(false, std::memory_order_release);
            refreshAlive_.reset();
        }
        registered = pageRegistered_;
        pageRegistered_ = false;
        pageShown_ = false;
        jsInjected_ = false;
        wheelOpen_ = false;
        hoveredSlot_ = -1;
    }

    if (host_.valid()) {
        if (registered) {
            host_.ui_page_eval(kPageId, "if(window.__wsWheelCleanup)window.__wsWheelCleanup();");
            host_.ui_page_set_options(kPageId, WS_PAGE_OPT_NONE);
            host_.ui_page_hide(kPageId);
            host_.ui_page_unregister(kPageId);
        }
        host_ = ws::Host{};
    }
}

} // namespace wswheel
