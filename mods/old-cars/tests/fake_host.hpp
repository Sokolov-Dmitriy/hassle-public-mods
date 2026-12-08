#pragma once
// Локальный тестовый хост WsHostV1 для интеграционных тестов sokolovds.old-cars.
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "rh_workshop_sdk.hpp"

namespace testutil {

struct FakeHost {
    WsHostV1 raw{};

    WsHandle nextHandle = 100u;
    std::set<WsHandle> activeHandles;
    std::string dataDir;
    std::map<std::string, double> numPrefs;
    std::map<std::string, double> settings;

    struct PageState {
        std::string html;
        uint32_t options = 0u;
        bool shown = false;
    };
    std::map<std::string, PageState> pages;
    std::vector<std::pair<std::string, std::string>> evalHistory;
    uint32_t nextEvalRc = WS_OK;

    ws_ui_cb uiCb = nullptr;
    void* uiUd = nullptr;
    WsHandle uiHandle = WS_INVALID_HANDLE;

    ws_settings_cb settingsCb = nullptr;
    void* settingsUd = nullptr;

    struct EventEntry {
        uint32_t event = 0u;
        ws_event_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::map<WsHandle, EventEntry> eventSubs;

    struct TaskEntry {
        ws_task_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::deque<TaskEntry> taskQueue;

    struct TimerEntry {
        ws_task_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::map<WsHandle, TimerEntry> timers;

    struct PendingHttp {
        std::string method;
        std::string url;
        ws_http_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::deque<PendingHttp> httpQueue;

    std::map<std::string, std::string> httpResponses; // url -> body (200 OK)
    std::vector<std::string> requestedUrls;

    struct NotifyRecord {
        int32_t progress = -1;
        std::string tag;
        std::string title;
        std::string text;
    };
    std::vector<NotifyRecord> notifications;
    std::vector<std::string> dismissedTags;
    std::vector<std::pair<std::string, std::string>> toasts;

    std::map<std::string, std::string> badges;
    int badgeClearCount = 0;
    std::vector<std::pair<int, std::string>> logs;

    FakeHost()
    {
        raw.sdk_abi = WS_SDK_ABI;
        raw.struct_size = sizeof(WsHostV1);
        raw.ctx = this;
        raw.log = &OnLog;
        raw.get_data_dir = &OnGetDataDir;
        raw.unsubscribe = &OnUnsubscribe;
        raw.ui_subscribe = &OnUiSubscribe;
        raw.event_subscribe = &OnEventSubscribe;
        raw.task_post = &OnTaskPost;
        raw.task_timer = &OnTaskTimer;
        raw.http_request = &OnHttpRequest;
        raw.settings_add_button = &OnSettingsAddButton;
        raw.settings_add_toggle = &OnSettingsAddToggle;
        raw.settings_on_event = &OnSettingsOnEvent;
        raw.ui_page_register = &OnUiPageRegister;
        raw.ui_page_unregister = &OnUiPageUnregister;
        raw.ui_page_show = &OnUiPageShow;
        raw.ui_page_hide = &OnUiPageHide;
        raw.ui_page_eval = &OnUiPageEval;
        raw.ui_page_set_options = &OnUiPageSetOptions;
        raw.prefs_get_num = &OnPrefsGetNum;
        raw.prefs_set_num = &OnPrefsSetNum;
        raw.notify_toast = &OnNotifyToast;
        raw.notify_ex = &OnNotifyEx;
        raw.notify_dismiss = &OnNotifyDismiss;
        raw.vehicle_badge_set = &OnVehicleBadgeSet;
        raw.vehicle_badge_clear = &OnVehicleBadgeClear;
    }

    ws::Host host() const noexcept { return ws::Host(&raw); }

    void DrainTasksAndHttp()
    {
        for (int guard = 0; guard < 128; ++guard) {
            bool didWork = false;
            while (!taskQueue.empty()) {
                didWork = true;
                auto t = taskQueue.front();
                taskQueue.pop_front();
                if (t.cb) t.cb(t.ud);
            }
            while (!httpQueue.empty()) {
                didWork = true;
                auto h = httpQueue.front();
                httpQueue.pop_front();
                WsHttpResponse resp{};
                auto it = httpResponses.find(h.url);
                if (it != httpResponses.end()) {
                    resp.error = WS_HTTP_OK;
                    resp.status = 200u;
                    resp.body = it->second.data();
                    resp.body_len = it->second.size();
                } else {
                    resp.error = WS_HTTP_OK;
                    resp.status = 404u;
                }
                if (h.cb) h.cb(&resp, h.ud);
            }
            if (!didWork) break;
        }
    }

