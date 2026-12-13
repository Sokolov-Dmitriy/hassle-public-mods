#include <doctest/doctest.h>

#include "core/skin_commands.hpp"

TEST_CASE("ParseSkinChangeArgs handles empty and whitespace as return")
{
    const auto r1 = wsskin::ParseSkinChangeArgs("");
    CHECK(r1.action == wsskin::CommandAction::ReturnOriginal);
    CHECK(r1.skinId == 0);

    const auto r2 = wsskin::ParseSkinChangeArgs("   \t\r\n  ");
    CHECK(r2.action == wsskin::CommandAction::ReturnOriginal);
    CHECK(r2.skinId == 0);
}

TEST_CASE("ParseSkinChangeArgs parses valid positive integer IDs")
{
    const auto r1 = wsskin::ParseSkinChangeArgs("1");
    CHECK(r1.action == wsskin::CommandAction::SetSkin);
    CHECK(r1.skinId == 1);

    const auto r2 = wsskin::ParseSkinChangeArgs("70");
    CHECK(r2.action == wsskin::CommandAction::SetSkin);
    CHECK(r2.skinId == 70);

    const auto r3 = wsskin::ParseSkinChangeArgs("  299  ");
    CHECK(r3.action == wsskin::CommandAction::SetSkin);
    CHECK(r3.skinId == 299);

    const auto r4 = wsskin::ParseSkinChangeArgs("15000");
    CHECK(r4.action == wsskin::CommandAction::SetSkin);
    CHECK(r4.skinId == 15000);

    const auto r5 = wsskin::ParseSkinChangeArgs("2147483647");
    CHECK(r5.action == wsskin::CommandAction::SetSkin);
    CHECK(r5.skinId == 2147483647);
}

TEST_CASE("ParseSkinChangeArgs rejects invalid arguments")
{
    CHECK(wsskin::ParseSkinChangeArgs("0").action == wsskin::CommandAction::InvalidArgs);
    CHECK(wsskin::ParseSkinChangeArgs("000").action == wsskin::CommandAction::InvalidArgs);
    CHECK(wsskin::ParseSkinChangeArgs("-1").action == wsskin::CommandAction::InvalidArgs);
    CHECK(wsskin::ParseSkinChangeArgs("+70").action == wsskin::CommandAction::InvalidArgs);
    CHECK(wsskin::ParseSkinChangeArgs("abc").action == wsskin::CommandAction::InvalidArgs);
    CHECK(wsskin::ParseSkinChangeArgs("70 80").action == wsskin::CommandAction::InvalidArgs);
    CHECK(wsskin::ParseSkinChangeArgs("70abc").action == wsskin::CommandAction::InvalidArgs);
    CHECK(wsskin::ParseSkinChangeArgs("2147483648").action == wsskin::CommandAction::InvalidArgs);
    CHECK(wsskin::ParseSkinChangeArgs("99999999999").action == wsskin::CommandAction::InvalidArgs);
}

TEST_CASE("Message formatters cover all status and error codes")
{
    CHECK(wsskin::FormatSkinChanged(70, 299).find("70") != std::string::npos);
    CHECK(wsskin::FormatSkinChanged(70, 299).find("299") != std::string::npos);
    CHECK(wsskin::FormatSkinChanged(70, 0).find("70") != std::string::npos);
    CHECK(wsskin::FormatSkinReturned(299).find("299") != std::string::npos);
    CHECK(wsskin::FormatSkinReturned(0).find("исходный") != std::string::npos);
    CHECK(wsskin::FormatAlreadyOriginal(299).find("299") != std::string::npos);
    CHECK(wsskin::FormatAlreadyOriginal(0).find("исходный") != std::string::npos);
    CHECK(wsskin::FormatInvalidUsage().find("/skin_change") != std::string::npos);
    CHECK(wsskin::FormatInvalidUsage().find("/skin_return") != std::string::npos);
    CHECK(wsskin::FormatHostError(WS_ERR_NOT_FOUND, 12345).find("12345") != std::string::npos);
    CHECK(wsskin::FormatHostError(WS_ERR_NOT_FOUND, 0).find("не найден") != std::string::npos);
    CHECK(wsskin::FormatHostError(WS_ERR_ARGUMENT).find("> 0") != std::string::npos);
    CHECK(wsskin::FormatHostError(WS_ERR_DENIED).find("player_skin") != std::string::npos);
    CHECK(wsskin::FormatHostError(WS_ERR_STATE).find("недоступна") != std::string::npos);
    CHECK(wsskin::FormatHostError(WS_ERR_UNSUPPORTED).find("Workshop") != std::string::npos);
    CHECK(wsskin::FormatHostError(999u).find("999") != std::string::npos);
}
