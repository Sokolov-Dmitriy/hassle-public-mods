#pragma once
// Локальный тестовый хост WsHostV1 для интеграционных тестов sokolovds.car-utils.
#include <cstdint>
#include <cstring>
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
    std::map<std::string, double> numPrefs;
    std::map<std::string, std::string> strPrefs;
    std::map<std::string, double> settings;

    ws_vehicle_cb vehCb = nullptr;
    void* vehUd = nullptr;
    WsHandle vehHandle = WS_INVALID_HANDLE;

    ws_chat_cb chatCb = nullptr;
    void* chatUd = nullptr;
    WsHandle chatHandle = WS_INVALID_HANDLE;

    ws_task_cb timerCb = nullptr;
    void* timerUd = nullptr;
    WsHandle timerHandle = WS_INVALID_HANDLE;

    ws_settings_cb settingsCb = nullptr;
    void* settingsUd = nullptr;

    struct EventEntry {
        uint32_t event = 0u;
        ws_event_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::map<WsHandle, EventEntry> eventSubs;

    std::vector<uint32_t> actions;
    std::vector<std::string> sentCommands;
    std::vector<std::pair<uint32_t, uint32_t>> refuels;
    std::vector<std::pair<int, std::string>> logs;

    FakeHost()
    {
        raw.sdk_abi = WS_SDK_ABI;
        raw.struct_size = sizeof(WsHostV1);
        raw.ctx = this;
        raw.log = &OnLog;
        raw.unsubscribe = &OnUnsubscribe;
        raw.chat_subscribe = &OnChatSubscribe;
        raw.send_command = &OnSendCommand;
        raw.event_subscribe = &OnEventSubscribe;
        raw.task_timer = &OnTaskTimer;
        raw.settings_add_toggle = &OnSettingsAddToggle;
        raw.settings_on_event = &OnSettingsOnEvent;
        raw.prefs_get_str = &OnPrefsGetStr;
        raw.prefs_set_str = &OnPrefsSetStr;
        raw.prefs_get_num = &OnPrefsGetNum;
        raw.prefs_set_num = &OnPrefsSetNum;
        raw.vehicle_subscribe = &OnVehicleSubscribe;
        raw.vehicle_action = &OnVehicleAction;
        raw.vehicle_refuel = &OnVehicleRefuel;
    }

    ws::Host host() const noexcept { return ws::Host(&raw); }

    void TriggerVehicle(uint32_t reason, const WsVehicleState& st)
    {
        if (vehCb) vehCb(reason, &st, vehUd);
    }

    void TriggerChat(const std::string& line)
    {
        if (chatCb) chatCb(line.c_str(), chatUd);
    }

    void TriggerTick()
    {
        if (timerCb) timerCb(timerUd);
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

    static uint32_t OnUnsubscribe(const WsHostV1* h, WsHandle handle)
    {
        auto* s = Self(h);
        if (!s || handle == WS_INVALID_HANDLE) return WS_ERR_ARGUMENT;
        s->activeHandles.erase(handle);
        s->eventSubs.erase(handle);
        if (s->vehHandle == handle) {
            s->vehHandle = WS_INVALID_HANDLE;
            s->vehCb = nullptr;
            s->vehUd = nullptr;
        }
        if (s->chatHandle == handle) {
            s->chatHandle = WS_INVALID_HANDLE;
            s->chatCb = nullptr;
            s->chatUd = nullptr;
        }
        if (s->timerHandle == handle) {
            s->timerHandle = WS_INVALID_HANDLE;
            s->timerCb = nullptr;
            s->timerUd = nullptr;
        }
        return WS_OK;
    }

    static uint32_t OnChatSubscribe(const WsHostV1* h, ws_chat_cb cb, void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->chatHandle = handle;
        s->chatCb = cb;
        s->chatUd = ud;
        if (out) *out = handle;
        return WS_OK;
    }

    static uint32_t OnSendCommand(const WsHostV1* h, const char* cmd)
    {
        auto* s = Self(h);
        if (!s || !cmd) return WS_ERR_ARGUMENT;
        s->sentCommands.emplace_back(cmd);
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

    static uint32_t OnTaskTimer(const WsHostV1* h, uint32_t, ws_task_cb cb, void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->timerHandle = handle;
        s->timerCb = cb;
        s->timerUd = ud;
        if (out) *out = handle;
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

    static uint32_t OnPrefsGetStr(const WsHostV1* h, const char* key, char* outBuf, size_t outCap, size_t* outLen)
    {
        auto* s = Self(h);
        if (!s || !key) return WS_ERR_ARGUMENT;
        auto it = s->strPrefs.find(key);
        if (it == s->strPrefs.end()) return WS_ERR_NOT_FOUND;
        if (outLen) *outLen = it->second.size();
        if (!outBuf || outCap < it->second.size() + 1u) return WS_ERR_BUFFER;
        std::memcpy(outBuf, it->second.data(), it->second.size());
        outBuf[it->second.size()] = '\0';
        return WS_OK;
    }

    static uint32_t OnPrefsSetStr(const WsHostV1* h, const char* key, const char* val)
    {
        auto* s = Self(h);
        if (!s || !key) return WS_ERR_ARGUMENT;
        if (!val) s->strPrefs.erase(key);
        else s->strPrefs[key] = val;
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

    static uint32_t OnVehicleSubscribe(const WsHostV1* h, ws_vehicle_cb cb, void* ud, WsHandle* out)
    {
        auto* s = Self(h);
        if (!s || !cb) return WS_ERR_ARGUMENT;
        const WsHandle handle = s->nextHandle++;
        s->activeHandles.insert(handle);
        s->vehHandle = handle;
        s->vehCb = cb;
        s->vehUd = ud;
        if (out) *out = handle;
        return WS_OK;
    }

    static uint32_t OnVehicleAction(const WsHostV1* h, uint32_t action)
    {
        if (auto* s = Self(h)) s->actions.push_back(action);
        return WS_OK;
    }

    static uint32_t OnVehicleRefuel(const WsHostV1* h, uint32_t fuelType, uint32_t fillPct)
    {
        if (auto* s = Self(h)) s->refuels.emplace_back(fuelType, fillPct);
        return WS_OK;
    }
};

} // namespace testutil
