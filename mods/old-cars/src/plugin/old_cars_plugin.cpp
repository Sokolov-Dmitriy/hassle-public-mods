#include "plugin/old_cars_plugin.hpp"

#include "runtime/file_io.hpp"
#include "ws_embedded_assets.hpp"

#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace oldcars {

void OldCarsPlugin::RebuildRuntimeForView()
{
    if (!host_.valid()) return;

    std::vector<std::string> scripts;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!pageRegistered_) return;
        queue_.Clear();

        if (const char* rt = ws_assets::GetCStr("ui/old_cars_rt.js")) {
            scripts.emplace_back(rt);
        }
        scripts.push_back(
            CarNames::BuildInitDataScript(CarNames::DefaultRules(), namesOn_, logosOn_));
        for (auto& s : CarNames::BuildAddLearnedScripts(learned_)) {
            scripts.push_back(std::move(s));
        }
        std::vector<std::string> logos = assetSync_.TakeLogosForViewRebuild();
        scripts.insert(scripts.end(), logos.begin(), logos.end());
    }

    host_.ui_page_show(kPageId);
    queue_.Enqueue(std::move(scripts), /*flushNow=*/true);
}

void OldCarsPlugin::MergeLearned(const CarNames::Learned& incoming, const char* source)
{
    if (!host_.valid() || incoming.empty()) return;

    CarNames::Learned fresh;
    CarNames::Learned fullCopy;
    fs::path dirCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        for (const auto& kv : incoming) {
            auto it = learned_.find(kv.first);
            if (it == learned_.end() || it->second != kv.second) {
                learned_[kv.first] = kv.second;
                fresh[kv.first] = kv.second;
            }
        }
        if (fresh.empty()) return;
        fullCopy = learned_;
        dirCopy = dataDir_;
    }

    host_.log_info(std::string("learned +") + std::to_string(fresh.size()) + " from " + source);
    queue_.Enqueue(CarNames::BuildAddLearnedScripts(fresh), /*flushNow=*/true);
    scope_.task_post(host_, [dirCopy, fullCopy]() {
        SaveLearnedFile(dirCopy, fullCopy);
    });
}

void OldCarsPlugin::OnUiScript(std::string_view script)
{
    if (!host_.valid() || script.empty()) return;

    const bool hasShop = script.find("CarsShop") != std::string_view::npos;
    const bool hasDialog = script.find("addDialogInQueue(") != std::string_view::npos;
    if (!hasShop && !hasDialog) return;

    std::string copy(script);
    scope_.task_post(host_, [this, hasShop, hasDialog, copy = std::move(copy)]() {
        if (!host_.valid()) return;
        if (hasShop) {
            CarNames::Learned learned;
            if (CarNames::LearnCarsShop(copy, learned)) {
                MergeLearned(learned, "CarsShop");
            }
        }
        if (hasDialog) {
            CarNames::Learned learned;
            CarNames::Convert(CarNames::DefaultRules(), copy, &learned);
            if (!learned.empty()) {
                MergeLearned(learned, "dialog");
            }
        }
    });
}

void OldCarsPlugin::OnLifecycleEvent(uint32_t event)
{
    if (!host_.valid()) return;
    if (event == WS_EV_UI_READY) {
        RebuildRuntimeForView();
    }
}

void OldCarsPlugin::OnSettingsEvent(std::string_view controlId, double value)
{
    if (!host_.valid()) return;

    if (controlId == kPrefNames) {
        const bool on = value != 0.0;
        {
            std::lock_guard<std::mutex> lk(mu_);
            namesOn_ = on;
        }
        host_.prefs_set_bool(kPrefNames, on);
        queue_.Enqueue({CarNames::SetNamesScript(on)}, /*flushNow=*/true);
        return;
    }

    if (controlId == kPrefUiLogos) {
        const bool on = value != 0.0;
        {
            std::lock_guard<std::mutex> lk(mu_);
            logosOn_ = on;
        }
        host_.prefs_set_bool(kPrefUiLogos, on);
        assetSync_.SetLogosEnabled(on);
        return;
    }

    if (controlId == kPrefBadges3d) {
        const bool on = value != 0.0;
        host_.prefs_set_bool(kPrefBadges3d, on);
        assetSync_.SetBadgesEnabled(on);
        return;
    }

    if (controlId == kBtnRefresh) {
        scope_.task_post(host_, [this]() { assetSync_.StartSync(/*forceRefresh=*/true); });
    }
}

