#include "swan/runtime.h"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <limits>
#include <mutex>
#include <new>

struct SwanRuntimeChannel {
    explicit SwanRuntimeChannel(std::size_t limit) : capacity(limit) {}
    const std::size_t capacity;
    mutable std::mutex mutex;
    std::condition_variable readable;
    std::condition_variable writable;
    std::deque<void*> messages;
    bool closed{false};
};

namespace {
struct ContextTaskGuard {
    explicit ContextTaskGuard(SwanRuntimeContext* value) : context(value) {
        active = !context || swan_runtime_task_enter(context);
    }
    ~ContextTaskGuard() {
        if (context && active) swan_runtime_task_leave(context);
    }
    SwanRuntimeContext* context;
    bool active{false};
};

uint64_t channelNow(SwanRuntimeContext* context) {
    return swan_runtime_now_ns(context);
}

bool expired(SwanRuntimeContext* context, uint64_t start, uint64_t timeout) {
    if (!timeout) return false;
    const uint64_t now = channelNow(context);
    return now >= start && now - start >= timeout;
}

void setChannelTimeout(SwanRuntimeContext* context, const char* message) {
    if (context)
        swan_runtime_set_error(context, SWAN_RUNTIME_ERROR_TIMEOUT, message, 0, 0);
}
}

extern "C" SwanRuntimeChannel* swan_runtime_channel_create(uint64_t capacity) {
    if (!capacity || capacity > static_cast<uint64_t>(std::numeric_limits<std::size_t>::max()))
        return nullptr;
    return new (std::nothrow) SwanRuntimeChannel(static_cast<std::size_t>(capacity));
}

extern "C" void swan_runtime_channel_close(SwanRuntimeChannel* channel) {
    if (!channel) return;
    {
        std::lock_guard<std::mutex> lock(channel->mutex);
        channel->closed = true;
    }
    channel->readable.notify_all();
    channel->writable.notify_all();
}

extern "C" void swan_runtime_channel_destroy(SwanRuntimeChannel* channel) {
    if (!channel) return;
    swan_runtime_channel_close(channel);
    delete channel;
}

extern "C" int32_t swan_runtime_channel_send(SwanRuntimeContext* context,
    SwanRuntimeChannel* channel, void* message, uint64_t timeoutNs) {
    if (!channel || !message) return 0;
    ContextTaskGuard task(context);
    if (!task.active || (context && !swan_runtime_check(context))) return 0;
    const uint64_t started = channelNow(context);
    std::unique_lock<std::mutex> lock(channel->mutex);
    while (!channel->closed && channel->messages.size() >= channel->capacity) {
        if (context && !swan_runtime_check(context)) return 0;
        if (expired(context, started, timeoutNs)) {
            lock.unlock();
            setChannelTimeout(context, "Runtime channel send timed out");
            return 0;
        }
        channel->writable.wait_for(lock, std::chrono::milliseconds(1));
    }
    if (channel->closed || (context && !swan_runtime_check(context))) return 0;
    try {
        channel->messages.push_back(message);
    } catch (...) {
        lock.unlock();
        if (context)
            swan_runtime_set_error(context, SWAN_RUNTIME_ERROR_HOST,
                                   "Unable to enqueue channel message", 0, 0);
        return 0;
    }
    lock.unlock();
    channel->readable.notify_one();
    return 1;
}

extern "C" int32_t swan_runtime_channel_receive(SwanRuntimeContext* context,
    SwanRuntimeChannel* channel, void** message, uint64_t timeoutNs) {
    if (!channel || !message) return 0;
    ContextTaskGuard task(context);
    if (!task.active || (context && !swan_runtime_check(context))) return 0;
    const uint64_t started = channelNow(context);
    std::unique_lock<std::mutex> lock(channel->mutex);
    while (channel->messages.empty() && !channel->closed) {
        if (context && !swan_runtime_check(context)) return 0;
        if (expired(context, started, timeoutNs)) {
            lock.unlock();
            setChannelTimeout(context, "Runtime channel receive timed out");
            return 0;
        }
        channel->readable.wait_for(lock, std::chrono::milliseconds(1));
    }
    if (channel->messages.empty()) return 0;
    *message = channel->messages.front();
    channel->messages.pop_front();
    lock.unlock();
    channel->writable.notify_one();
    return 1;
}

extern "C" uint64_t swan_runtime_channel_size(SwanRuntimeChannel* channel) {
    if (!channel) return 0;
    std::lock_guard<std::mutex> lock(channel->mutex);
    return static_cast<uint64_t>(channel->messages.size());
}
