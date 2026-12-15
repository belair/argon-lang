#include "swan/event_log.h"

#include <cassert>
#include <cstdint>
#include <cstring>

int main() {
    uint8_t bytes[128]{};
    SwanEventLog log{};
    swan_event_log_init(&log, bytes, sizeof(bytes));

    assert(swan_event_log_append_empty(&log) == 0);
    assert(log.size == 1 && bytes[0] == SWAN_EVENT_EMPTY);
    assert(swan_event_log_append_word(&log, 0x12345678u, "A", 1) == 0);
    assert(log.size == 8);
    assert(bytes[1] == SWAN_EVENT_WORD);
    assert(bytes[2] == 0x78 && bytes[3] == 0x56 && bytes[4] == 0x34 && bytes[5] == 0x12);
    assert(bytes[6] == 1 && bytes[7] == 'A');
    assert(swan_event_log_append_move(&log, -2, 300) == 0);
    assert(swan_event_log_append_say(&log, "ok", 2) == 0);
    assert(swan_event_log_append_tick(&log, 42) == 0);
    assert(swan_event_log_append_quit(&log) == 0);

    SwanEventIterator it{};
    SwanEventView event{};
    swan_event_iterator_init(&it, bytes, log.size);
    assert(swan_event_iterator_next(&it, &event) == 1 && event.tag == SWAN_EVENT_EMPTY);
    assert(swan_event_iterator_next(&it, &event) == 1 && event.tag == SWAN_EVENT_WORD);
    assert(event.id == 0x12345678u && event.text_length == 1 && event.text[0] == 'A');
    assert(swan_event_iterator_next(&it, &event) == 1 && event.tag == SWAN_EVENT_MOVE);
    assert(event.x == -2 && event.y == 300);
    assert(swan_event_iterator_next(&it, &event) == 1 && event.tag == SWAN_EVENT_SAY);
    assert(event.text_length == 2 && std::memcmp(event.text, "ok", 2) == 0);
    assert(swan_event_iterator_next(&it, &event) == 1 && event.tag == SWAN_EVENT_TICK && event.tick == 42);
    assert(swan_event_iterator_next(&it, &event) == 1 && event.tag == SWAN_EVENT_QUIT);
    assert(swan_event_iterator_next(&it, &event) == 0);

    SwanEventIterator truncated{};
    swan_event_iterator_init(&truncated, bytes + 1, 6);
    assert(swan_event_iterator_next(&truncated, &event) == -1);
    assert(truncated.offset == 0);

    const uint8_t truncatedWordHeader[] = {SWAN_EVENT_WORD, 1, 2};
    swan_event_iterator_init(&truncated, truncatedWordHeader, sizeof(truncatedWordHeader));
    assert(swan_event_iterator_next(&truncated, &event) == -1);
    assert(truncated.offset == 0);

    const uint8_t malformedMove[] = {SWAN_EVENT_MOVE, 1, 2};
    swan_event_iterator_init(&truncated, malformedMove, sizeof(malformedMove));
    assert(swan_event_iterator_next(&truncated, &event) == -1);
    assert(truncated.offset == 0);

    const uint8_t malformedSay[] = {SWAN_EVENT_SAY};
    swan_event_iterator_init(&truncated, malformedSay, sizeof(malformedSay));
    assert(swan_event_iterator_next(&truncated, &event) == -1);
    assert(truncated.offset == 0);

    const uint8_t malformedTick[] = {SWAN_EVENT_TICK, 1};
    swan_event_iterator_init(&truncated, malformedTick, sizeof(malformedTick));
    assert(swan_event_iterator_next(&truncated, &event) == -1);
    assert(truncated.offset == 0);

    uint8_t tiny[1]{};
    SwanEventLog limited{};
    swan_event_log_init(&limited, tiny, sizeof(tiny));
    assert(swan_event_log_append_empty(&limited) == 0);
    assert(swan_event_log_append_quit(&limited) == -1);
    assert(limited.size == 1);
    assert(swan_event_log_append_word(&limited, 1, nullptr, 1) == -1);
    assert(limited.size == 1);

    // Batch append validates the complete encoded stream before writing.
    uint8_t batchSourceBytes[32]{};
    SwanEventLog batchSource{};
    swan_event_log_init(&batchSource, batchSourceBytes, sizeof(batchSourceBytes));
    assert(swan_event_log_append_empty(&batchSource) == 0);
    assert(swan_event_log_append_tick(&batchSource, 77) == 0);

    uint8_t batchDestinationBytes[32]{};
    SwanEventLog batchDestination{};
    swan_event_log_init(&batchDestination, batchDestinationBytes,
                        sizeof(batchDestinationBytes));
    assert(swan_event_log_append_batch(&batchDestination, batchSource.data,
                                       batchSource.size) == 0);
    assert(batchDestination.size == batchSource.size);

    SwanEventIterator batchIterator{};
    SwanEventView batchEvents[2]{};
    size_t batchCount = 0;
    swan_event_iterator_init(&batchIterator, batchDestination.data,
                             batchDestination.size);
    assert(swan_event_iterator_next_batch(&batchIterator, batchEvents, 1,
                                          &batchCount) == 1);
    assert(batchCount == 1 && batchEvents[0].tag == SWAN_EVENT_EMPTY);
    assert(swan_event_iterator_next_batch(&batchIterator, batchEvents, 2,
                                          &batchCount) == 1);
    assert(batchCount == 1 && batchEvents[0].tag == SWAN_EVENT_TICK &&
           batchEvents[0].tick == 77);
    assert(swan_event_iterator_next_batch(&batchIterator, batchEvents, 2,
                                          &batchCount) == 0);
    assert(batchCount == 0);

    const uint8_t malformedBatch[] = {
        SWAN_EVENT_EMPTY, SWAN_EVENT_MOVE, 1, 2
    };
    const size_t sizeBeforeMalformedBatch = batchDestination.size;
    assert(swan_event_log_append_batch(&batchDestination, malformedBatch,
                                       sizeof(malformedBatch)) == -1);
    assert(batchDestination.size == sizeBeforeMalformedBatch);

    SwanEventIterator malformedBatchIterator{};
    swan_event_iterator_init(&malformedBatchIterator, malformedBatch,
                             sizeof(malformedBatch));
    batchCount = 99;
    assert(swan_event_iterator_next_batch(&malformedBatchIterator, batchEvents, 2,
                                          &batchCount) == -1);
    assert(batchCount == 0 && malformedBatchIterator.offset == 0);

    uint8_t insufficientBatchBytes[1]{};
    SwanEventLog insufficientBatch{};
    swan_event_log_init(&insufficientBatch, insufficientBatchBytes,
                        sizeof(insufficientBatchBytes));
    assert(swan_event_log_append_batch(&insufficientBatch, batchSource.data,
                                       batchSource.size) == -1);
    assert(insufficientBatch.size == 0);

    swan_event_log_clear(&log);
    assert(log.size == 0);
    return 0;
}
