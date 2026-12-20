#include "plugin/cluster_plugin.hpp"

#include <cmath>
#include <string>

namespace bmwcsl {

void ClusterPlugin::LoadSettingsLocked()
{
    settings_.enabled = host_.prefs_get_bool(kPrefEnabled, true);
    settings_.themeMode = ThemeModeFromId(host_.prefs_get_str_or(kPrefThemeMode, ""));
    double num = 0.0;
    if (host_.prefs_get_num(kPrefScale, num) == WS_OK) {
        settings_.scalePct = ClampScalePct(num);
    }
    if (host_.prefs_get_num(kPrefBottom, num) == WS_OK) {
        settings_.bottomPx = ClampBottomPx(num);
    }
    if (host_.prefs_get_num(kPrefOpacity, num) == WS_OK) {
        settings_.opacityPct = ClampOpacityPct(num);
    }
    if (host_.prefs_get_num(kPrefMapOpacity, num) == WS_OK) {
        settings_.mapOpacityPct = ClampMapOpacityPct(num);
    }
    settings_.bgStyle = BgStyleFromId(host_.prefs_get_str_or(kPrefBgStyle, ""));
    settings_.dynamicFade = host_.prefs_get_bool(kPrefDynamicFade, false);
    settings_.align = AlignFromId(host_.prefs_get_str_or(kPrefAlign, ""));
}

void ClusterPlugin::SyncUi(bool forceEval)
{
    bool registered = false;
    bool shouldShow = false;
    bool needShow = false;
    bool needHide = false;
    bool needEval = false;
    bool restoreSpeedoNow = true;
    uint64_t hideGen = 0;
    std::string payload;
    std::string themeLogMsg;

    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = pageRegistered_;
        if (!registered) return;

        restoreSpeedoNow = !settings_.enabled;
        shouldShow = ShouldDisplayCluster(settings_, lastVeh_);
        if (shouldShow) {
            ++hideGen_;
            pageShown_ = true;
            if (!pageHostShown_ || forceEval) {
                needShow = true;
                pageHostShown_ = true;
                needEval = true;
            }
            const ClusterTheme effTheme = ResolveEffectiveTheme(settings_.themeMode, lastVeh_.modelId);
            std::string key = std::string(ThemeToId(effTheme)) + ":" + ThemeModeToId(settings_.themeMode) + ":" + std::to_string(lastVeh_.modelId);
            if (key != lastLoggedThemeKey_) {
                lastLoggedThemeKey_ = key;
                themeLogMsg = "cluster theme -> " + std::string(ThemeToId(effTheme)) +
                              " (mode=" + ThemeModeToId(settings_.themeMode) +
                              ", model_id=" + std::to_string(lastVeh_.modelId) + ")";
            }
        } else {
            lastLoggedThemeKey_.clear();
            if (pageShown_ || (pageHostShown_ && restoreSpeedoNow)) {
                pageShown_ = false;
                hideGen = ++hideGen_;
                needHide = pageHostShown_;
            }
        }
        payload = BuildStateJson(settings_, lastVeh_, shouldShow);
    }

    if (!host_.valid()) return;
    if (!themeLogMsg.empty()) {
        host_.log_info(themeLogMsg);
    }

    if (needShow) {
        host_.ui_page_set_options(kPageId, WS_PAGE_OPT_NONE);
        if (host_.ui_page_show(kPageId) == WS_OK) {
            if (needEval) {
                host_.ui_page_eval(kPageId, ws_assets::ui_themes_js);
                host_.ui_page_eval(kPageId, ws_assets::ui_cluster_js);
            }
            host_.ui_page_post_message(kPageId, "veh", payload);
        } else {
            std::lock_guard<std::mutex> lk(mu_);
            pageShown_ = false;
            pageHostShown_ = false;
        }
        return;
    }

    if (shouldShow) {
        host_.ui_page_post_message(kPageId, "veh", payload);
        return;
    }

    if (needHide) {
        host_.ui_page_post_message(kPageId, "veh", payload);
        host_.ui_page_eval(kPageId, BuildClusterResetScript(restoreSpeedoNow));
        ScheduleDelayedPageHide(hideGen);
    }
}

void ClusterPlugin::ScheduleDelayedPageHide(uint64_t gen)
{
    constexpr uint32_t kDelayedHideMs = 200u;
    const uint32_t rc = scope_.task_post_delayed(host_, kDelayedHideMs, [this, gen]() {
        if (scope_.task_post_main(host_, [this, gen]() { OnDelayedPageHide(gen); }) != WS_OK) {
            OnDelayedPageHide(gen);
        }
    });
    if (rc != WS_OK) {
        OnDelayedPageHide(gen);
    }
}

void ClusterPlugin::OnDelayedPageHide(uint64_t gen)
{
    bool doHide = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (pageRegistered_ && !pageShown_ && pageHostShown_ && hideGen_ == gen) {
            pageHostShown_ = false;
            doHide = true;
        }
    }
    if (doHide && host_.valid()) {
        host_.ui_page_hide(kPageId);
    }
}

void ClusterPlugin::OnVehicleEvent(uint32_t /*reason*/, const WsVehicleState& st)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        lastVeh_ = FromSdkVehicleState(st);
    }
    SyncUi(false);
}

