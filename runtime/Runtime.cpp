#include "swan/runtime.h"

#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <cstdlib>
#include <cstring>
#include <chrono>

namespace {

struct SwanArray {
    std::size_t length;
    std::size_t elementSize;
    void* elements;
    void (*retain)(void*);
    void (*release)(void*);
};

struct SwanIterator {
    SwanArray* array;
    std::size_t index;
};

struct SwanTask {
    std::size_t resultSize;
    void* result;
    void (*retain)(void*);
    void (*release)(void*);
};

struct SwanEnum {
    std::uint32_t tag;
    std::size_t payloadCount;
    std::uint64_t* payload;
    std::uint8_t* managed;
};

void destroyArray(void* object) {
    auto* array = static_cast<SwanArray*>(object);
    if (array->elements && array->release && array->elementSize == sizeof(void*)) {
        auto** values = static_cast<void**>(array->elements);
        for (std::size_t index = 0; index < array->length; ++index)
            if (values[index]) array->release(values[index]);
    }
    // Every array stores its element buffer inline after the object header;
    // managed-pointer arrays still visit each slot before the block is freed.
    if (array->elements && array->elements != static_cast<void*>(array + 1))
        std::free(array->elements);
    array->elements = nullptr;
}

void destroyEnum(void* object) {
    auto* value = static_cast<SwanEnum*>(object);
    // Payload and managed flags live inline after SwanEnum in the same
    // quota-accounted allocation; only referenced managed values are released.
    if (value->payload && value->managed) {
        for (std::size_t index = 0; index < value->payloadCount; ++index) {
            if (!value->managed[index]) continue;
            void* payload = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value->payload[index]));
            if (payload) __swan_release(payload);
        }
    }
    value->payload = nullptr;
    value->managed = nullptr;
}

void destroyTask(void* object) {
    auto* task = static_cast<SwanTask*>(object);
    if (task->result && task->release && task->resultSize == sizeof(void*)) {
        void* value = nullptr;
        std::memcpy(&value, task->result, sizeof(void*));
        if (value) task->release(value);
    }
    task->result = nullptr;
}

void destroyString(void* value) {
    // __swan_allocate owns the payload and frees it with the allocation header.
    (void)value;
}

void destroyIterator(void* object) {
    auto* iterator = static_cast<SwanIterator*>(object);
    if (iterator->array) __swan_release(iterator->array);
    iterator->array = nullptr;
}

SwanArray* checkedArray(void* object) {
    if (!object) std::abort();
    return static_cast<SwanArray*>(object);
}

} // namespace

extern "C" void* __swan_enum_new(std::uint64_t tag, std::uint64_t payloadCount,
                                      const std::uint64_t* payload, const std::uint8_t* managed) {
    if (tag > std::numeric_limits<std::uint32_t>::max() ||
        payloadCount > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()) ||
        (payloadCount && (!payload || !managed)) ||
        payloadCount > std::numeric_limits<std::size_t>::max() / sizeof(std::uint64_t))
        return nullptr;
    const auto count = static_cast<std::size_t>(payloadCount);
    const std::size_t payloadBytes = count * sizeof(std::uint64_t);
    if (payloadBytes > std::numeric_limits<std::size_t>::max() - sizeof(SwanEnum) ||
        count > std::numeric_limits<std::size_t>::max() - sizeof(SwanEnum) - payloadBytes)
        return nullptr;
    auto* value = static_cast<SwanEnum*>(
        __swan_allocate(sizeof(SwanEnum) + payloadBytes + count, destroyEnum));
    if (!value) return nullptr;
    value->tag = static_cast<std::uint32_t>(tag);
    value->payloadCount = count;
    if (!count) return value;
    auto* inlinePayload = reinterpret_cast<std::uint8_t*>(value + 1);
    value->payload = reinterpret_cast<std::uint64_t*>(inlinePayload);
    value->managed = inlinePayload + payloadBytes;
    std::memcpy(value->payload, payload, value->payloadCount * sizeof(std::uint64_t));
    std::memcpy(value->managed, managed, value->payloadCount);
    for (std::size_t index = 0; index < value->payloadCount; ++index) {
        if (!value->managed[index]) continue;
        void* item = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value->payload[index]));
        if (item) __swan_retain(item);
    }
    return value;
}

