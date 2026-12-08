#pragma once
// Потоковая передача Base64-атласов превью в Gameface UI с retry-таймером.
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>

#include "rh_workshop_sdk.hpp"

namespace wsguns {

class AtlasStreamer {
public:
    static constexpr uint32_t kRetryIntervalMs = 1000u;

    enum class SendState {
        NotQueued = 0,
        Queued = 1,
        Sent = 2,
    };

    void Configure(ws::Host host, std::string pageId, std::function<void()> onDrained);
    void SetOpen(bool open);
    void InvalidateAll();
    void Reset();

    void QueueIfNeeded(const std::string& chB64, const std::string& snB64, const std::string& skB64);
    void Flush();

    bool HasPending() const;
    SendState StateOf(char kind) const;

private:
    struct QueuedChunk {
        char kind = 0; // 'c', 's', 'k'
        bool isLast = false;
        std::string script;
    };

    void ResetQueuedLocked();
    void StopTimer();

    mutable std::mutex mu_;
    ws::Host host_;
    std::string pageId_;
    std::function<void()> onDrained_;
    bool open_ = false;
    SendState chState_ = SendState::NotQueued;
    SendState snState_ = SendState::NotQueued;
    SendState skState_ = SendState::NotQueued;
    bool timerStarting_ = false;
    ws::Subscription timerSub_;
    std::deque<QueuedChunk> pending_;
};

} // namespace wsguns
