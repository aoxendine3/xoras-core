#ifndef XORAS_SHM_H
#define XORAS_SHM_H

#include <atomic>
#include <cstdint>

// Cache-line aligned header to prevent false sharing
struct alignas(64) ShmHeader {
    std::atomic<uint64_t> input_head;  // Monotonically increasing write cursor (Python -> C++)
    std::atomic<uint64_t> input_tail;  // Monotonically increasing read cursor (C++ -> Python)
    std::atomic<uint64_t> output_head; // Monotonically increasing write cursor (C++ -> Python)
    std::atomic<uint64_t> output_tail; // Monotonically increasing read cursor (Python -> C++)
};

struct ShmSlot {
    char data[256];
};

struct ShmMemory {
    ShmHeader header;
    char padding[64]; // Extra padding to align data slots
    ShmSlot input_slots[16];  // Ring buffer slots for incoming ticks
    ShmSlot output_slots[16]; // Ring buffer slots for signed trade decisions
};

constexpr size_t SHM_SIZE = sizeof(ShmMemory);

#endif // XORAS_SHM_H
