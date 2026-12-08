#include "plugin/minigames_plugin.hpp"

#include <string>

namespace wsminigames {

void MinigamesPlugin::SetOverlayInteractive(bool interactive)
{
    if (!host_.valid()) return;

    bool registered = false;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = pageRegistered_;
        if (interactive_ != interactive) {
            interactive_ = interactive;
            changed = true;
        }
    }
    if (!registered || !changed) return;

    const uint32_t opts = interactive ? (WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE)
                                      : WS_PAGE_OPT_NONE;
    host_.ui_page_set_options(kPageId, opts);
}

void MinigamesPlugin::MountAndInitOverlay()
{
    if (!host_.valid()) return;

    bool registered = false;
    bool dismissed = false;
    bool interactive = false;
    bool enabled = kDefaultEnabled;
    int threshold = kDefaultThreshold;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = pageRegistered_;
        dismissed = state_.dismissed;
        interactive = state_.active;
        enabled = enabled_;
        threshold = threshold_;
    }
    if (!registered) return;

    SetOverlayInteractive(interactive);
    if (host_.ui_page_show(kPageId) == WS_OK) {
        std::lock_guard<std::mutex> lk(mu_);
        pageShown_ = true;
    }
    host_.ui_page_eval(kPageId, DinoInitScript(enabled, threshold, dismissed));
}

void MinigamesPlugin::EnsureMountedAndEval(std::string_view script)
{
    if (!host_.valid()) return;

    bool registered = false;
    bool needMount = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = pageRegistered_;
        needMount = !pageShown_;
    }
    if (!registered) return;

    if (needMount) {
        MountAndInitOverlay();
    }
    host_.ui_page_eval(kPageId, script);
}

void MinigamesPlugin::HandleLeaveQueue()
{
    QueueDinoState::Action act;
    {
        std::lock_guard<std::mutex> lk(mu_);
        act = state_.OnLeaveQueue();
    }
    EnsureMountedAndEval(DinoHideScript());
    if (act == QueueDinoState::Action::Hide) {
        SetOverlayInteractive(false);
    }
}

void MinigamesPlugin::SetEnabledPref(bool enabled)
{
    if (!host_.valid()) return;
    host_.prefs_set_bool(kPrefEnabled, enabled);

    QueueDinoState::Action act;
    int thr = kDefaultThreshold;
    int lastPlace = 0;
    {
        std::lock_guard<std::mutex> lk(mu_);
        enabled_ = enabled;
        thr = threshold_;
        act = state_.OnSettingsChanged(enabled_, thr);
        lastPlace = state_.lastPlace;
    }

    EnsureMountedAndEval(DinoSetCfgScript(enabled, thr));
    if (act == QueueDinoState::Action::Show && lastPlace > 0) {
        SetOverlayInteractive(true);
        EnsureMountedAndEval(DinoSetQueueScript(lastPlace));
    } else if (act == QueueDinoState::Action::Hide) {
        EnsureMountedAndEval(DinoHideScript());
        SetOverlayInteractive(false);
    }
}

void MinigamesPlugin::SetThresholdPref(double rawVal)
{
    if (!host_.valid()) return;
    const int thr = ClampThreshold(rawVal);
    host_.prefs_set_int(kPrefThreshold, thr);

    bool enabled = kDefaultEnabled;
    QueueDinoState::Action act;
    int lastPlace = 0;
    {
        std::lock_guard<std::mutex> lk(mu_);
        threshold_ = thr;
        enabled = enabled_;
        act = state_.OnSettingsChanged(enabled, thr);
        lastPlace = state_.lastPlace;
    }

    EnsureMountedAndEval(DinoSetCfgScript(enabled, thr));
    if (act == QueueDinoState::Action::Show && lastPlace > 0) {
        SetOverlayInteractive(true);
        EnsureMountedAndEval(DinoSetQueueScript(lastPlace));
    }
}

void MinigamesPlugin::TogglePreview()
{
    if (!host_.valid()) return;

    QueueDinoState::Action act;
    bool previewOn = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        act = state_.TogglePreview(enabled_, threshold_);
        previewOn = state_.preview;
    }

    if (act == QueueDinoState::Action::Show) {
        SetOverlayInteractive(true);
    }
    EnsureMountedAndEval(DinoPreviewScript(previewOn));
    if (act == QueueDinoState::Action::Hide) {
        SetOverlayInteractive(false);
    }
}

void MinigamesPlugin::OnSettingsEvent(std::string_view controlId, double value)
{
    if (!host_.valid()) return;

    if (controlId == kPrefEnabled) {
        SetEnabledPref(value != 0.0);
    } else if (controlId == kPrefThreshold) {
        SetThresholdPref(value);
    } else if (controlId == kCtrlPreview) {
        TogglePreview();
    }
}