void ClusterPlugin::OnSettingsEvent(std::string_view controlId, double value)
{
    if (!host_.valid()) return;

    {
        std::lock_guard<std::mutex> lk(mu_);
        if (controlId == kPrefEnabled) {
            settings_.enabled = (value != 0.0);
            host_.prefs_set_bool(kPrefEnabled, settings_.enabled);
        } else if (controlId == kPrefThemeMode) {
            settings_.themeMode = ThemeModeFromInt(static_cast<int>(std::lround(value)));
            host_.prefs_set_str(kPrefThemeMode, ThemeModeToId(settings_.themeMode));
        } else if (controlId == kPrefScale) {
            settings_.scalePct = ClampScalePct(value);
            host_.prefs_set_int(kPrefScale, settings_.scalePct);
        } else if (controlId == kPrefBottom) {
            settings_.bottomPx = ClampBottomPx(value);
            host_.prefs_set_int(kPrefBottom, settings_.bottomPx);
        } else if (controlId == kPrefOpacity) {
            settings_.opacityPct = ClampOpacityPct(value);
            host_.prefs_set_int(kPrefOpacity, settings_.opacityPct);
        } else if (controlId == kPrefMapOpacity) {
            settings_.mapOpacityPct = ClampMapOpacityPct(value);
            host_.prefs_set_int(kPrefMapOpacity, settings_.mapOpacityPct);
        } else if (controlId == kPrefBgStyle) {
            settings_.bgStyle = BgStyleFromInt(static_cast<int>(std::lround(value)));
            host_.prefs_set_str(kPrefBgStyle, BgStyleToId(settings_.bgStyle));
        } else if (controlId == kPrefDynamicFade) {
            settings_.dynamicFade = (value != 0.0);
            host_.prefs_set_bool(kPrefDynamicFade, settings_.dynamicFade);
        } else if (controlId == kPrefAlign) {
            settings_.align = AlignFromInt(static_cast<int>(std::lround(value)));
            host_.prefs_set_str(kPrefAlign, AlignToId(settings_.align));
        }
    }

    SyncUi(false);
}

void ClusterPlugin::OnLifecycleEvent(uint32_t event, std::string_view payload)
{
    if (!host_.valid()) return;

    if (event == WS_EV_UI_READY || (event == WS_EV_WINDOW_OPEN && payload == "Hud")) {
        if (auto vs = host_.vehicle_get_state()) {
            std::lock_guard<std::mutex> lk(mu_);
            lastVeh_ = FromSdkVehicleState(*vs);
        }
        SyncUi(true);
    } else if (event == WS_EV_SESSION_END) {
        {
            std::lock_guard<std::mutex> lk(mu_);
            lastVeh_ = TelemetrySnapshot{};
        }
        SyncUi(false);
    }
}

uint32_t ClusterPlugin::Init(ws::Host host)
{
    Shutdown();

    if (!host.check_abi()) {
        return WS_ERR_UNSUPPORTED;
    }

    const uint32_t regRc = host.ui_page_register(kPageId, BuildClusterPageHtml());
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
        LoadSettingsLocked();
        pageRegistered_ = true;
        pageShown_ = false;
        pageHostShown_ = false;
        ++hideGen_;
        if (auto vs = host_.vehicle_get_state()) {
            lastVeh_ = FromSdkVehicleState(*vs);
        }
    }

    host_.settings_add_toggle(kPrefEnabled, "Приборная панель", settings_.enabled);
    host_.settings_add_select(kPrefThemeMode, "Тема приборки", ThemeModeOptions(), static_cast<int>(settings_.themeMode));
    host_.settings_add_slider(kPrefScale, "Масштаб приборки (%)", kMinScalePct, kMaxScalePct, 5, settings_.scalePct);
    host_.settings_add_slider(kPrefBottom, "Отступ снизу (px)", kMinBottomPx, kMaxBottomPx, 2, settings_.bottomPx);
    host_.settings_add_select(kPrefBgStyle, "Стиль", BgStyleOptions(), static_cast<int>(settings_.bgStyle));
    host_.settings_add_slider(kPrefOpacity, "Прозрачность фона (%)", kMinOpacityPct, kMaxOpacityPct, 5, settings_.opacityPct);
    host_.settings_add_slider(kPrefMapOpacity, "Прозрачность карты (%)", kMinMapOpacityPct, kMaxMapOpacityPct, 5, settings_.mapOpacityPct);
    host_.settings_add_toggle(kPrefDynamicFade, "Автопрозрачность на скорости", settings_.dynamicFade);
    host_.settings_add_select(kPrefAlign, "Расположение", AlignOptions(), static_cast<int>(settings_.align));

    scope_ += host_.settings_on_event([this](std::string_view cid, double val) {
        OnSettingsEvent(cid, val);
    });

    ws::Subscription vehSub = host_.vehicle_subscribe([this](uint32_t reason, const WsVehicleState& st) {
        OnVehicleEvent(reason, st);
    });
    if (!vehSub) {
        const uint32_t err = vehSub.error();
        Shutdown();
        return err;
    }
    scope_ += std::move(vehSub);

    auto evHandler = [this](uint32_t ev, std::string_view pl) { OnLifecycleEvent(ev, pl); };
    scope_ += host_.event_subscribe(WS_EV_UI_READY, evHandler);
    scope_ += host_.event_subscribe(WS_EV_WINDOW_OPEN, evHandler);
    scope_ += host_.event_subscribe(WS_EV_SESSION_END, evHandler);

    SyncUi(true);
    host_.log_info("sokolovds.speedometers initialized");
    return WS_OK;
}

void ClusterPlugin::Shutdown()
{
    scope_.reset();

    bool hadPage = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hadPage = pageRegistered_;
        pageRegistered_ = false;
        pageShown_ = false;
        pageHostShown_ = false;
        ++hideGen_;
        lastLoggedThemeKey_.clear();
    }

    if (host_.valid()) {
        if (hadPage) {
            host_.ui_page_eval(kPageId, BuildClusterResetScript());
            host_.ui_page_hide(kPageId);
            host_.ui_page_unregister(kPageId);
        }
        host_ = ws::Host{};
    }
}

} // namespace bmwcsl
