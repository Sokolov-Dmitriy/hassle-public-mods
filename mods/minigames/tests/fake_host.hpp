#pragma once
// Локальный тестовый хост WsHostV1 для интеграционных тестов sokolovds.minigames.
#include <cstdint>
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

    struct PageState {
        std::string html;
        uint32_t options = 0u;
        bool shown = false;
    };
    std::map<std::string, PageState> pages;
    std::vector<std::pair<std::string, std::string>> evalHistory;
    std::map<std::string, double> settings;

    ws_chat_cb chatCb = nullptr;
    void* chatUd = nullptr;
    WsHandle chatHandle = WS_INVALID_HANDLE;

    ws_settings_cb settingsCb = nullptr;
    void* settingsUd = nullptr;
    ws_page_cb pageCb = nullptr;
    void* pageUd = nullptr;

    struct CmdEntry {
        ws_command_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::map<std::string, CmdEntry> commands;

    struct EventEntry {
        uint32_t event = 0u;
        ws_event_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::map<WsHandle, EventEntry> eventSubs;

    std::vector<std::pair<int, std::string>> logs;

    FakeHost()
    {
        raw.sdk_abi = WS_SDK_ABI;
        raw.struct_size = sizeof(WsHostV1);
        raw.ctx = this;
        raw.log = &OnLog;
        raw.unsubscribe = &OnUnsubscribe;
        raw.chat_subscribe = &OnChatSubscribe;
        raw.command_register = &OnCommandRegister;
        raw.event_subscribe = &OnEventSubscribe;
        raw.settings_add_button = &OnSettingsAddButton;
        raw.settings_add_toggle = &OnSettingsAddToggle;
        raw.settings_add_slider = &OnSettingsAddSlider;
        raw.settings_on_event = &OnSettingsOnEvent;
        raw.ui_page_register = &OnUiPageRegister;
        raw.ui_page_unregister = &OnUiPageUnregister;
        raw.ui_page_show = &OnUiPageShow;
        raw.ui_page_hide = &OnUiPageHide;
        raw.ui_page_eval = &OnUiPageEval;
        raw.ui_page_on_event = &OnUiPageOnEvent;
        raw.ui_page_set_options = &OnUiPageSetOptions;
        raw.prefs_get_num = &OnPrefsGetNum;
        raw.prefs_set_num = &OnPrefsSetNum;
    }

    ws::Host host() const noexcept { return ws::Host(&raw); }

    void TriggerChat(const std::string& line)
    {
        if (chatCb) chatCb(line.c_str(), chatUd);
    }

    void TriggerSetting(const std::string& cid, double val)
    {
        if (settingsCb) settingsCb(cid.c_str(), val, settingsUd);
    }

    void TriggerPageEvent(const std::string& pageId, const std::string& ev, const std::string& payload = {})
    {
        if (pageCb) pageCb(pageId.c_str(), ev.c_str(), payload.c_str(), pageUd);
    }

    bool TriggerCommand(const std::string& name, const std::string& args = {})
    {
        auto it = commands.find(name);
        if (it == commands.end() || !it->second.cb) return false;
        it->second.cb(args.c_str(), it->second.ud);
        return true;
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

    std::string LastEvalFor(const std::string& pageId) const
    {
        for (auto it = evalHistory.rbegin(); it != evalHistory.rend(); ++it) {
            if (it->first == pageId) return it->second;
        }
        return {};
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
        if (s->chatHandle == handle) {
            s->chatHandle = WS_INVALID_HANDLE;
            s->chatCb = nullptr;
            s->chatUd = nullptr;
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

    static uint32_t OnCommandRegister(const WsHostV1* h, const char* name, ws_command_cb cb, void* ud)
    {
        auto* s = Self(h);
        if (!s || !name || !cb) return WS_ERR_ARGUMENT;
        s->commands[name] = CmdEntry{cb, ud};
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

    static uint32_t OnSettingsAddSlider(const WsHostV1* h, const char* cid, const char*,
                                        int, int, int, int init)
    {
        auto* s = Self(h);
        if (!s || !cid) return WS_ERR_ARGUMENT;
        s->settings[cid] = static_cast<double>(init);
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
        s->evalHistory.emplace_back(pid, script);
        return WS_OK;
    }

    static uint32_t OnUiPageOnEvent(const WsHostV1* h, ws_page_cb cb, void* ud)
    {
        auto* s = Self(h);
        if (!s) return WS_ERR_ARGUMENT;
        s->pageCb = cb;
        s->pageUd = ud;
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
};

} // namespace testutil
