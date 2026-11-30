#pragma once
// Ring buffer of raw CAN frames and their JSON form (pure C++, no ESPHome API).
//
// Shared by the two raw frame outputs: the MQTT stream (can_debug.h) and the Home Assistant
// event bridge (can_bridge.h). The owner provides the storage; the queue never allocates.
//
// JSON form of a batch, oldest frame first:
//   [{"t":<ms since boot>,"id":"0x180","d":"<data bytes hex>","tx":false},...]
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

struct CanFrameRecord {
    uint32_t t;   // millis() when queued
    uint16_t id;  // 11-bit CAN id
    uint8_t dlc;
    uint8_t data[8];
    bool tx;  // true = sent by this node
};

// One frame needs at most 63 characters plus the separating comma.
constexpr size_t CAN_FRAME_JSON_MAX = 64;

struct CanFrameQueue {
    CanFrameRecord* slots = nullptr;  // storage of the owner, nullptr = no storage
    size_t capacity = 0;
    size_t head = 0;  // oldest queued frame
    size_t count = 0;
    uint32_t dropped = 0;  // frames lost because the queue was full

    void attach(CanFrameRecord* storage, size_t size) {
        slots = storage;
        capacity = storage ? size : 0;
        clear();
    }

    void clear() {
        head = 0;
        count = 0;
        dropped = 0;
    }

    // Queues a frame. A full queue keeps the older frames and counts the new one as dropped.
    bool push(uint32_t t, uint32_t canId, const std::vector<uint8_t>& data, bool tx) {
        if (capacity == 0) return false;
        if (count == capacity) {
            dropped++;
            return false;
        }
        CanFrameRecord& f = slots[(head + count) % capacity];
        f.t = t;
        f.id = static_cast<uint16_t>(canId & 0x7FF);
        f.dlc = static_cast<uint8_t>(data.size() > 8 ? 8 : data.size());
        for (size_t i = 0; i < f.dlc; i++) f.data[i] = data[i];
        f.tx = tx;
        count++;
        return true;
    }

    // Writes up to maxFrames queued frames (oldest first) as JSON array into out without
    // removing them. Returns the number of frames written; out holds "[]" when none fit.
    size_t formatJson(char* out, size_t cap, size_t maxFrames) const {
        size_t pos = 0;
        size_t n = 0;
        if (out == nullptr || cap < 3) return 0;
        out[pos++] = '[';
        while (n < maxFrames && n < count) {
            const CanFrameRecord& f = slots[(head + n) % capacity];
            char hex[17];
            for (size_t i = 0; i < f.dlc; i++) snprintf(hex + 2 * i, 3, "%02x", f.data[i]);
            hex[2 * f.dlc] = '\0';
            const int len = snprintf(out + pos, cap - pos, "%s{\"t\":%lu,\"id\":\"0x%03x\",\"d\":\"%s\",\"tx\":%s}",
                                     n > 0 ? "," : "", static_cast<unsigned long>(f.t),
                                     static_cast<unsigned>(f.id), hex, f.tx ? "true" : "false");
            if (len < 0 || pos + static_cast<size_t>(len) + 2 > cap) break;  // keep room for "]\0"
            pos += static_cast<size_t>(len);
            n++;
        }
        out[pos++] = ']';
        out[pos] = '\0';
        return n;
    }

    // Removes the n oldest frames (after they were sent).
    void consume(size_t n) {
        if (n > count) n = count;
        if (capacity == 0) return;
        head = (head + n) % capacity;
        count -= n;
    }
};
