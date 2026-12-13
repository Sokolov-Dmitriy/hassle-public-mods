#pragma once
// Жизненный цикл и обработчики команд мода sokolovds.skin-changer.
#include <cstdint>
#include <string_view>

#include "rh_workshop_sdk.hpp"

namespace wsskin {

class SkinChangerPlugin {
public:
    uint32_t Init(ws::Host host);
    void Shutdown();

private:
    void PostChat(std::string_view msg) const;
    void ReturnOriginalSkin() const;
    void OnSkinChangeCmd(std::string_view args) const;
    void OnSkinReturnCmd() const;

    ws::Host host_;
    ws::Scope scope_;
};

} // namespace wsskin
