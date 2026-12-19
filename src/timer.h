#pragma once
#include <cstdint>

// Pure state machine: monotonic elapsed time, never wall-clock time.
struct ReminderTimer {
    uint64_t elapsed = 0, sincePopup = 0;
    unsigned count = 0;
    bool resting = false;
    enum class Event { None, Add, Clear };
    void reset() { elapsed = sincePopup = count = 0; resting = false; }
    Event tick(uint64_t delta, uint64_t idle, uint64_t interval,
               uint64_t repeat, uint64_t rest, bool detect, unsigned limit) {
        if (idle >= rest) {
            bool clear = count != 0;
            reset(); resting = true;
            return clear ? Event::Clear : Event::None;
        }
        if (resting) {
            if (idle > 2000) return Event::None;
            resting = false;
            delta = 0;
        }
        // Short pauses pause accumulation; a sufficient rest resets the cycle.
        if (detect && idle > 2000) return Event::None;
        elapsed += delta;
        sincePopup += delta;
        if ((!count && elapsed >= interval) ||
            (count && count < limit && sincePopup >= repeat && idle <= 2000)) {
            ++count; sincePopup = 0;
            return Event::Add;
        }
        return Event::None;
    }
};