    void TriggerTimers()
    {
        const auto copy = timers;
        for (const auto& kv : copy) {
            if (kv.second.cb) kv.second.cb(kv.second.ud);
        }
    }

    void TriggerUiScript(const std::string& script)
    {
        if (uiCb) uiCb(nullptr, script.c_str(), uiUd);
    }

    void TriggerSetting(const std::string& cid, double val)
    {
        if (settingsCb) settingsCb(cid.c_str(), val, settingsUd);
    }

    void TriggerEvent(uint32_t event, const std::string& payload = {})
    {
        const auto copy = eventSubs;
        for (const auto& kv : copy) {
            if (kv.second.event == event && kv.second.cb) {
                kv.second.cb(event, payload.c_str(), kv.second.ud);
            }
        }
    }

private:
    static FakeHost* Self(const WsHostV1* h)
    {
        return h ? static_cast<FakeHost*>(h->ctx) : nullptr;
    }

    static void OnLog(const WsHostV1* h, int level, const char* msg)
    {
        if (auto* s = Self(h)) s->logs.emplace_back(level, msg ? msg : "");
    }

    static uint32_t OnGetDataDir(const WsHostV1* h, char* outBuf, size_t outCap, size_t* outLen)
    {
        auto* s = Self(h);
        if (!s) return WS_ERR_ARGUMENT;
        if (outLen) *outLen = s->dataDir.size();
        if (!outBuf || outCap < s->dataDir.size() + 1u) return WS_ERR_BUFFER;
        std::memcpy(outBuf, s->dataDir.data(), s->dataDir.size());
        outBuf[s->dataDir.size()] = '\0';
        return WS_OK;
    }

    static uint32_t OnUnsubscribe(const WsHostV1* h, WsHandle handle)
    {
        auto* s = Self(h);
        if (!s || handle == WS_INVALID_HANDLE) return WS_ERR_ARGUMENT;
        s->activeHandles.erase(handle);
        s->eventSubs.erase(handle);
        s->timers.erase(handle);
        if (s->uiHandle == handle) {
            s->uiHandle = WS_INVALID_HANDLE;
            s->uiCb = nullptr;
            s->uiUd = nullptr;
        }
        return WS_OK;
    }

    static uint32_t OnUiSubscribe(const WsHostV1* h, ws_ui_cb cb, void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->uiHandle = handle;
        s->uiCb = cb;
        s->uiUd = ud;
        if (out) *out = handle;
        return WS_OK;
    }

    static uint32_t OnEventSubscribe(const WsHostV1* h, uint32_t event, ws_event_cb cb, void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->eventSubs[handle] = EventEntry{event, cb, ud};
        if (out) *out = handle;
        return WS_OK;
    }

    static uint32_t OnTaskPost(const WsHostV1* h, ws_task_cb cb, void* ud)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        s->taskQueue.push_back(TaskEntry{cb, ud});
        return WS_OK;
    }

    static uint32_t OnTaskTimer(const WsHostV1* h, uint32_t, ws_task_cb cb, void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->timers[handle] = TimerEntry{cb, ud};
        if (out) *out = handle;
        return WS_OK;
    }

    static uint32_t OnHttpRequest(const WsHostV1* h, const WsHttpRequest* req, ws_http_cb cb, void* ud)
    {
        auto* s = Self(h);
        if (!s || !req || !req->url || !cb) return WS_ERR_ARGUMENT;
        s->requestedUrls.emplace_back(req->url);
        s->httpQueue.push_back(PendingHttp{req->method ? req->method : "GET", req->url, cb, ud});
        return WS_OK;
    }

    static uint32_t OnSettingsAddButton(const WsHostV1* h, const char* cid, const char*)
    {
        auto* s = Self(h);
        if (!s || !cid) return WS_ERR_ARGUMENT;
        s->settings[cid] = 0.0;
        return WS_OK;
    }

    static uint32_t OnSettingsAddToggle(const WsHostV1* h, const char* cid, const char*, int init)
    {
        auto* s = Self(h);
        if (!s || !cid) return WS_ERR_ARGUMENT;
        s->settings[cid] = init ? 1.0 : 0.0;
        return WS_OK;
    }

