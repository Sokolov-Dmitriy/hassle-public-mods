#include "runtime/atlas_streamer.hpp"

#include "core/ui_scripts.hpp"

#include <utility>
#include <vector>

namespace wsguns {

void AtlasStreamer::Configure(ws::Host host, std::string pageId, std::function<void()> onDrained)
{
    StopTimer();
    std::lock_guard<std::mutex> lk(mu_);
    host_ = host;
    pageId_ = std::move(pageId);
    onDrained_ = std::move(onDrained);
    open_ = false;
    chState_ = SendState::NotQueued;
    snState_ = SendState::NotQueued;
    skState_ = SendState::NotQueued;
    timerStarting_ = false;
    pending_.clear();
}

void AtlasStreamer::ResetQueuedLocked()
{
    pending_.clear();
    if (chState_ == SendState::Queued) chState_ = SendState::NotQueued;
    if (snState_ == SendState::Queued) snState_ = SendState::NotQueued;
    if (skState_ == SendState::Queued) skState_ = SendState::NotQueued;
}

void AtlasStreamer::StopTimer()
{
    ws::Subscription oldSub;
    {
        std::lock_guard<std::mutex> lk(mu_);
        oldSub = std::move(timerSub_);
    }
    oldSub.reset();
}

void AtlasStreamer::SetOpen(bool open)
{
    if (!open) {
        StopTimer();
    }
    std::lock_guard<std::mutex> lk(mu_);
    open_ = open;
    ResetQueuedLocked();
}

void AtlasStreamer::InvalidateAll()
{
    StopTimer();
    std::lock_guard<std::mutex> lk(mu_);
    chState_ = SendState::NotQueued;
    snState_ = SendState::NotQueued;
    skState_ = SendState::NotQueued;
    pending_.clear();
}

void AtlasStreamer::Reset()
{
    StopTimer();
    std::lock_guard<std::mutex> lk(mu_);
    host_ = ws::Host{};
    onDrained_ = nullptr;
    open_ = false;
    chState_ = SendState::NotQueued;
    snState_ = SendState::NotQueued;
    skState_ = SendState::NotQueued;
    timerStarting_ = false;
    pending_.clear();
}

void AtlasStreamer::QueueIfNeeded(const std::string& chB64,
                                  const std::string& snB64,
                                  const std::string& skB64)
{
    bool hasWork = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!host_.valid() || !open_) return;

        auto enqueue = [&](SendState& st, std::string_view kindStr, char kindChar, const std::string& b64) {
            if (st != SendState::NotQueued || b64.empty()) return;
            auto chunks = BuildAtlasChunkScripts(kindStr, b64);
            for (size_t i = 0; i < chunks.size(); ++i) {
                pending_.push_back(QueuedChunk{kindChar, (i + 1u == chunks.size()), std::move(chunks[i])});
            }
            if (!chunks.empty()) {
                st = SendState::Queued;
            }
        };

        enqueue(chState_, "ch", 'c', chB64);
        enqueue(snState_, "sn", 's', snB64);
        enqueue(skState_, "sk", 'k', skB64);
        hasWork = !pending_.empty();
    }
    if (hasWork) {
        Flush();
    }
}

void AtlasStreamer::Flush()
{
    ws::Host hostCopy;
    std::string pageIdCopy;
    std::function<void()> onDrainedCopy;
    std::deque<QueuedChunk> batch;
    {
        std::lock_guard<std::mutex> lk(mu_);
        hostCopy = host_;
        pageIdCopy = pageId_;
        onDrainedCopy = onDrained_;
        if (!hostCopy.valid() || !open_ || pending_.empty()) {
            if (!open_) ResetQueuedLocked();
        } else {
            batch.swap(pending_);
        }
    }

    if (batch.empty()) {
        StopTimer();
        return;
    }

    bool sentChDone = false;
    bool sentSnDone = false;
    bool sentSkDone = false;
    bool needRetryTimer = false;

    while (!batch.empty()) {
        QueuedChunk chunk = std::move(batch.front());
        batch.pop_front();
        const uint32_t rc = hostCopy.ui_page_eval(pageIdCopy, chunk.script);
        if (rc != WS_OK) {
            bool closed = false;
            {
                std::lock_guard<std::mutex> lk(mu_);
                if (!open_ || !host_.valid()) {
                    ResetQueuedLocked();
                    closed = true;
                } else {
                    batch.push_front(std::move(chunk));
                    while (!batch.empty()) {
                        pending_.push_front(std::move(batch.back()));
                        batch.pop_back();
                    }
                    if (!timerSub_.active() && !timerStarting_) {
                        timerStarting_ = true;
                        needRetryTimer = true;
                    }
                }
            }
            if (closed) {
                StopTimer();
            } else if (needRetryTimer) {
                ws::Subscription newSub = hostCopy.task_timer(kRetryIntervalMs, [this]() { Flush(); });
                ws::Subscription dropSub;
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    timerStarting_ = false;
                    if (newSub.active()) {
                        if (!open_ || !host_.valid() || pending_.empty() || timerSub_.active()) {
                            dropSub = std::move(newSub);
                        } else {
                            timerSub_ = std::move(newSub);
                        }
                    }
                }
                dropSub.reset();
            }
            return;
        }

        if (chunk.isLast) {
            std::lock_guard<std::mutex> lk(mu_);
            if (chunk.kind == 'c') {
                chState_ = SendState::Sent;
                sentChDone = true;
            } else if (chunk.kind == 's') {
                snState_ = SendState::Sent;
                sentSnDone = true;
            } else if (chunk.kind == 'k') {
                skState_ = SendState::Sent;
                sentSkDone = true;
            }
        }
    }

    if (sentChDone) hostCopy.log_info("sokolovds.gun-pack: atlas_crosshairs sent to UI");
    if (sentSnDone) hostCopy.log_info("sokolovds.gun-pack: atlas_sniper sent to UI");
    if (sentSkDone) hostCopy.log_info("sokolovds.gun-pack: atlas_skins sent to UI");

    bool emptyAfter = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        emptyAfter = pending_.empty();
    }

    if (emptyAfter) {
        StopTimer();
        if (onDrainedCopy) {
            onDrainedCopy();
        }
    }
}

bool AtlasStreamer::HasPending() const
{
    std::lock_guard<std::mutex> lk(mu_);
    return !pending_.empty();
}

AtlasStreamer::SendState AtlasStreamer::StateOf(char kind) const
{
    std::lock_guard<std::mutex> lk(mu_);
    if (kind == 'c') return chState_;
    if (kind == 's') return snState_;
    if (kind == 'k') return skState_;
    return SendState::NotQueued;
}

} // namespace wsguns
