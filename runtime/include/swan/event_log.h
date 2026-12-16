#ifndef SWAN_EVENT_LOG_H
#define SWAN_EVENT_LOG_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Swan's packed event stream is a byte-contiguous sequence with no alignment
 * padding. Multi-byte integers are encoded little-endian.
 *
 * EMPTY:  [tag]
 * WORD:   [tag][u32 id][u8 byte_length][UTF-8 bytes]
 * MOVE:   [tag][i32 x][i32 y]
 * SAY:    [tag][u8 byte_length][UTF-8 bytes]
 * TICK:   [tag][u32 tick]
 * QUIT:   [tag]
 */
typedef enum SwanEventTag {
    SWAN_EVENT_EMPTY = 0,
    SWAN_EVENT_WORD = 1,
    SWAN_EVENT_MOVE = 2,
    SWAN_EVENT_SAY = 3,
    SWAN_EVENT_TICK = 4,
    SWAN_EVENT_QUIT = 5
} SwanEventTag;

typedef struct SwanEventLog {
    uint8_t *data;
    size_t size;
    size_t capacity;
} SwanEventLog;

typedef struct SwanEventView {
    SwanEventTag tag;
    uint32_t id;
    int32_t x;
    int32_t y;
    uint32_t tick;
    const uint8_t *text;
    uint8_t text_length;
} SwanEventView;

typedef struct SwanEventIterator {
    const uint8_t *data;
    size_t size;
    size_t offset;
} SwanEventIterator;

/* The caller owns storage and must keep it alive for the log's lifetime.
 * Append returns 0 on success and -1 for invalid input or insufficient space. */
void swan_event_log_init(SwanEventLog *log, uint8_t *storage, size_t capacity);
void swan_event_log_clear(SwanEventLog *log);
int swan_event_log_append_empty(SwanEventLog *log);
int swan_event_log_append_word(SwanEventLog *log, uint32_t id,
                               const char *text, size_t length);
int swan_event_log_append_move(SwanEventLog *log, int32_t x, int32_t y);
int swan_event_log_append_say(SwanEventLog *log, const char *text, size_t length);
int swan_event_log_append_tick(SwanEventLog *log, uint32_t tick);
int swan_event_log_append_quit(SwanEventLog *log);
/* Validate and append a complete encoded event batch atomically. No bytes are
 * appended if the input is malformed or the destination has insufficient space. */
int swan_event_log_append_batch(SwanEventLog *log, const uint8_t *events, size_t length);

void swan_event_iterator_init(SwanEventIterator *iterator, const uint8_t *data,
                              size_t size);
/* Returns 1 for an event, 0 at end, and -1 for a malformed/truncated stream. */
int swan_event_iterator_next(SwanEventIterator *iterator, SwanEventView *event);
/* Decode up to capacity events. Returns 1 when events were produced, 0
 * when no event was produced (end of stream or zero capacity), and -1 for
 * invalid input or malformed data. On error the iterator is unchanged and
 * count is zero; returned text views point into the original byte stream. */
int swan_event_iterator_next_batch(SwanEventIterator *iterator,
                                   SwanEventView *events, size_t capacity,
                                   size_t *count);

#ifdef __cplusplus
}
#endif
#endif
