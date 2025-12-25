#pragma once

#include <atomic>
#include <cstddef>

// Lock-free single-producer single-consumer ring buffer
template<typename T, size_t Capacity>
class RingBuffer {
public:
    bool push(const T& item) {
        size_t currentTail = m_tail.load(std::memory_order_relaxed);
        size_t nextTail = (currentTail + 1) % Capacity;
        
        if (nextTail == m_head.load(std::memory_order_acquire)) {
            return false; // Full
        }
        
        m_buffer[currentTail] = item;
        m_tail.store(nextTail, std::memory_order_release);
        return true;
    }
    
    bool pop(T& item) {
        size_t currentHead = m_head.load(std::memory_order_relaxed);
        
        if (currentHead == m_tail.load(std::memory_order_acquire)) {
            return false; // Empty
        }
        
        item = m_buffer[currentHead];
        m_head.store((currentHead + 1) % Capacity, std::memory_order_release);
        return true;
    }
    
    bool empty() const {
        return m_head.load(std::memory_order_acquire) == 
               m_tail.load(std::memory_order_acquire);
    }
    
    size_t size() const {
        size_t head = m_head.load(std::memory_order_acquire);
        size_t tail = m_tail.load(std::memory_order_acquire);
        return (tail >= head) ? (tail - head) : (Capacity - head + tail);
    }

private:
    T m_buffer[Capacity];
    std::atomic<size_t> m_head{0};
    std::atomic<size_t> m_tail{0};
};
