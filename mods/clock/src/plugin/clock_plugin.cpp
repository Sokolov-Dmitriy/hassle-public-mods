#include "plugin/clock_plugin.hpp"

#include <cmath>
#include <string>

namespace wsclock {

bool ClockPlugin::RegisteredSettings(ClockSettings& out) const
{
    std::lock_guard<std::mutex> lk(mu_);
    if (!host_.valid() || !pageRegistered_) return false;
    out = settings_;
    return true;
}

void ClockPlugin::MountAndInitClock() const
{
    ClockSettings st;
    if (!RegisteredSettings(st)) return;

    host_.ui_page_show(kPageId);
    host_.ui_page_eval(kPageId, ClockInitScript(st.enabled, st.size, st.style, st.pos, st.hideWithHud));
}

void ClockPlugin::ApplyClockHud() const
{
    ClockSettings st;
    if (!RegisteredSettings(st)) return;

    host_.ui_page_eval(kPageId, ClockSetScript(st.enabled, st.size, st.style, st.pos, st.hideWithHud));
}

void ClockPlugin::SetEnabled(bool enabled)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.enabled = enabled;
    }
    if (host_.valid()) {
        host_.prefs_set_bool(kPrefEnabled, enabled);
    }
    ApplyClockHud();
}

void ClockPlugin::SetSize(double rawSize)
{
    const int clamped = ClampSize(rawSize);
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.size = clamped;
    }
    if (host_.valid()) {
        host_.prefs_set_int(kPrefSize, clamped);
    }
    ApplyClockHud();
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
}

void ClockPlugin::SetHideWithHud(bool hideWithHud)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_.hideWithHud = hideWithHud;
    }
    if (host_.valid()) {
        host_.prefs_set_bool(kPrefHideWithHud, hideWithHud);
    }
    ApplyClockHud();
}

void ClockPlugin::OnSettingsEvent(std::string_view controlId, double value)
{
    if (!host_.valid()) return;

    if (controlId == kPrefEnabled) {
        SetEnabled(value != 0.0);
    } else if (controlId == kPrefSize) {
        SetSize(value);
    } else if (controlId == kPrefHideWithHud) {
        SetHideWithHud(value != 0.0);
    } else if (controlId == kPrefStyle) {
        SetStyle(StyleFromInt(static_cast<int>(std::lround(value))));
    } else if (controlId == kPrefPos) {
        SetPos(PosFromInt(static_cast<int>(std::lround(value))));
    }
}

void ClockPlugin::OnLifecycleEvent(uint32_t event, std::string_view payload)
{
    if (!host_.valid()) return;

    if (event == WS_EV_UI_READY) {
        MountAndInitClock();
    } else if (event == WS_EV_WINDOW_OPEN && payload == "Hud") {
        MountAndInitClock();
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

    {
        std::lock_guard<std::mutex> lk(mu_);
        settings_ = initial;
        pageRegistered_ = true;
    }

    host_.settings_add_toggle(kPrefEnabled, "Часы на экране", initial.enabled);
    host_.settings_add_slider(kPrefSize, "Размер шрифта (px)",
                              kMinFontSize, kMaxFontSize, 1, initial.size);
    host_.settings_add_toggle(kPrefHideWithHud, "Скрывать часы вместе с HUD", initial.hideWithHud);
    host_.settings_add_select(kPrefStyle, "Стиль", StyleOptions(), static_cast<int>(initial.style));
    host_.settings_add_select(kPrefPos, "Расположение", PosOptions(), static_cast<int>(initial.pos));
    scope_ += host_.settings_on_event([this](std::string_view cid, double val) {
        OnSettingsEvent(cid, val);
    });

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

    host_.log_info("sokolovds.clock initialized");
    return WS_OK;
}

void ClockPlugin::Shutdown()
{
    scope_.reset();

    bool hadPage = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hadPage = pageRegistered_;
        pageRegistered_ = false;
    }

    if (host_.valid()) {
        if (hadPage) {
            host_.ui_page_eval(kPageId, ClockResetLiftScript());
            host_.ui_page_hide(kPageId);
            host_.ui_page_unregister(kPageId);
        }
        host_ = ws::Host{};
    }
}

} // namespace wsclock
