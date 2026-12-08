#pragma once
// Жизненный цикл и управление оверлеем очереди для sokolovds.minigames.
#include <cstdint>
#include <mutex>
#include <string_view>

#include "core/queue_dino.hpp"
#include "rh_workshop_sdk.hpp"

namespace wsminigames {

class MinigamesPlugin {
public:
    uint32_t Init(ws::Host host);
    void Shutdown();

private:
    void SetOverlayInteractive(bool interactive);
    void MountAndInitOverlay();
    void EnsureMountedAndEval(std::string_view script);
    void HandleLeaveQueue();

    void SetEnabledPref(bool enabled);
    void SetThresholdPref(double rawVal);
    void TogglePreview();

    void OnSettingsEvent(std::string_view controlId, double value);
    void OnChatLine(std::string_view line);
    void OnPageEvent(std::string_view pageId, std::string_view event);
    void OnLifecycleEvent(uint32_t event, std::string_view payload);

    ws::Host host_;
    ws::Scope scope_;
    mutable std::mutex mu_;
    QueueDinoState state_;
    bool enabled_ = kDefaultEnabled;
    int threshold_ = kDefaultThreshold;
    bool pageRegistered_ = false;
    bool pageShown_ = false;
    bool interactive_ = false;
};

} // namespace wsminigames
