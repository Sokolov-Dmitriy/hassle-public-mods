#pragma once
// Локальный тестовый хост WsHostV1 для интеграционных тестов sokolovds.speedometers.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "rh_workshop_sdk.hpp"

namespace testutil {

struct PageOp {
    bool isMessage = false;
    std::string pageId;
    std::string event;
    std::string payload;
};

struct FakeHost {
    WsHostV1 raw{};

    WsHandle nextHandle = 100u;
    std::set<WsHandle> activeHandles;
    std::map<std::string, double> numPrefs;
    std::map<std::string, std::string> strPrefs;
    std::vector<std::string> registeredPages;
    std::map<std::string, bool> pageShown;
    std::map<std::string, uint32_t> pageOptions;
    std::map<std::string, std::vector<PageOp>> pendingOps;
    std::vector<PageOp> allOps;
    std::vector<std::string> callLog;
    int showCount = 0;
    int hideCount = 0;
    int pageEvalCount = 0;
    int msgCount = 0;
    int delayedScheduleCount = 0;
    uint32_t lastDelayMs = 0u;
    std::vector<std::pair<int, std::string>> logs;

    bool hasVehicleState = false;
    WsVehicleState currentVehicle{};

    ws_vehicle_cb vehCb = nullptr;
    void* vehUd = nullptr;
    WsHandle vehHandle = WS_INVALID_HANDLE;

    ws_settings_cb settingsCb = nullptr;
    void* settingsUd = nullptr;

    struct EventEntry {
        uint32_t event = 0u;
        ws_event_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::map<WsHandle, EventEntry> eventSubs;

    struct DelayedEntry {
        WsHandle handle = WS_INVALID_HANDLE;
        uint32_t delayMs = 0u;
        ws_task_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::vector<DelayedEntry> delayedTasks;
    std::vector<std::pair<ws_task_cb, void*>> mainTasks;

    bool failTaskPostDelayed = false;
    bool failTaskPostMain = false;

    FakeHost()
    {
        raw.sdk_abi = WS_SDK_ABI;
        raw.struct_size = sizeof(WsHostV1);
        raw.ctx = this;
        raw.log = &OnLog;
        raw.unsubscribe = &OnUnsubscribe;
        raw.event_subscribe = &OnEventSubscribe;
        raw.settings_add_toggle = &OnSettingsAddToggle;
        raw.settings_add_slider = &OnSettingsAddSlider;
        raw.settings_add_ex = &OnSettingsAddEx;
        raw.settings_on_event = &OnSettingsOnEvent;
        raw.ui_page_register = &OnUiPageRegister;
        raw.ui_page_unregister = &OnUiPageUnregister;
        raw.ui_page_set_options = &OnUiPageSetOptions;
        raw.ui_page_show = &OnUiPageShow;
        raw.ui_page_hide = &OnUiPageHide;
        raw.ui_page_eval = &OnUiPageEval;
        raw.ui_page_post_message = &OnUiPagePostMessage;
        raw.prefs_get_str = &OnPrefsGetStr;
        raw.prefs_set_str = &OnPrefsSetStr;
        raw.prefs_get_num = &OnPrefsGetNum;
        raw.prefs_set_num = &OnPrefsSetNum;
        raw.vehicle_get_state = &OnVehicleGetState;
        raw.vehicle_subscribe = &OnVehicleSubscribe;
        raw.task_post_delayed = &OnTaskPostDelayed;
        raw.task_post_main = &OnTaskPostMain;
    }

    ws::Host host() const noexcept { return ws::Host(&raw); }

    void ResetCounters()
    {
        callLog.clear();
        allOps.clear();
        showCount = 0;
        hideCount = 0;
        pageEvalCount = 0;
        msgCount = 0;
    }

    void TriggerVehicle(uint32_t reason, const WsVehicleState& st)
    {
        hasVehicleState = true;
        currentVehicle = st;
        if (vehCb) vehCb(reason, &st, vehUd);
    }

    void TriggerSetting(const std::string& cid, double val)
    {
        if (settingsCb) settingsCb(cid.c_str(), val, settingsUd);
    }

