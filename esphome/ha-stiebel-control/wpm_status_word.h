#pragma once
// WPM status word 0x4e6a (pure C++, no ESPHome API).
//
// The MANAGER (0x480) writes this word to the display member 0x100 every 60 s and on every
// change; the ESP only listens. Source: WPL 09 ACS bus capture 29./30.11.2026 (14.5 h, 1311
// frames, longest gap 120 s), compared with the compressor, defrost and DHW states in HA:
//   0x0000 idle, 0x0020 heating, 0x0028 heating with a running defrost (all ten defrosts),
//   0x0240 DHW charge, 0x0200 alone while a DHW charge starts (compressor not yet running),
//   0x0220 once at the end of a DHW charge.
// Only these bits are used. The others are not known yet.
#include <cstddef>
#include <cstdint>

namespace WpmStatusWord {

constexpr uint32_t managerCanId = 0x480;
constexpr uint16_t index = 0x4e6a;
constexpr uint16_t bitDefrost = 0x0008;
constexpr uint16_t bitHeating = 0x0020;
constexpr uint16_t bitDhw = 0x0040;
// Sent every 60 s, longest gap in the capture 120 s. After this the derived states fall
// back to their previous sources.
constexpr uint32_t staleMs = 150000;

enum class Mode : uint8_t { Off,
                            Heating,
                            Dhw };

inline Mode mode(uint16_t raw) {
    if (raw & bitDhw) return Mode::Dhw;
    if (raw & bitHeating) return Mode::Heating;
    return Mode::Off;
}

inline bool defrost(uint16_t raw) { return (raw & bitDefrost) != 0; }

// The values of the calculated betriebsstatus sensor
inline const char* modeName(Mode m) {
    switch (m) {
        case Mode::Dhw: return "Warmwasser";
        case Mode::Heating: return "Heizen";
        default: return "Aus";
    }
}

// Elster long layout [id1, id2, 0xFA, idx_hi, idx_lo, val_hi, val_lo], sent by the MANAGER as a
// write (type 0) or an answer (type 2). 0x8000 means "not available".
inline bool parse(uint32_t canId, const uint8_t* d, size_t n, uint16_t& raw) {
    if (canId != managerCanId || n < 7) return false;
    const uint8_t type = d[0] & 0x0F;
    if (type != 0 && type != 2) return false;
    if (d[2] != 0xFA || static_cast<uint16_t>(d[3] << 8 | d[4]) != index) return false;
    const uint16_t v = static_cast<uint16_t>(d[5] << 8 | d[6]);
    if (v == 0x8000) return false;
    raw = v;
    return true;
}

struct Tracker {
    bool have = false;
    uint16_t raw = 0;
    uint32_t atMs = 0;

    void update(uint16_t value, uint32_t now) {
        have = true;
        raw = value;
        atMs = now;
    }
    // Unsigned difference: correct across the millis() wrap
    bool fresh(uint32_t now) const { return have && now - atMs < staleMs; }
};

}  // namespace WpmStatusWord
