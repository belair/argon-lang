#include "swan/event_log.h"

#include <string.h>

namespace {
void writeU32(uint8_t *out, uint32_t value) {
    out[0] = static_cast<uint8_t>(value);
    out[1] = static_cast<uint8_t>(value >> 8);
    out[2] = static_cast<uint8_t>(value >> 16);
    out[3] = static_cast<uint8_t>(value >> 24);
}
uint32_t readU32(const uint8_t *in) {
    return static_cast<uint32_t>(in[0]) |
           (static_cast<uint32_t>(in[1]) << 8) |
           (static_cast<uint32_t>(in[2]) << 16) |
           (static_cast<uint32_t>(in[3]) << 24);
}
int reserve(SwanEventLog *log, size_t amount) {
    if (!log || (!log->data && log->capacity != 0) ||
        amount > log->capacity - (log->size <= log->capacity ? log->size : log->capacity))
        return -1;
    return 0;
}
int appendTag(SwanEventLog *log, SwanEventTag tag, size_t payload) {
    if (!log || log->size > log->capacity || reserve(log, payload + 1) != 0)
        return -1;
    log->data[log->size++] = static_cast<uint8_t>(tag);
    return 0;
}
}

extern "C" {
void swan_event_log_init(SwanEventLog *log, uint8_t *storage, size_t capacity) {
    if (!log) return;
    log->data = storage;
    log->size = 0;
    log->capacity = capacity;
}
void swan_event_log_clear(SwanEventLog *log) {
    if (log) log->size = 0;
}
int swan_event_log_append_empty(SwanEventLog *log) {
    return appendTag(log, SWAN_EVENT_EMPTY, 0);
}
int swan_event_log_append_word(SwanEventLog *log, uint32_t id,
                               const char *text, size_t length) {
    if (length > UINT8_MAX || (length && !text) ||
        appendTag(log, SWAN_EVENT_WORD, 5 + length) != 0) return -1;
    writeU32(log->data + log->size, id);
    log->size += 4;
    log->data[log->size++] = static_cast<uint8_t>(length);
    if (length) { memcpy(log->data + log->size, text, length); log->size += length; }
    return 0;
}
int swan_event_log_append_move(SwanEventLog *log, int32_t x, int32_t y) {
    if (appendTag(log, SWAN_EVENT_MOVE, 8) != 0) return -1;
    writeU32(log->data + log->size, static_cast<uint32_t>(x)); log->size += 4;
    writeU32(log->data + log->size, static_cast<uint32_t>(y)); log->size += 4;
    return 0;
}
int swan_event_log_append_say(SwanEventLog *log, const char *text, size_t length) {
    if (length > UINT8_MAX || (length && !text) ||
        appendTag(log, SWAN_EVENT_SAY, 1 + length) != 0) return -1;
    log->data[log->size++] = static_cast<uint8_t>(length);
    if (length) { memcpy(log->data + log->size, text, length); log->size += length; }
    return 0;
}
int swan_event_log_append_tick(SwanEventLog *log, uint32_t tick) {
    if (appendTag(log, SWAN_EVENT_TICK, 4) != 0) return -1;
    writeU32(log->data + log->size, tick); log->size += 4;
    return 0;
}
int swan_event_log_append_quit(SwanEventLog *log) {
    return appendTag(log, SWAN_EVENT_QUIT, 0);
}
int swan_event_log_append_batch(SwanEventLog *log, const uint8_t *events,
                                size_t length) {
    if (!log || (length && (!events || !log->data)) ||
        log->size > log->capacity ||
        length > log->capacity - log->size)
        return -1;

    // Validate the entire input before touching the destination. This keeps
    // malformed batches and capacity failures atomic from the caller's view.
    SwanEventIterator validator{};
    SwanEventView event{};
    swan_event_iterator_init(&validator, events, length);
    for (;;) {
        const int status = swan_event_iterator_next(&validator, &event);
        if (status == 0) break;
        if (status < 0) return -1;
    }

    if (length)
        memmove(log->data + log->size, events, length);
    log->size += length;
    return 0;
}
void swan_event_iterator_init(SwanEventIterator *it, const uint8_t *data, size_t size) {
    if (!it) return;
    it->data = data; it->size = size; it->offset = 0;
}
int swan_event_iterator_next(SwanEventIterator *it, SwanEventView *event) {
    if (!it || !event || (!it->data && it->size)) return -1;
    if (it->offset == it->size) return 0;
    if (it->offset > it->size) return -1;
    const size_t start = it->offset;
    const uint8_t tag = it->data[it->offset++];
    *event = SwanEventView{};
    event->tag = static_cast<SwanEventTag>(tag);
    size_t need = 0;
    switch (tag) {
    case SWAN_EVENT_EMPTY:
    case SWAN_EVENT_QUIT: need = 0; break;
    case SWAN_EVENT_WORD:
        if (it->size - it->offset < 5) { it->offset = start; return -1; }
        event->id = readU32(it->data + it->offset); it->offset += 4;
        event->text_length = it->data[it->offset++];
        need = event->text_length;
        break;
    case SWAN_EVENT_MOVE:
        need = 8;
        if (it->size - it->offset < need) { it->offset = start; return -1; }
        event->x = static_cast<int32_t>(readU32(it->data + it->offset));
        event->y = static_cast<int32_t>(readU32(it->data + it->offset + 4));
        break;
    case SWAN_EVENT_SAY:
        if (it->offset == it->size) { it->offset = start; return -1; }
        event->text_length = it->data[it->offset++];
        need = event->text_length;
        break;
    case SWAN_EVENT_TICK:
        need = 4;
        if (it->size - it->offset < need) { it->offset = start; return -1; }
        event->tick = readU32(it->data + it->offset);
        break;
    default: it->offset = start; return -1;
    }
    if (it->size - it->offset < need) { it->offset = start; return -1; }
    if (tag == SWAN_EVENT_WORD || tag == SWAN_EVENT_SAY)
        event->text = it->data + it->offset;
    it->offset += need;
    return 1;
}
int swan_event_iterator_next_batch(SwanEventIterator *iterator,
                                   SwanEventView *events, size_t capacity,
                                   size_t *count) {
    if (!count) return -1;
    *count = 0;
    if (!iterator || (capacity && !events)) return -1;
    if (!capacity) return 0;

    SwanEventIterator candidate = *iterator;
    size_t produced = 0;
    while (produced < capacity) {
        const int status = swan_event_iterator_next(
            &candidate, &events[produced]);
        if (status < 0) return -1;
        if (status == 0) break;
        ++produced;
    }
    if (!produced) return 0;
    *iterator = candidate;
    *count = produced;
    return 1;
}
}
