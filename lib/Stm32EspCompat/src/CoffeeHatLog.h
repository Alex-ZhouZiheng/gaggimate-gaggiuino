#pragma once
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <utility>

// Copy transient strings on the calling task. Only the USB task runs printf,
// whose floating-point conversions can allocate in newlib.
namespace coffee::log {
struct Argument {
    char bytes[32];
    template <class T> void store(T value) {
        if constexpr (std::is_convertible_v<T, const char *>) {
            const char *text = value ? value : "(null)";
            std::strncpy(bytes, text, sizeof(bytes) - 1);
            bytes[sizeof(bytes) - 1] = 0;
        } else {
            static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= sizeof(bytes));
            std::memcpy(bytes, &value, sizeof(value));
        }
    }
    template <class T> auto get() const {
        if constexpr (std::is_convertible_v<T, const char *>) {
            return static_cast<const char *>(bytes);
        } else {
            T value;
            std::memcpy(&value, bytes, sizeof(T));
            return value;
        }
    }
};
struct Record {
    char tag[24], format[160];
    char level;
    unsigned long time;
    Argument args[10];
    void (*render)(char *, size_t, const Record &);
};
bool available();
void enqueue(Record &record);
void snapshotUsb(); // development build: copy USB CDC state into coffee::bench::diag()
// Second destination besides USB: the display link (see GaggiMateServer::sendLog). Called from the log task with one
// rendered line (no newline); it must not block. Returns false when the line was dropped.
using RemoteSink = bool (*)(const char *line, size_t length);
void setRemoteSink(RemoteSink sink);

template <class... T, size_t... I> void render(char *buffer, size_t size, const Record &record, std::index_sequence<I...>) {
    std::snprintf(buffer, size, record.format, record.args[I].template get<T>()...);
}
template <class... T> void write(char level, const char *tag, const char *format, T... args) {
    if constexpr (sizeof...(T) <= 10) {
        if (!available())
            return;
        Record record{};
        record.level = level;
        std::strncpy(record.tag, tag, sizeof(record.tag) - 1);
        std::strncpy(record.format, format, sizeof(record.format));
        if (record.format[sizeof(record.format) - 1])
            return;
        size_t index = 0;
        (record.args[index++].store(args), ...);
        record.render = [](char *buf, size_t size, const Record &r) {
            render<T...>(buf, size, r, std::index_sequence_for<T...>{});
        };
        enqueue(record);
    }
}
} // namespace coffee::log
