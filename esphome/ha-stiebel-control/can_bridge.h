/*
 * can_bridge.h - raw CAN frames to Home Assistant over the native ESPHome API (opt-in).
 *
 * Every received frame (before any filter of processAndUpdate()) and every frame this node sends
 * (after send_data()) is queued. The package can_bridge.yaml takes one batch per second while the
 * API is connected and fires it as Home Assistant event
 *
 *   esphome.elster_can_frames  {"device_id": <added by HA>, "frames": "<JSON array>"}
 *
 * with the JSON form of can_frame_queue.h (the same as the MQTT stream of can_debug.h):
 *   [{"t":<ms since boot>,"id":"0x180","d":"<data bytes hex>","tx":false},...]
 *
 * For a Home Assistant integration that decodes the bus itself, next to or instead of the MQTT
 * entities of this firmware. Unlike can_debug.h it needs no MQTT and has no on/off command: it
 * runs whenever the package is installed.
 *
 * Way back (read requests only): the API action "elster_read" (can_id, index) of can_bridge.yaml
 * queues a read request to a bus member; canBridgeReadStep() sends one every 250 ms with
 * readSignalRaw(). The answer arrives like every other frame, in the event above. The action can
 * only read: the ESP builds the frame itself (telegram type 1, read), so it never writes to the
 * heat pump, also not with read_only: "false". See ADR-0006.
 *
 * RAM: static, CAN_BRIDGE_QUEUE_SIZE frames x 16 bytes (default 256) plus the JSON of one batch
 * (CAN_BRIDGE_BATCH x 64 bytes, only while it is sent). A full queue (API disconnected) keeps the
 * older frames and drops new ones; the count is logged.
 *
 * Opt-in: built in only with the package can_bridge.yaml (-DHA_CAN_BRIDGE_true). Without it
 * canBridgeHasFrames() is always false and nothing is queued.
 */

#ifndef CAN_BRIDGE_H
#define CAN_BRIDGE_H

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "can_io.h"
#include "can_frame_queue.h"

#ifdef HA_CAN_BRIDGE_true

#ifndef CAN_BRIDGE_QUEUE_SIZE
#define CAN_BRIDGE_QUEUE_SIZE 256
#endif
static constexpr size_t CAN_BRIDGE_QUEUE = CAN_BRIDGE_QUEUE_SIZE;
static_assert(CAN_BRIDGE_QUEUE >= 8, "CAN_BRIDGE_QUEUE_SIZE must be at least 8");
// Frames per event. A bus capture of a WPL 09 shows 4 frames/s on average and at most 38 in one
// second, so one event per second with up to 64 frames keeps up.
static constexpr size_t CAN_BRIDGE_BATCH = CAN_BRIDGE_QUEUE < 64 ? CAN_BRIDGE_QUEUE : 64;

static CanFrameRecord canBridgeStorage[CAN_BRIDGE_QUEUE];
static CanFrameQueue canBridgeFrames;
static uint32_t canBridgeDroppedLogged = 0;

inline void canBridgeOnRx(uint32_t canId, const std::vector<uint8_t>& data) {
    canBridgeFrames.push(static_cast<uint32_t>(millis()), canId, data, false);
}

inline void canBridgeOnTx(uint32_t canId, const std::vector<uint8_t>& data) {
    canBridgeFrames.push(static_cast<uint32_t>(millis()), canId, data, true);
}

inline bool canBridgeHasFrames() { return canBridgeFrames.count > 0; }

// The oldest frames (at most CAN_BRIDGE_BATCH) as JSON array, removed from the queue.
// Called by can_bridge.yaml right before it fires the event, so only while the API is connected.
inline std::string canBridgeTakeBatch() {
    if (canBridgeFrames.dropped != canBridgeDroppedLogged) {
        ESP_LOGW("can_bridge", "%lu frames dropped (queue full)", static_cast<unsigned long>(canBridgeFrames.dropped));
        canBridgeDroppedLogged = canBridgeFrames.dropped;
    }
    std::string out(CAN_BRIDGE_BATCH * CAN_FRAME_JSON_MAX + 4, '\0');
    const size_t n = canBridgeFrames.formatJson(&out[0], out.size(), CAN_BRIDGE_BATCH);
    canBridgeFrames.consume(n);
    out.resize(strlen(out.c_str()));
    return out;
}