extern "C" std::uint32_t __swan_enum_tag(void* object) {
    if (!object) std::abort();
    return static_cast<SwanEnum*>(object)->tag;
}

extern "C" int __swan_enum_equal(void* leftObject, void* rightObject) {
    if (leftObject == rightObject) return 1;
    if (!leftObject || !rightObject) return 0;
    const auto* left = static_cast<const SwanEnum*>(leftObject);
    const auto* right = static_cast<const SwanEnum*>(rightObject);
    if (left->tag != right->tag) return 0;
    // A zero-payload value is the compiler's variant-pattern sentinel.
    if (left->payloadCount == 0 || right->payloadCount == 0) return 1;
    if (left->payloadCount != right->payloadCount) return 0;
    for (std::size_t index = 0; index < left->payloadCount; ++index)
        if (left->payload[index] != right->payload[index]) return 0;
    return 1;
}

extern "C" void* __swan_task_new(const void* result, std::uint64_t resultSize,
                                      void (*retain)(void*), void (*release)(void*)) {
    if (resultSize > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()) ||
        (resultSize && !result)) return nullptr;
    const auto size = static_cast<std::size_t>(resultSize);
    const std::size_t resultBytes = size ? size : 1;
    if (resultBytes > std::numeric_limits<std::size_t>::max() - sizeof(SwanTask))
        return nullptr;
    auto* task = static_cast<SwanTask*>(
        __swan_allocate(sizeof(SwanTask) + resultBytes, destroyTask));
    if (!task) return nullptr;
    task->resultSize = size;
    task->result = static_cast<void*>(task + 1);
    task->retain = retain;
    task->release = release;
    if (task->resultSize) std::memcpy(task->result, result, task->resultSize);
    if (task->retain && task->resultSize == sizeof(void*)) {
        void* value = nullptr;
        std::memcpy(&value, task->result, sizeof(void*));
        if (value) task->retain(value);
    }
    return task;
}

extern "C" void __swan_task_get(void* object, void* output, std::uint64_t resultSize) {
    if (!object) std::abort();
    auto* task = static_cast<SwanTask*>(object);
    if (resultSize != task->resultSize || (resultSize && !output)) std::abort();
    if (resultSize) std::memcpy(output, task->result, task->resultSize);
    if (task->retain && task->resultSize == sizeof(void*)) {
        void* value = nullptr;
        std::memcpy(&value, output, sizeof(void*));
        if (value) task->retain(value);
    }
}

extern "C" std::uint64_t __swan_monotonic_time_ns() {
    using Clock = std::chrono::steady_clock;
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            Clock::now().time_since_epoch()
        ).count()
    );
}

extern "C" void __swan_print(const char* value) {
    if (value) std::fputs(value, stdout);
    std::fflush(stdout);
}

extern "C" void __swan_log(const char* value) {
    if (value) std::fputs(value, stderr);
    std::fputc('\n', stderr);
    std::fflush(stderr);
}


extern "C" void* __swan_array_new(std::uint64_t count, std::uint64_t elementSize,
                                      void (*retain)(void*), void (*release)(void*)) {
    if (count > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()) ||
        elementSize > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
        return nullptr;
    const auto length = static_cast<std::size_t>(count);
    const auto stride = static_cast<std::size_t>(elementSize);
    if (stride && length > std::numeric_limits<std::size_t>::max() / stride)
        return nullptr;

    const std::size_t dataBytes = length * stride;
    if (dataBytes > std::numeric_limits<std::size_t>::max() - sizeof(SwanArray))
        return nullptr;
    // All element buffers, including managed-pointer arrays, are stored inline
    // so the context quota covers the complete array payload.
    auto* array = static_cast<SwanArray*>(
        __swan_allocate(sizeof(SwanArray) + dataBytes, destroyArray)
    );
    if (!array) return nullptr;
    array->length = length;
    array->elementSize = stride;
    array->elements = static_cast<void*>(array + 1);
    array->retain = retain;
    array->release = release;
    return array;
}

extern "C" void* __swan_array_element_ptr(void* object, std::uint64_t index) {
    auto* array = checkedArray(object);
    if (index >= array->length || !array->elementSize) std::abort();
    return static_cast<unsigned char*>(array->elements) +
        static_cast<std::size_t>(index) * array->elementSize;
}

