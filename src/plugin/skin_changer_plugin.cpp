#include "plugin/skin_changer_plugin.hpp"

#include "core/skin_commands.hpp"

namespace wsskin {

void SkinChangerPlugin::PostChat(std::string_view msg) const
{
    if (!host_.valid() || msg.empty()) return;
    host_.chat_post(msg);
}

void SkinChangerPlugin::ReturnOriginalSkin() const
{
    if (!host_.valid()) return;

    int32_t cur = 0;
    int32_t orig = 0;
    const uint32_t getRc = host_.player_skin_get(cur, orig);
    if (getRc != WS_OK) {
        PostChat(FormatHostError(getRc));
        return;
    }

    const uint32_t resetRc = host_.player_skin_reset();
    if (resetRc != WS_OK) {
        PostChat(FormatHostError(resetRc));
        return;
    }

    if (orig > 0) {
        PostChat(FormatSkinReturned(orig));
    } else {
        PostChat(FormatAlreadyOriginal(cur));
    }
}

void SkinChangerPlugin::OnSkinChangeCmd(std::string_view args) const
{
    if (!host_.valid()) return;

    const ParsedSkinCommand parsed = ParseSkinChangeArgs(args);
    if (parsed.action == CommandAction::ReturnOriginal) {
        ReturnOriginalSkin();
        return;
    }
    if (parsed.action == CommandAction::InvalidArgs) {
        PostChat(FormatInvalidUsage());
        return;
    }

    const uint32_t setRc = host_.player_skin_set(parsed.skinId);
    if (setRc != WS_OK) {
        PostChat(FormatHostError(setRc, parsed.skinId));
        return;
    }

    int32_t cur = 0;
    int32_t orig = 0;
    if (host_.player_skin_get(cur, orig) == WS_OK) {
        if (orig > 0) {
            PostChat(FormatSkinChanged(parsed.skinId, orig));
        } else {
            PostChat(FormatSkinReturned(parsed.skinId));
        }
    } else {
        PostChat(FormatSkinChanged(parsed.skinId, 0));
    }
}

void SkinChangerPlugin::OnSkinReturnCmd() const
{
    ReturnOriginalSkin();
}

uint32_t SkinChangerPlugin::Init(ws::Host host)
{
    Shutdown();

    if (!host.check_abi()) {
        return WS_ERR_ARGUMENT;
    }

    int32_t cur = 0;
    int32_t orig = 0;
    if (host.player_skin_get(cur, orig) == WS_ERR_UNSUPPORTED) {
        host.log_error("Host does not support player_skin API");
        return WS_ERR_UNSUPPORTED;
    }

    scope_.rearm();
    host_ = host;

    ws::Subscription changeSub = host_.command_register_raw(
        "/skin_change", [this](std::string_view args) { OnSkinChangeCmd(args); });
    if (!changeSub) {
        const uint32_t err = changeSub.error();
        host_.log_error("Failed to register /skin_change");
        Shutdown();
        return err;
    }
    scope_.add(std::move(changeSub));

    ws::Subscription returnSub = host_.command_register_raw(
        "/skin_return", [this](std::string_view) { OnSkinReturnCmd(); });
    if (!returnSub) {
        const uint32_t err = returnSub.error();
        host_.log_error("Failed to register /skin_return");
        Shutdown();
        return err;
    }
    scope_.add(std::move(returnSub));

    host_.log_info("sokolovds.skin-changer initialized");
    return WS_OK;
}

void SkinChangerPlugin::Shutdown()
{
    scope_.reset();
    if (host_.valid()) {
        host_.player_skin_reset();
        host_ = ws::Host{};
    }
}

} // namespace wsskin