uint32_t OldCarsPlugin::Init(ws::Host host)
{
    try {
        Shutdown();

        if (!host.check_abi()) {
            return WS_ERR_UNSUPPORTED;
        }

        const std::string dataDirStr = host.get_data_dir().value_or(std::string{});
        const fs::path dataDir = dataDirStr.empty() ? fs::path{} : fs::u8path(dataDirStr);
        const bool namesOn = host.prefs_get_bool(kPrefNames, true);
        const bool logosOn = host.prefs_get_bool(kPrefUiLogos, true);
        const bool badgesOn = host.prefs_get_bool(kPrefBadges3d, true);
        CarNames::Learned learned = LoadLearnedFile(dataDir);

        const uint32_t regRc = host.ui_page_register(
            kPageId, "<div data-ws-mod=\"sokolovds.old-cars\" style=\"display:none\"></div>");
        if (regRc == WS_ERR_UNSUPPORTED) {
            return WS_ERR_UNSUPPORTED;
        }
        const bool pageReg = (regRc == WS_OK);
        if (pageReg) {
            host.ui_page_set_options(kPageId, WS_PAGE_OPT_NONE);
        }

        scope_.rearm();
        host_ = host;

        {
            std::lock_guard<std::mutex> lk(mu_);
            dataDir_ = dataDir;
            namesOn_ = namesOn;
            logosOn_ = logosOn;
            pageRegistered_ = pageReg;
            learned_ = std::move(learned);
        }

        queue_.Configure(host_, kPageId);
        queue_.SetPageRegistered(pageReg);
        assetSync_.Configure(host_, &scope_, &queue_, dataDir, logosOn, badgesOn);

        host_.settings_add_toggle(kPrefNames, "Настоящие названия авто", namesOn);
        host_.settings_add_toggle(kPrefUiLogos, "Оригинальные логотипы в автосалонах", logosOn);
        host_.settings_add_toggle(kPrefBadges3d, "Оригинальные 3D-шильдики на машинах", badgesOn);
        host_.settings_add_button(kBtnRefresh, "Обновить архив значков и шильдиков");

        scope_ += host_.settings_on_event([this](std::string_view cid, double v) {
            OnSettingsEvent(cid, v);
        });

        ws::Subscription uiSub = host_.ui_subscribe([this](void*, std::string_view script) {
            OnUiScript(script);
        });
        if (!uiSub) {
            const uint32_t err = uiSub.error();
            Shutdown();
            return err;
        }
        scope_ += std::move(uiSub);

        ws::Subscription evSub = host_.event_subscribe(WS_EV_UI_READY, [this](uint32_t ev, std::string_view) {
            OnLifecycleEvent(ev);
        });
        if (!evSub) {
            const uint32_t err = evSub.error();
            Shutdown();
            return err;
        }
        scope_ += std::move(evSub);

        RebuildRuntimeForView();
        const uint32_t syncTaskRc = scope_.task_post(host_, [this]() {
            assetSync_.StartSync(/*forceRefresh=*/false);
        });
        if (syncTaskRc == WS_ERR_UNSUPPORTED) {
            Shutdown();
            return WS_ERR_UNSUPPORTED;
        }

        host_.log_info("sokolovds.old-cars initialized");
        return WS_OK;
    } catch (...) {
        Shutdown();
        return WS_ERR_STATE;
    }
}

void OldCarsPlugin::Shutdown()
{
    try {
        scope_.reset();
        assetSync_.Reset();
        queue_.Reset();

        bool hadPage = false;
        {
            std::lock_guard<std::mutex> lk(mu_);
            hadPage = pageRegistered_;
            pageRegistered_ = false;
        }

        if (host_.valid()) {
            if (hadPage) {
                host_.ui_page_eval(kPageId, CarNames::DestroyScript());
                host_.ui_page_hide(kPageId);
                host_.ui_page_unregister(kPageId);
            }
            host_ = ws::Host{};
        }
    } catch (...) {
    }
}

} // namespace oldcars