    static uint32_t OnSettingsOnEvent(const WsHostV1* h, ws_settings_cb cb, void* ud)
    {
        auto* s = Self(h);
        if (!s) return WS_ERR_ARGUMENT;
        s->settingsCb = cb;
        s->settingsUd = ud;
        return WS_OK;
    }

    static uint32_t OnUiPageRegister(const WsHostV1* h, const char* pid, const char* html)
    {
        auto* s = Self(h);
        if (!s || !pid || !html) return WS_ERR_ARGUMENT;
        s->pages[pid].html = html;
        return WS_OK;
    }

    static uint32_t OnUiPageUnregister(const WsHostV1* h, const char* pid)
    {
        auto* s = Self(h);
        if (!s || !pid) return WS_ERR_ARGUMENT;
        s->pages.erase(pid);
        return WS_OK;
    }

    static uint32_t OnUiPageShow(const WsHostV1* h, const char* pid)
    {
        auto* s = Self(h);
        if (!s || !pid || !s->pages.count(pid)) return WS_ERR_NOT_FOUND;
        s->pages[pid].shown = true;
        return WS_OK;
    }

    static uint32_t OnUiPageHide(const WsHostV1* h, const char* pid)
    {
        auto* s = Self(h);
        if (!s || !pid || !s->pages.count(pid)) return WS_ERR_NOT_FOUND;
        s->pages[pid].shown = false;
        return WS_OK;
    }

    static uint32_t OnUiPageEval(const WsHostV1* h, const char* pid, const char* script)
    {
        auto* s = Self(h);
        if (!s || !pid || !script) return WS_ERR_ARGUMENT;
        if (s->nextEvalRc != WS_OK) return s->nextEvalRc;
        s->evalHistory.emplace_back(pid, script);
        return WS_OK;
    }

    static uint32_t OnUiPageSetOptions(const WsHostV1* h, const char* pid, uint32_t flags)
    {
        auto* s = Self(h);
        if (!s || !pid) return WS_ERR_ARGUMENT;
        s->pages[pid].options = flags;
        return WS_OK;
    }

    static uint32_t OnPrefsGetNum(const WsHostV1* h, const char* key, double* outVal)
    {
        auto* s = Self(h);
        if (!s || !key || !outVal) return WS_ERR_ARGUMENT;
        auto it = s->numPrefs.find(key);
        if (it == s->numPrefs.end()) return WS_ERR_NOT_FOUND;
        *outVal = it->second;
        return WS_OK;
    }

    static uint32_t OnPrefsSetNum(const WsHostV1* h, const char* key, double val)
    {
        auto* s = Self(h);
        if (!s || !key) return WS_ERR_ARGUMENT;
        s->numPrefs[key] = val;
        return WS_OK;
    }

    static uint32_t OnNotifyToast(const WsHostV1* h, const char* title, const char* text, uint32_t)
    {
        if (auto* s = Self(h)) s->toasts.emplace_back(title ? title : "", text ? text : "");
        return WS_OK;
    }

    static uint32_t OnNotifyEx(const WsHostV1* h, const WsNotification* n)
    {
        if (auto* s = Self(h); s && n) {
            s->notifications.push_back(
                NotifyRecord{n->progress, n->tag ? n->tag : "", n->title ? n->title : "", n->text ? n->text : ""});
        }
        return WS_OK;
    }

    static uint32_t OnNotifyDismiss(const WsHostV1* h, const char* tag)
    {
        if (auto* s = Self(h)) s->dismissedTags.emplace_back(tag ? tag : "");
        return WS_OK;
    }

    static uint32_t OnVehicleBadgeSet(const WsHostV1* h, const char* name, const void* data, size_t len)
    {
        auto* s = Self(h);
        if (!s || !name || !data || len == 0u) return WS_ERR_ARGUMENT;
        s->badges[name] = std::string(static_cast<const char*>(data), len);
        return WS_OK;
    }

    static uint32_t OnVehicleBadgeClear(const WsHostV1* h, const char* name)
    {
        auto* s = Self(h);
        if (!s) return WS_ERR_ARGUMENT;
        ++s->badgeClearCount;
        if (!name || name[0] == '\0') s->badges.clear();
        else s->badges.erase(name);
        return WS_OK;
    }
};

} // namespace testutil
