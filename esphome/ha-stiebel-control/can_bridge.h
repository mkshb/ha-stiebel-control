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

[[maybe_unused]] static const bool canBridgeHooksInstalled = [] {
    canBridgeFrames.attach(canBridgeStorage, CAN_BRIDGE_QUEUE);
    return addCanObservers(canBridgeOnRx, canBridgeOnTx);
}();

#else
inline bool canBridgeHasFrames() { return false; }
inline std::string canBridgeTakeBatch() { return "[]"; }
#endif  // HA_CAN_BRIDGE_true
#endif  // CAN_BRIDGE_H
