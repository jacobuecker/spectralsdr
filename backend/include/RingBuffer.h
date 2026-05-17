#pragma once
#include <vector>
#include <mutex>
#include <condition_variable>
#include <chrono>

// Thread-safe fixed-capacity ring buffer.
// push() is non-blocking: drops the oldest item when full (live SDR data loss is acceptable).
// pop()     blocks up to 100 ms; returns false on timeout.
// try_pop() is non-blocking; returns false if empty.
template<typename T>
class RingBuffer {
public:
    explicit RingBuffer(size_t capacity)
        : capacity_(capacity), buffer_(capacity), head_(0), tail_(0), count_(0)
    {}

    void push(T item) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (count_ == capacity_) {
            // Overwrite oldest entry
            tail_ = (tail_ + 1) % capacity_;
            --count_;
        }
        buffer_[head_] = std::move(item);
        head_ = (head_ + 1) % capacity_;
        ++count_;
        cv_.notify_one();
    }

    bool pop(T& item) {
        std::unique_lock<std::mutex> lock(mutex_);
        bool ok = cv_.wait_for(lock, std::chrono::milliseconds(100),
                               [this] { return count_ > 0; });
        if (!ok) return false;
        item = std::move(buffer_[tail_]);
        tail_ = (tail_ + 1) % capacity_;
        --count_;
        return true;
    }

    bool try_pop(T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (count_ == 0) return false;
        item = std::move(buffer_[tail_]);
        tail_ = (tail_ + 1) % capacity_;
        --count_;
        return true;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return count_;
    }

private:
    size_t capacity_;
    std::vector<T> buffer_;
    size_t head_, tail_, count_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};