// Read requests from Home Assistant (API action elster_read), sent one at a time.
// 128 covers one read of every signal of a model's request table (WPL 09: 107).
static constexpr size_t CAN_BRIDGE_READ_QUEUE = 128;
struct CanBridgeRead {
    const CanMember* member;
    uint16_t index;
};
static CanBridgeRead canBridgeReads[CAN_BRIDGE_READ_QUEUE];
static size_t canBridgeReadHead = 0;
static size_t canBridgeReadCount = 0;

// The bus member with this CAN id, nullptr if unknown or this node itself (PC).
inline const CanMember* canBridgeReadTarget(int32_t canId) {
    if (canId == static_cast<int32_t>(CanMembers[cm_pc].CanId)) return nullptr;
    for (const CanMember& cm : CanMembers)
        if (static_cast<int32_t>(cm.CanId) == canId) return &cm;
    return nullptr;
}

// Queues a read request of index from the member with canId. A request already queued is not
// added again. Returns false (and logs why) when the request is refused.
inline bool canBridgeRequestRead(int32_t canId, int32_t index) {
    if (disableCanRequests) {
        ESP_LOGW("can_bridge", "Read 0x%04x refused: sending is disabled (passive mode)", static_cast<unsigned>(index));
        return false;
    }
    if (index < 0 || index > 0xFFFF) {
        ESP_LOGW("can_bridge", "Read refused: index %ld out of range", static_cast<long>(index));
        return false;
    }
    const CanMember* cm = canBridgeReadTarget(canId);
    if (cm == nullptr) {
        ESP_LOGW("can_bridge", "Read refused: no bus member 0x%03lx", static_cast<unsigned long>(canId));
        return false;
    }
    for (size_t i = 0; i < canBridgeReadCount; i++) {
        const CanBridgeRead& r = canBridgeReads[(canBridgeReadHead + i) % CAN_BRIDGE_READ_QUEUE];
        if (r.member == cm && r.index == index) return true;
    }
    if (canBridgeReadCount == CAN_BRIDGE_READ_QUEUE) {
        ESP_LOGW("can_bridge", "Read 0x%04x refused: queue full", static_cast<unsigned>(index));
        return false;
    }
    canBridgeReads[(canBridgeReadHead + canBridgeReadCount) % CAN_BRIDGE_READ_QUEUE] = {cm, static_cast<uint16_t>(index)};
    canBridgeReadCount++;
    return true;
}

// Sends the oldest queued read request (can_bridge.yaml, every 250 ms).
inline void canBridgeReadStep() {
    if (canBridgeReadCount == 0) return;
    if (disableCanRequests) {
        canBridgeReadCount = 0;
        return;
    }
    const CanBridgeRead r = canBridgeReads[canBridgeReadHead];
    canBridgeReadHead = (canBridgeReadHead + 1) % CAN_BRIDGE_READ_QUEUE;
    canBridgeReadCount--;
    readSignalRaw(r.member, r.index, "can_bridge");
}

[[maybe_unused]] static const bool canBridgeHooksInstalled = [] {
    canBridgeFrames.attach(canBridgeStorage, CAN_BRIDGE_QUEUE);
    return addCanObservers(canBridgeOnRx, canBridgeOnTx);
}();

#else
inline bool canBridgeHasFrames() { return false; }
inline std::string canBridgeTakeBatch() { return "[]"; }
inline bool canBridgeRequestRead(int32_t, int32_t) { return false; }
inline void canBridgeReadStep() {}
#endif  // HA_CAN_BRIDGE_true
#endif  // CAN_BRIDGE_H
