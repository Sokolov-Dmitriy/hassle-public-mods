#pragma once
// Потокобезопасная очередь отправки JS-скриптов в ui_page_eval с retry-таймером.
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include "rh_workshop_sdk.hpp"

namespace oldcars {

class ScriptQueue {
public:
    static constexpr uint32_t kEvalTimerMs = 1000u;
    static constexpr size_t kEvalBatchLimit = 24u;

    void Configure(ws::Host host, std::string pageId);
    void SetPageRegistered(bool registered);
    void Clear();
    void Enqueue(std::vector<std::string> scripts, bool flushNow = true);
    void Flush();
    void Reset();

    size_t PendingCount() const;

private:
    void EnsureTimer();
    void StopTimer();

    mutable std::mutex mu_;
    ws::Host host_;
    std::string pageId_;
    bool pageRegistered_ = false;
    bool timerStarting_ = false;
    ws::Subscription timerSub_;
    std::deque<std::string> queue_;
};

} // namespace oldcars