    void TriggerEvent(uint32_t ev, const std::string& payload = {})
    {
        auto copy = eventSubs;
        for (const auto& kv : copy) {
            if (kv.second.event == ev && kv.second.cb) {
                kv.second.cb(ev, payload.c_str(), kv.second.ud);
            }
        }
    }

    void FlushDelayed()
    {
        std::vector<DelayedEntry> batch;
        batch.swap(delayedTasks);
        for (const auto& t : batch) {
            activeHandles.erase(t.handle);
            if (t.cb) t.cb(t.ud);
        }
    }

    void FlushMain()
    {
        std::vector<std::pair<ws_task_cb, void*>> batch;
        batch.swap(mainTasks);
        for (const auto& t : batch) {
            if (t.first) t.first(t.second);
        }
    }

    bool IsPageShown(const std::string& id) const
    {
        auto it = pageShown.find(id);
        return it != pageShown.end() && it->second;
    }

private:
    static FakeHost* Self(const WsHostV1* h)
    {
        return h ? static_cast<FakeHost*>(h->ctx) : nullptr;
    }

    static void OnLog(const WsHostV1* h, int level, const char* msg)
    {
        if (auto* s = Self(h)) {
            s->logs.emplace_back(level, msg ? msg : "");
        }
    }

    static uint32_t OnUnsubscribe(const WsHostV1* h, WsHandle handle)
    {
        auto* s = Self(h);
        if (!s || handle == WS_INVALID_HANDLE) return WS_ERR_ARGUMENT;
        s->activeHandles.erase(handle);
        if (s->vehHandle == handle) {
            s->vehCb = nullptr;
            s->vehUd = nullptr;
            s->vehHandle = WS_INVALID_HANDLE;
        }
        s->eventSubs.erase(handle);
        s->delayedTasks.erase(
            std::remove_if(s->delayedTasks.begin(), s->delayedTasks.end(),
                           [handle](const DelayedEntry& e) { return e.handle == handle; }),
            s->delayedTasks.end());
        return WS_OK;
    }

    static uint32_t OnEventSubscribe(const WsHostV1* h, uint32_t ev, ws_event_cb cb,
                                     void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->eventSubs[handle] = EventEntry{ev, cb, ud};
        if (out) *out = handle;
        return WS_OK;
    }

    static uint32_t OnSettingsAddToggle(const WsHostV1*, const char*, const char*, int)
    {
        return WS_OK;
    }

    static uint32_t OnSettingsAddSlider(const WsHostV1*, const char*, const char*,
                                        int, int, int, int)
    {
        return WS_OK;
    }

