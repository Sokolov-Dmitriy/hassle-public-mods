#include "runtime/script_queue.hpp"

#include <utility>

namespace oldcars {

void ScriptQueue::Configure(ws::Host host, std::string pageId)
{
    StopTimer();
    std::lock_guard<std::mutex> lk(mu_);
    host_ = host;
    pageId_ = std::move(pageId);
    pageRegistered_ = false;
    timerStarting_ = false;
    queue_.clear();
}

void ScriptQueue::SetPageRegistered(bool registered)
{
    std::lock_guard<std::mutex> lk(mu_);
    pageRegistered_ = registered;
}

void ScriptQueue::Clear()
{
    std::lock_guard<std::mutex> lk(mu_);
    queue_.clear();
}

void ScriptQueue::Enqueue(std::vector<std::string> scripts, bool flushNow)
{
    if (scripts.empty()) return;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid()) return;
        for (auto& s : scripts) {
            if (!s.empty()) {
                queue_.push_back(std::move(s));
            }
        }
    }
    if (flushNow) {
        Flush();
    }
}

void ScriptQueue::StopTimer()
{
    ws::Subscription oldSub;
    {
        std::lock_guard<std::mutex> lk(mu_);
        oldSub = std::move(timerSub_);
    }
    oldSub.reset();
}

void ScriptQueue::EnsureTimer()
{
    ws::Host hostCopy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid() || timerSub_.active() || timerStarting_ || queue_.empty() || !pageRegistered_) {
            return;
        }
        timerStarting_ = true;
        hostCopy = host_;
    }

    ws::Subscription newSub = hostCopy.task_timer(kEvalTimerMs, [this]() { Flush(); });

    ws::Subscription dropSub;
    {
        std::lock_guard<std::mutex> lk(mu_);
        timerStarting_ = false;
        if (newSub.active()) {
            if (!host_.valid() || !pageRegistered_ || queue_.empty() || timerSub_.active()) {
                dropSub = std::move(newSub);
            } else {
                timerSub_ = std::move(newSub);
            }
        }
    }
    dropSub.reset();
}

void ScriptQueue::Flush()
{
    ws::Host hostCopy;
    std::string pageIdCopy;
    std::deque<std::string> batch;
    bool pageReady = false;
    bool emptyAfterPop = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hostCopy = host_;
        pageIdCopy = pageId_;
        pageReady = pageRegistered_ && hostCopy.valid();
        if (!pageReady || queue_.empty()) {
            emptyAfterPop = true;
        } else {
            while (!queue_.empty() && batch.size() < kEvalBatchLimit) {
                batch.push_back(std::move(queue_.front()));
                queue_.pop_front();
            }
        }
    }
    if (!pageReady || emptyAfterPop) {
        StopTimer();
        return;
    }

    while (!batch.empty()) {
        std::string script = std::move(batch.front());
        batch.pop_front();
        const uint32_t rc = hostCopy.ui_page_eval(pageIdCopy, script);
        if (rc != WS_OK) {
            {
                std::lock_guard<std::mutex> lk(mu_);
                while (!batch.empty()) {
                    queue_.push_front(std::move(batch.back()));
                    batch.pop_back();
                }
                queue_.push_front(std::move(script));
            }
            EnsureTimer();
            return;
        }
    }

    bool more = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        more = !queue_.empty();
    }
    if (more) {
        EnsureTimer();
    } else {
        StopTimer();
    }
}

void ScriptQueue::Reset()
{
    StopTimer();
    std::lock_guard<std::mutex> lk(mu_);
    host_ = ws::Host{};
    pageRegistered_ = false;
    timerStarting_ = false;
    queue_.clear();
}

size_t ScriptQueue::PendingCount() const
{
    std::lock_guard<std::mutex> lk(mu_);
    return queue_.size();
}

} // namespace oldcars
