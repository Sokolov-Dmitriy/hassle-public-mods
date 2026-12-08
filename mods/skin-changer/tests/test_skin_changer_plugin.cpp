#include <doctest/doctest.h>

#include "fake_host.hpp"
#include "plugin/skin_changer_plugin.hpp"

TEST_CASE("SkinChangerPlugin validates ABI and missing player_skin callbacks")
{
    wsskin::SkinChangerPlugin plugin;
    CHECK(plugin.Init(ws::Host(nullptr)) == WS_ERR_ARGUMENT);

    testutil::FakeHost fh;
    fh.raw.sdk_abi = 0;
    CHECK(plugin.Init(fh.host()) == WS_ERR_ARGUMENT);

    fh.raw.sdk_abi = WS_SDK_ABI;
    fh.raw.player_skin_get = nullptr;
    CHECK(plugin.Init(fh.host()) == WS_ERR_UNSUPPORTED);
    CHECK(!fh.logs.empty());
}

TEST_CASE("SkinChangerPlugin handles command registration failures and clean reload")
{
    testutil::FakeHost fh;
    fh.failCmdRegAfter = 1u; // fail on second command (/skin_return)
    fh.failCmdRegRc = WS_ERR_DENIED;

    wsskin::SkinChangerPlugin plugin;
    CHECK(plugin.Init(fh.host()) == WS_ERR_DENIED);
    CHECK(fh.skinResetCalls == 1);

    fh.failCmdRegAfter = 0xFFFFFFFFu;
    fh.cmdRegCount = 0;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);
    CHECK(fh.rawCommands.count("/skin_change") == 1u);
    CHECK(fh.rawCommands.count("/skin_return") == 1u);

    plugin.Shutdown();
    CHECK(fh.skinResetCalls == 2);
}

TEST_CASE("SkinChangerPlugin sets skin, returns original, and handles errors")
{
    testutil::FakeHost fh;
    fh.currentSkin = 299;

    wsskin::SkinChangerPlugin plugin;
    REQUIRE(plugin.Init(fh.host()) == WS_OK);

    // Valid skin change
    REQUIRE(fh.TriggerRawCommand("/skin_change", "70"));
    CHECK(fh.currentSkin == 70);
    CHECK(fh.originalSkin == 299);
    REQUIRE(fh.chatPosts.size() == 1u);
    CHECK(fh.chatPosts.back().find("70") != std::string::npos);
    CHECK(fh.chatPosts.back().find("299") != std::string::npos);

    // Invalid argument
    REQUIRE(fh.TriggerRawCommand("/skin_change", "bad_arg"));
    CHECK(fh.chatPosts.back().find("/skin_change") != std::string::npos);

    // Empty /skin_change returns original
    REQUIRE(fh.TriggerRawCommand("/skin_change", ""));
    CHECK(fh.currentSkin == 299);
    CHECK(fh.originalSkin == 0);
    CHECK(fh.chatPosts.back().find("299") != std::string::npos);

    // /skin_return when already original
    REQUIRE(fh.TriggerRawCommand("/skin_return"));
    CHECK(fh.chatPosts.back().find("уже используется исходный скин") != std::string::npos);

    // Host error on player_skin_set
    fh.nextSetRc = WS_ERR_NOT_FOUND;
    REQUIRE(fh.TriggerRawCommand("/skin_change", "99999"));
    CHECK(fh.chatPosts.back().find("99999") != std::string::npos);
    fh.nextSetRc = WS_OK;

    // Host error on player_skin_get during /skin_return
    fh.nextGetRc = WS_ERR_STATE;
    REQUIRE(fh.TriggerRawCommand("/skin_return"));
    CHECK(fh.chatPosts.back().find("недоступна") != std::string::npos);
    fh.nextGetRc = WS_OK;

    plugin.Shutdown();
    CHECK(fh.skinResetCalls >= 3);
}
