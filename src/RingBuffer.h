#pragma once

#include <cstddef>
#include <mutex>
#include <optional>
#include <vector>

template <typename T>
class RingBuffer {
public:
    explicit RingBuffer(size_t capacity)
    : m_buffer(capacity), m_capacity(capacity) {}

    // Non-copyable, non-movable (owns a mutex)
    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;

    void push(const T& item) {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_capacity == 0) return;

        m_buffer[m_head] = item;
        m_head = (m_head + 1) % m_capacity;
        if (m_count < m_capacity) {
            ++m_count;
        }
    }

    // Copies samples in chronological order (oldest -> newest)
    void getSnapshot(std::vector<T>& out) const {
        std::lock_guard<std::mutex> lock(m_mutex);
        out.clear();
        if (m_count == 0) return;

        out.reserve(m_count);
        size_t start = (m_count == m_capacity) ? m_head : 0;
        for (size_t i = 0; i < m_count; ++i) {
            out.push_back(m_buffer[(start + i) % m_capacity]);
        }
    }

    std::optional<T> getLatest() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_count == 0) return std::nullopt;

        size_t latestIdx = (m_head == 0) ? (m_capacity - 1) : (m_head - 1);
        return m_buffer[latestIdx];
    }

private:
    std::vector<T> m_buffer;
    size_t m_capacity = 0;
    size_t m_head = 0;
    size_t m_count = 0;
    mutable std::mutex m_mutex;
};
