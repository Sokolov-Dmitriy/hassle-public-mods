#include "plugin/skin_changer_plugin.hpp"

#include "rh_workshop_sdk.hpp"

namespace {

wsskin::SkinChangerPlugin g_plugin;

} // namespace

extern "C" __declspec(dllexport) uint32_t WorkshopPluginInit(const WsHostV1* rawHost)
{
    return g_plugin.Init(ws::Host(rawHost));
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    g_plugin.Shutdown();
}
