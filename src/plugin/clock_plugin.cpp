#include "plugin/clock_plugin.hpp"

#include <string>

namespace wsclock {

ClockSettings ClockPlugin::Snapshot() const
{
    std::lock_guard<std::mutex> lk(mu_);
    return settings_;
}

void ClockPlugin::MountAndInitClock() const
{
    bool registered = false;
    ClockSettings st;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = pageRegistered_;
        st = settings_;
    }
    if (!host_.valid() || !registered) return;

    host_.ui_page_show(kPageId);
    host_.ui_page_eval(kPageId, ClockInitScript(st.enabled, st.size, st.style, st.pos, st.hideWithHud));
}

void ClockPlugin::ApplyClockHud() const
{
    bool registered = false;
    ClockSettings st;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = pageRegistered_;
        st = settings_;
    }
    if (!host_.valid() || !registered) return;

    host_.ui_page_eval(kPageId, ClockSetScript(st.enabled, st.size, st.style, st.pos, st.hideWithHud));
}

void ClockPlugin::ApplySettingsModal() const
{
    bool registered = false;
    bool open = false;
    ClockSettings st;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = settingsPageRegistered_;
        open = settingsOpen_;
        st = settings_;
    }
    if (!host_.valid() || !registered || !open) return;

    host_.ui_page_eval(
        kSettingsPageId,
        SettingsStateScript(st.enabled, st.size, st.style, st.pos, st.hideWithHud));
}

void ClockPlugin::ShowSettingsModal()
{
    bool registered = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = settingsPageRegistered_;
    }
    if (!host_.valid() || !registered) return;
    if (host_.ui_page_show(kSettingsPageId) != WS_OK) return;

    {
        std::lock_guard<std::mutex> lk(mu_);
        settingsOpen_ = true;
    }
    ApplySettingsModal();
}

void ClockPlugin::HideSettingsModal()
{
    bool registered = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = settingsPageRegistered_;
        settingsOpen_ = false;
    }
    if (host_.valid() && registered) {
        host_.ui_page_hide(kSettingsPageId);
    }
}

void ClockPlugin::SetEnabled(bool enabled, bool syncSettings)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.enabled = enabled;
    }
    if (host_.valid()) {
        host_.prefs_set_bool(kPrefEnabled, enabled);
        if (syncSettings) {
            host_.settings_set(kPrefEnabled, enabled ? 1.0 : 0.0);
        }
    }
    ApplyClockHud();
    ApplySettingsModal();
}

void ClockPlugin::SetSize(double rawSize, bool syncSettings)
{
    const int clamped = ClampSize(rawSize);
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.size = clamped;
    }
    if (host_.valid()) {
        host_.prefs_set_int(kPrefSize, clamped);
        if (syncSettings) {
            host_.settings_set(kPrefSize, static_cast<double>(clamped));
        }
    }
    ApplyClockHud();
    ApplySettingsModal();
}

void ClockPlugin::SetStyle(ClockStyle style)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.style = style;
    }
    if (host_.valid()) {
        host_.prefs_set_str(kPrefStyle, StyleToId(style));
    }
    ApplyClockHud();
    ApplySettingsModal();
}

void ClockPlugin::SetPos(ClockPos pos)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.pos = pos;
    }
    if (host_.valid()) {
        host_.prefs_set_str(kPrefPos, PosToId(pos));
    }
    ApplyClockHud();
    ApplySettingsModal();
}

void ClockPlugin::SetHideWithHud(bool hideWithHud, bool syncSettings)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.hideWithHud = hideWithHud;
    }
    if (host_.valid()) {
        host_.prefs_set_bool(kPrefHideWithHud, hideWithHud);
        if (syncSettings) {
            host_.settings_set(kPrefHideWithHud, hideWithHud ? 1.0 : 0.0);
        }
    }
    ApplyClockHud();
    ApplySettingsModal();
}

void ClockPlugin::OnSettingsEvent(std::string_view controlId, double value)
{
    if (!host_.valid()) return;

    if (controlId == kPrefEnabled) {
        SetEnabled(value != 0.0, false);
    } else if (controlId == kPrefSize) {
        SetSize(value, false);
    } else if (controlId == kPrefHideWithHud) {
        SetHideWithHud(value != 0.0, false);
    } else if (controlId == kCtrlOpenSettings) {
        ShowSettingsModal();
    }
}

void ClockPlugin::OnPageEvent(std::string_view pageId, std::string_view event, std::string_view payload)
{
    if (!host_.valid() || pageId != kSettingsPageId) return;

    if (event == "close") {
        HideSettingsModal();
    } else if (event == "toggle") {
        SetEnabled(!Snapshot().enabled, true);
    } else if (event == "toggle_hud") {
        SetHideWithHud(!Snapshot().hideWithHud, true);
    } else if (event == "size_dec") {
        SetSize(static_cast<double>(Snapshot().size - 1), true);
    } else if (event == "size_inc") {
        SetSize(static_cast<double>(Snapshot().size + 1), true);
    } else if (event == "style" && !payload.empty()) {
        SetStyle(StyleFromId(payload));
    } else if (event == "pos" && !payload.empty()) {
        SetPos(PosFromId(payload));
    }
}