extern "C" void __swan_array_set(void* object, std::uint64_t index, const void* value) {
    auto* array = checkedArray(object);
    if (!value || index >= array->length || !array->elementSize) std::abort();
    auto* slot = static_cast<unsigned char*>(array->elements) +
        static_cast<std::size_t>(index) * array->elementSize;
    if (array->retain && array->release &&
        array->elementSize == sizeof(void*)) {
        void* next = nullptr;
        void* previous = nullptr;
        std::memcpy(&next, value, sizeof(void*));
        std::memcpy(&previous, slot, sizeof(void*));
        if (next) array->retain(next);
        if (previous) array->release(previous);
    }
    std::memcpy(slot, value, array->elementSize);
}

extern "C" void __swan_array_get(void* object, std::uint64_t index, void* output) {
    auto* array = checkedArray(object);
    if (!output || index >= array->length || !array->elementSize) std::abort();
    std::memcpy(output,
                static_cast<unsigned char*>(array->elements) +
                    static_cast<std::size_t>(index) * array->elementSize,
                array->elementSize);
    if (array->retain && array->elementSize == sizeof(void*)) {
        void* value = nullptr;
        std::memcpy(&value, output, sizeof(void*));
        if (value) array->retain(value);
    }
}

extern "C" std::uint64_t __swan_array_length(void* object) {
    return static_cast<std::uint64_t>(checkedArray(object)->length);
}

extern "C" void* __swan_iterator_begin(void* object) {
    auto* array = checkedArray(object);
    __swan_retain(array);
    auto* iterator = static_cast<SwanIterator*>(
        __swan_allocate(sizeof(SwanIterator), destroyIterator)
    );
    if (!iterator) {
        __swan_release(array);
        return nullptr;
    }
    iterator->array = array;
    iterator->index = 0;
    return iterator;
}

extern "C" int __swan_iterator_has_next(void* object) {
    if (!object) return 0;
    const auto* iterator = static_cast<const SwanIterator*>(object);
    return iterator->array && iterator->index < iterator->array->length;
}

extern "C" void __swan_iterator_next(void* object, void* output) {
    if (!__swan_iterator_has_next(object) || !output) std::abort();
    auto* iterator = static_cast<SwanIterator*>(object);
    __swan_array_get(iterator->array, iterator->index++, output);
}

extern "C" char* __swan_string_concat(const char* left, const char* right) {
    if (!left) left = "";
    if (!right) right = "";
    const std::size_t leftLength = std::strlen(left);
    const std::size_t rightLength = std::strlen(right);
    if (leftLength == std::numeric_limits<std::size_t>::max() ||
        rightLength > std::numeric_limits<std::size_t>::max() - leftLength - 1)
        return nullptr;
    const std::size_t length = leftLength + rightLength;
    auto* result = static_cast<char*>(
        __swan_allocate(length + 1, destroyString)
    );
    if (!result) return nullptr;
    std::memcpy(result, left, leftLength);
    std::memcpy(result + leftLength, right, rightLength);
    result[length] = '\0';
    return result;
}

extern "C" int __swan_string_compare(const char* left, const char* right) {
    if (!left) left = "";
    if (!right) right = "";
    return std::strcmp(left, right);
}

extern "C" std::uint64_t __swan_string_length(const char* value) {
    return value ? static_cast<std::uint64_t>(std::strlen(value)) : 0;
}

extern "C" void __swan_panic_at(const char* message,
                                     std::uint32_t line,
                                     std::uint32_t column) {
    if (SwanRuntimeContext* context = swan_runtime_current()) {
        swan_runtime_set_error(context, SWAN_RUNTIME_ERROR_PANIC,
                               message ? message : "Swan panic", line, column);
        return;
    }
    // Preserve fail-fast behavior for host calls that are not associated with
    // a managed execution context. Generated code with a context records a
    // structured error and unwinds at its next compiler-inserted guard.
    __swan_log(message ? message : "Swan panic");
    std::abort();
}

extern "C" void __swan_panic(const char* message) {
    __swan_panic_at(message, 0, 0);
}
