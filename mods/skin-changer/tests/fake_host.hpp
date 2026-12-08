#pragma once
// Локальный тестовый хост WsHostV1 для интеграционных тестов sokolovds.skin-changer.
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "rh_workshop_sdk.hpp"

namespace testutil {

struct FakeHost {
    WsHostV1 raw{};

    int32_t currentSkin = 77;
    int32_t originalSkin = 0;
    uint32_t nextGetRc = WS_OK;
    uint32_t nextSetRc = WS_OK;
    uint32_t nextResetRc = WS_OK;
    uint32_t failCmdRegAfter = 0xFFFFFFFFu;
    uint32_t failCmdRegRc = WS_ERR_DENIED;

    int skinResetCalls = 0;
    std::vector<int32_t> skinSetCalls;
    std::vector<std::string> chatPosts;
    std::vector<std::pair<int, std::string>> logs;

    struct RawCmdEntry {
        ws_command_cb cb = nullptr;
        void* ud = nullptr;
    };
    std::map<std::string, RawCmdEntry> rawCommands;
    uint32_t cmdRegCount = 0;

    FakeHost()
    {
        raw.sdk_abi = WS_SDK_ABI;
        raw.struct_size = sizeof(WsHostV1);
        raw.ctx = this;
        raw.log = &OnLog;
        raw.chat_post = &OnChatPost;
        raw.command_register_raw = &OnCommandRegisterRaw;
        raw.player_skin_set = &OnPlayerSkinSet;
        raw.player_skin_reset = &OnPlayerSkinReset;
        raw.player_skin_get = &OnPlayerSkinGet;
    }

    ws::Host host() const noexcept { return ws::Host(&raw); }

    bool TriggerRawCommand(const std::string& cmd, const std::string& args = {})
    {
        auto it = rawCommands.find(cmd);
        if (it == rawCommands.end() || !it->second.cb) return false;
        it->second.cb(args.c_str(), it->second.ud);
        return true;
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

    static uint32_t OnChatPost(const WsHostV1* h, const char* text)
    {
        if (auto* s = Self(h)) {
            s->chatPosts.emplace_back(text ? text : "");
        }
        return WS_OK;
    }

    static uint32_t OnCommandRegisterRaw(const WsHostV1* h, const char* name, ws_command_cb cb, void* ud)
    {
        auto* s = Self(h);
        if (!s || !name || !cb) return WS_ERR_ARGUMENT;
        if (s->cmdRegCount >= s->failCmdRegAfter) {
            return s->failCmdRegRc;
        }
        ++s->cmdRegCount;
        s->rawCommands[name] = RawCmdEntry{cb, ud};
        return WS_OK;
    }

    static uint32_t OnPlayerSkinSet(const WsHostV1* h, int32_t skin_id)
    {
        auto* s = Self(h);
        if (!s) return WS_ERR_STATE;
        s->skinSetCalls.push_back(skin_id);
        if (s->nextSetRc != WS_OK) return s->nextSetRc;
        if (skin_id <= 0) return WS_ERR_ARGUMENT;
        if (s->originalSkin == 0) {
            s->originalSkin = s->currentSkin;
        }
        if (skin_id == s->originalSkin) {
            s->currentSkin = s->originalSkin;
            s->originalSkin = 0;
        } else {
            s->currentSkin = skin_id;
        }
        return WS_OK;
    }

    static uint32_t OnPlayerSkinReset(const WsHostV1* h)
    {
        auto* s = Self(h);
        if (!s) return WS_ERR_STATE;
        ++s->skinResetCalls;
        if (s->nextResetRc != WS_OK) return s->nextResetRc;
        if (s->originalSkin > 0) {
            s->currentSkin = s->originalSkin;
            s->originalSkin = 0;
        }
        return WS_OK;
    }

    static uint32_t OnPlayerSkinGet(const WsHostV1* h, int32_t* out_cur, int32_t* out_orig)
    {
        auto* s = Self(h);
        if (!s) return WS_ERR_STATE;
        if (s->nextGetRc != WS_OK) return s->nextGetRc;
        if (out_cur) *out_cur = s->currentSkin;
        if (out_orig) *out_orig = s->originalSkin;
        return WS_OK;
    }
};

} // namespace testutil