void ClockPlugin::OnCmdSettings()
{
    bool isOpen = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        isOpen = settingsOpen_;
    }
    if (isOpen) {
        HideSettingsModal();
    } else {
        ShowSettingsModal();
    }
}

void ClockPlugin::OnLifecycleEvent(uint32_t event, std::string_view payload)
{
    if (!host_.valid()) return;

    if (event == WS_EV_UI_READY) {
        MountAndInitClock();
        bool isOpen = false;
        {
            std::lock_guard<std::mutex> lk(mu_);
            isOpen = settingsOpen_;
        }
        if (isOpen) {
            ShowSettingsModal();
        }
    } else if (event == WS_EV_WINDOW_OPEN && payload == "Hud") {
        MountAndInitClock();
    } else if (event == WS_EV_PAGE_HIDDEN && payload == kSettingsPageId) {
        std::lock_guard<std::mutex> lk(mu_);
        settingsOpen_ = false;
    }
}

uint32_t ClockPlugin::Init(ws::Host host)
{
    Shutdown();

    if (!host.check_abi()) {
        return WS_ERR_UNSUPPORTED;
    }

    ClockSettings initial;
    initial.enabled = host.prefs_get_bool(kPrefEnabled, kDefaultEnabled);
    initial.hideWithHud = host.prefs_get_bool(kPrefHideWithHud, kDefaultHideWithHud);
    double sizeVal = 0.0;
    if (host.prefs_get_num(kPrefSize, sizeVal) == WS_OK) {
        initial.size = SizeFromPref(sizeVal);
    }
    initial.style = StyleFromId(host.prefs_get_str_or(kPrefStyle, ""));
    initial.pos = PosFromId(host.prefs_get_str_or(kPrefPos, ""));

    const uint32_t regRc = host.ui_page_register(kPageId, ClockPageHtml());
    if (regRc != WS_OK) {
        return regRc;
    }
    const uint32_t optsRc = host.ui_page_set_options(kPageId, WS_PAGE_OPT_NONE);
    if (optsRc == WS_ERR_UNSUPPORTED) {
        host.ui_page_unregister(kPageId);
        return WS_ERR_UNSUPPORTED;
    }

    scope_.rearm();
    host_ = host;

    bool settingsReg = false;
    if (host_.ui_page_register(kSettingsPageId, SettingsPageHtml()) == WS_OK) {
        settingsReg = true;
        host_.ui_page_set_options(kSettingsPageId, WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
        scope_ += host_.ui_page_on_event(
            [this](std::string_view pid, std::string_view ev, std::string_view pl) {
                OnPageEvent(pid, ev, pl);
            });
    }

    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_ = initial;
        pageRegistered_ = true;
        settingsPageRegistered_ = settingsReg;
        settingsOpen_ = false;
    }

    host_.settings_add_toggle(kPrefEnabled, "Часы на экране", initial.enabled);
    host_.settings_add_slider(kPrefSize, "Размер шрифта (px)",
                              kMinFontSize, kMaxFontSize, 1, initial.size);
    host_.settings_add_toggle(kPrefHideWithHud, "Скрывать часы вместе с HUD", initial.hideWithHud);
    if (settingsReg) {
        host_.settings_add_button(kCtrlOpenSettings, "Стиль и расположение");
    }
    scope_ += host_.settings_on_event([this](std::string_view cid, double val) {
        OnSettingsEvent(cid, val);
    });
    if (settingsReg) {
        scope_ += host_.command_register("settings", [this](std::string_view) { OnCmdSettings(); });
    }

    MountAndInitClock();

    auto evHandler = [this](uint32_t ev, std::string_view pl) { OnLifecycleEvent(ev, pl); };
    ws::Subscription uiReadySub = host_.event_subscribe(WS_EV_UI_READY, evHandler);
    if (!uiReadySub) {
        const uint32_t err = uiReadySub.error();
        Shutdown();
        return err;
    }
    scope_ += std::move(uiReadySub);
    scope_ += host_.event_subscribe(WS_EV_WINDOW_OPEN, evHandler);
    scope_ += host_.event_subscribe(WS_EV_PAGE_HIDDEN, evHandler);

    host_.log_info("sokolovds.clock initialized");
    return WS_OK;
}

void ClockPlugin::Shutdown()
{
    scope_.reset();

    bool hadPage = false;
    bool hadSettings = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hadPage = pageRegistered_;
        hadSettings = settingsPageRegistered_;
        pageRegistered_ = false;
        settingsPageRegistered_ = false;
        settingsOpen_ = false;
    }

    if (host_.valid()) {
        if (hadSettings) {
            host_.ui_page_hide(kSettingsPageId);
            host_.ui_page_unregister(kSettingsPageId);
        }
        if (hadPage) {
            host_.ui_page_eval(kPageId, ClockResetLiftScript());
            host_.ui_page_hide(kPageId);
            host_.ui_page_unregister(kPageId);
        }
        host_ = ws::Host{};
    }
}

} // namespace wsclock
