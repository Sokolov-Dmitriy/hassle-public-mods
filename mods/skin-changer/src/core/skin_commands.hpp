#pragma once
// Чистая логика разбора команд и сообщений чата для sokolovds.skin-changer (без WinAPI).
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include "rh_workshop_sdk.hpp"

namespace wsskin {

enum class CommandAction {
    ReturnOriginal = 0,
    SetSkin = 1,
    InvalidArgs = 2
};

struct ParsedSkinCommand {
    CommandAction action = CommandAction::InvalidArgs;
    int32_t skinId = 0;
};

inline std::string_view TrimAsciiWs(std::string_view sv)
{
    while (!sv.empty()) {
        const char c = sv.front();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') sv.remove_prefix(1);
        else break;
    }
    while (!sv.empty()) {
        const char c = sv.back();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') sv.remove_suffix(1);
        else break;
    }
    return sv;
}

inline ParsedSkinCommand ParseSkinChangeArgs(std::string_view rawArgs)
{
    const std::string_view s = TrimAsciiWs(rawArgs);
    if (s.empty()) {
        return {CommandAction::ReturnOriginal, 0};
    }

    uint64_t acc = 0;
    constexpr uint64_t kMaxI32 = static_cast<uint64_t>((std::numeric_limits<int32_t>::max)());
    for (char c : s) {
        if (c < '0' || c > '9') {
            return {CommandAction::InvalidArgs, 0};
        }
        acc = acc * 10ull + static_cast<uint64_t>(c - '0');
        if (acc > kMaxI32) {
            return {CommandAction::InvalidArgs, 0};
        }
    }
    if (acc == 0) {
        return {CommandAction::InvalidArgs, 0};
    }
    return {CommandAction::SetSkin, static_cast<int32_t>(acc)};
}

inline std::string FormatSkinChanged(int32_t newSkinId, int32_t origSkinId)
{
    if (origSkinId > 0) {
        return "[Skin Changer] Скин изменён на ID " + std::to_string(newSkinId) +
               " (исходный: " + std::to_string(origSkinId) + "). Возврат: /skin_return";
    }
    return "[Skin Changer] Скин изменён на ID " + std::to_string(newSkinId) +
           ". Возврат: /skin_return";
}

inline std::string FormatSkinReturned(int32_t origSkinId)
{
    if (origSkinId > 0) {
        return "[Skin Changer] Возвращён исходный скин (ID " + std::to_string(origSkinId) + ").";
    }
    return "[Skin Changer] Возвращён исходный скин.";
}

inline std::string FormatAlreadyOriginal(int32_t currentSkinId)
{
    if (currentSkinId > 0) {
        return "[Skin Changer] Сейчас уже используется исходный скин (ID " +
               std::to_string(currentSkinId) + ").";
    }
    return "[Skin Changer] Сейчас уже используется исходный скин.";
}

inline std::string FormatInvalidUsage()
{
    return "[Skin Changer] Использование: /skin_change [id] или /skin_return для возврата исходного скина.";
}

inline std::string FormatHostError(uint32_t rc, int32_t requestedSkinId = 0)
{
    switch (rc) {
        case WS_ERR_NOT_FOUND:
            if (requestedSkinId > 0) {
                return "[Skin Changer] Скин с ID " + std::to_string(requestedSkinId) + " не найден в базе игры.";
            }
            return "[Skin Changer] Указанный скин не найден в базе игры.";
        case WS_ERR_ARGUMENT:
            return "[Skin Changer] Некорректный ID скина (нужно целое число > 0).";
        case WS_ERR_DENIED:
            return "[Skin Changer] Нет разрешения player_skin в манифесте плагина.";
        case WS_ERR_STATE:
            return "[Skin Changer] Смена скина сейчас недоступна (персонаж не в игре или функция отключена).";
        case WS_ERR_UNSUPPORTED:
            return "[Skin Changer] Требуется обновление Hassle Workshop.";
        default:
            return "[Skin Changer] Не удалось выполнить операцию (код " + std::to_string(rc) + ").";
    }
}

} // namespace wsskin