void MinigamesPlugin::OnChatLine(std::string_view line)
{
    if (!host_.valid()) return;

    const int place = ParseQueuePlace(line);
    if (place <= 0) return;

    QueueDinoState::Action act;
    {
        std::lock_guard<std::mutex> lk(mu_);
        act = state_.OnQueuePlace(place, enabled_, threshold_);
    }

    if (act == QueueDinoState::Action::Show) {
        SetOverlayInteractive(true);
        EnsureMountedAndEval(DinoSetQueueScript(place));
    } else if (act == QueueDinoState::Action::Update) {
        EnsureMountedAndEval(DinoSetQueueScript(place));
    } else if (act == QueueDinoState::Action::Hide) {
        EnsureMountedAndEval(DinoHideScript());
        SetOverlayInteractive(false);
    }
}

void MinigamesPlugin::OnPageEvent(std::string_view pageId, std::string_view event)
{
    if (!host_.valid() || pageId != kPageId) return;

    if (event == "dino_open") {
        {
            std::lock_guard<std::mutex> lk(mu_);
            state_.active = true;
        }
        SetOverlayInteractive(true);
    } else if (event == "dino_close") {
        {
            std::lock_guard<std::mutex> lk(mu_);
            state_.active = false;
        }
        SetOverlayInteractive(false);
    }
}

void MinigamesPlugin::OnLifecycleEvent(uint32_t event, std::string_view payload)
{
    if (!host_.valid()) return;

    if (event == WS_EV_UI_READY) {
        MountAndInitOverlay();
        return;
    }

    if (event == WS_EV_PAGE_HIDDEN) {
        if (payload == kPageId) {
            {
                std::lock_guard<std::mutex> lk(mu_);
                pageShown_ = false;
                interactive_ = false;
                state_.OnDismissed();
            }
            host_.ui_page_set_options(kPageId, WS_PAGE_OPT_NONE);
            MountAndInitOverlay();
        }
        return;
    }

    if (event == WS_EV_SESSION_START) {
        HandleLeaveQueue();
        return;
    }

    if (event == WS_EV_WINDOW_OPEN) {
        if (payload == "Hud" || payload == "Connect") {
            MountAndInitOverlay();
        } else if (payload == "Authorization" || payload == "Loading") {
            HandleLeaveQueue();
        }
    }
}

uint32_t MinigamesPlugin::Init(ws::Host host)
{
    Shutdown();

    if (!host.check_abi()) {
        return WS_ERR_UNSUPPORTED;
    }

    const bool enabled = host.prefs_get_bool(kPrefEnabled, kDefaultEnabled);
    int threshold = kDefaultThreshold;
    double val = 0.0;
    if (host.prefs_get_num(kPrefThreshold, val) == WS_OK) {
        threshold = ThresholdFromPref(val);
    }

    const uint32_t regRc = host.ui_page_register(kPageId, DinoPageHtml());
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
        state_ = QueueDinoState{};
        enabled_ = enabled;
        threshold_ = threshold;
        pageRegistered_ = true;
        pageShown_ = false;
        interactive_ = false;
    }

    ws::Subscription chatSub = host_.chat_subscribe([this](std::string_view line) { OnChatLine(line); });
    if (!chatSub) {
        const uint32_t err = chatSub.error();
        Shutdown();
        return err;
    }
    scope_ += std::move(chatSub);

    auto evHandler = [this](uint32_t ev, std::string_view pl) { OnLifecycleEvent(ev, pl); };
    ws::Subscription uiReadySub = host_.event_subscribe(WS_EV_UI_READY, evHandler);
    if (!uiReadySub) {
        const uint32_t err = uiReadySub.error();
        Shutdown();
        return err;
    }
    scope_ += std::move(uiReadySub);
    scope_ += host_.event_subscribe(WS_EV_WINDOW_OPEN, evHandler);
    scope_ += host_.event_subscribe(WS_EV_SESSION_START, evHandler);
    scope_ += host_.event_subscribe(WS_EV_PAGE_HIDDEN, evHandler);

    scope_ += host_.ui_page_on_event(
        [this](std::string_view pid, std::string_view ev, std::string_view) {
            OnPageEvent(pid, ev);
        });

    host_.settings_add_toggle(kPrefEnabled, "Google Динозаврик в очереди", enabled);
    host_.settings_add_slider(kPrefThreshold, "Показывать при очереди больше",
                              kMinThreshold, kMaxThreshold, 1, threshold);
    host_.settings_add_button(kCtrlPreview, "Проверить динозаврика сейчас");
    scope_ += host_.settings_on_event([this](std::string_view cid, double v) {
        OnSettingsEvent(cid, v);
    });
    scope_ += host_.command_register("dino", [this](std::string_view) { TogglePreview(); });

    MountAndInitOverlay();

    host_.log_info("sokolovds.minigames initialized");
    return WS_OK;
}

void MinigamesPlugin::Shutdown()
{
    scope_.reset();

    bool registered = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        registered = pageRegistered_;
        pageRegistered_ = false;
        pageShown_ = false;
        interactive_ = false;
    }

    if (host_.valid()) {
        if (registered) {
            host_.ui_page_eval(kPageId, DinoCleanupScript());
            host_.ui_page_hide(kPageId);
            host_.ui_page_unregister(kPageId);
        }
        host_ = ws::Host{};
    }
}

} // namespace wsminigames