    static uint32_t OnSettingsAddEx(const WsHostV1*, const WsSettingSpec*)
    {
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

    static uint32_t OnUiPageRegister(const WsHostV1* h, const char* id, const char*)
    {
        auto* s = Self(h);
        if (!s || !id || !*id) return WS_ERR_ARGUMENT;
        s->registeredPages.emplace_back(id);
        s->pageShown[id] = false;
        s->callLog.push_back(std::string("register:") + id);
        return WS_OK;
    }

    static uint32_t OnUiPageUnregister(const WsHostV1* h, const char* id)
    {
        auto* s = Self(h);
        if (!s || !id || !*id) return WS_ERR_ARGUMENT;
        s->pageShown.erase(id);
        s->pendingOps.erase(id);
        s->callLog.push_back(std::string("unregister:") + id);
        return WS_OK;
    }

    static uint32_t OnUiPageSetOptions(const WsHostV1* h, const char* id, uint32_t flags)
    {
        auto* s = Self(h);
        if (!s || !id || !*id) return WS_ERR_ARGUMENT;
        s->pageOptions[id] = flags;
        return WS_OK;
    }

    static uint32_t OnUiPageShow(const WsHostV1* h, const char* id)
    {
        auto* s = Self(h);
        if (!s || !id || !*id) return WS_ERR_ARGUMENT;
        if (!s->pageShown.count(id)) return WS_ERR_ARGUMENT;
        s->pageShown[id] = true;
        ++s->showCount;
        s->callLog.push_back(std::string("show:") + id);
        return WS_OK;
    }

    static uint32_t OnUiPageHide(const WsHostV1* h, const char* id)
    {
        auto* s = Self(h);
        if (!s || !id || !*id) return WS_ERR_ARGUMENT;
        if (!s->pageShown.count(id)) return WS_ERR_ARGUMENT;
        s->pageShown[id] = false;
        // Эмуляция поведения реального хоста: ui_page_hide сбрасывает очередь pendingOps.
        s->pendingOps[id].clear();
        ++s->hideCount;
        s->callLog.push_back(std::string("hide:") + id);
        return WS_OK;
    }

    static uint32_t OnUiPageEval(const WsHostV1* h, const char* id, const char* script)
    {
        auto* s = Self(h);
        if (!s || !id || !*id || !script) return WS_ERR_ARGUMENT;
        if (!s->IsPageShown(id)) return WS_ERR_STATE;
        PageOp op{false, id, "", script};
        s->pendingOps[id].push_back(op);
        s->allOps.push_back(op);
        ++s->pageEvalCount;
        s->callLog.push_back(std::string("script:") + id);
        return WS_OK;
    }

    static uint32_t OnUiPagePostMessage(const WsHostV1* h, const char* id,
                                        const char* ev, const char* json)
    {
        auto* s = Self(h);
        if (!s || !id || !*id || !ev || !*ev) return WS_ERR_ARGUMENT;
        if (!s->IsPageShown(id)) return WS_ERR_STATE;
        PageOp op{true, id, ev, json ? json : ""};
        s->pendingOps[id].push_back(op);
        s->allOps.push_back(op);
        ++s->msgCount;
        s->callLog.push_back(std::string("msg:") + id + ":" + ev);
        return WS_OK;
    }

    static uint32_t OnPrefsGetStr(const WsHostV1* h, const char* key,
                                  char* outBuf, size_t outCap, size_t* outLen)
    {
        auto* s = Self(h);
        if (!s || !key) return WS_ERR_ARGUMENT;
        auto it = s->strPrefs.find(key);
        if (it == s->strPrefs.end()) return WS_ERR_NOT_FOUND;
        if (outLen) *outLen = it->second.size();
        if (outBuf && outCap > 0u) {
            const size_t n = std::min(it->second.size(), outCap - 1u);
            std::memcpy(outBuf, it->second.data(), n);
            outBuf[n] = '\0';
        }
        return WS_OK;
    }

    static uint32_t OnPrefsSetStr(const WsHostV1* h, const char* key, const char* value)
    {
        auto* s = Self(h);
        if (!s || !key) return WS_ERR_ARGUMENT;
        s->strPrefs[key] = value ? value : "";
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

    static uint32_t OnVehicleGetState(const WsHostV1* h, WsVehicleState* outState)
    {
        auto* s = Self(h);
        if (!s || !outState || outState->struct_size < sizeof(WsVehicleState)) {
            return WS_ERR_ARGUMENT;
        }
        if (!s->hasVehicleState) {
            WsVehicleState empty{};
            empty.struct_size = sizeof(WsVehicleState);
            *outState = empty;
            return WS_OK;
        }
        *outState = s->currentVehicle;
        outState->struct_size = sizeof(WsVehicleState);
        return WS_OK;
    }

    static uint32_t OnVehicleSubscribe(const WsHostV1* h, ws_vehicle_cb cb,
                                       void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->vehCb = cb;
        s->vehUd = ud;
        s->vehHandle = handle;
        if (out) *out = handle;
        return WS_OK;
    }

    static uint32_t OnTaskPostDelayed(const WsHostV1* h, uint32_t delayMs,
                                      ws_task_cb cb, void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        if (s->failTaskPostDelayed) return WS_ERR_UNSUPPORTED;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->delayedTasks.push_back(DelayedEntry{handle, delayMs, cb, ud});
        ++s->delayedScheduleCount;
        s->lastDelayMs = delayMs;
        if (out) *out = handle;
        return WS_OK;
    }

    static uint32_t OnTaskPostMain(const WsHostV1* h, ws_task_cb cb, void* ud)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        if (s->failTaskPostMain) return WS_ERR_UNSUPPORTED;
        s->mainTasks.emplace_back(cb, ud);
        return WS_OK;
    }
};

} // namespace testutil
