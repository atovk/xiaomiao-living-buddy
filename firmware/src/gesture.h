#pragma once

#include <cstdint>

// Turns a raw button into "tap" (short press, reported on release) and "held for N ms".
// Buttons that mean different things when tapped and when held (B, UP, and A while not joined)
// go through this; everything else reacts on the press edge for immediacy.
constexpr uint32_t TAP_MAX_MS = 450;

struct HoldTracker {
    uint32_t downMs = 0; // 0 = not tracking a press
};

struct GestureResult {
    bool tapped = false;
    uint32_t heldMs = 0;
};

inline GestureResult trackGesture(HoldTracker &t, bool down, bool pressedEdge, uint32_t nowMs) {
    GestureResult r{};
    if (pressedEdge) {
        t.downMs = (nowMs == 0) ? 1U : nowMs;
        if (!down) { // pressed and released inside one frame
            r.tapped = true;
            t.downMs = 0;
            return r;
        }
    }
    if (t.downMs == 0) {
        return r;
    }
    const uint32_t held = nowMs - t.downMs;
    if (down) {
        r.heldMs = held;
    } else {
        r.tapped = held < TAP_MAX_MS;
        t.downMs = 0;
    }
    return r;
}
