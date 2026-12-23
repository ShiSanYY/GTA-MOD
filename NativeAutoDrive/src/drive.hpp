#pragma once
#include <stdint.h>

namespace drive {
using Byte = unsigned char;
enum class Mode { idle, start, driving, stop };
enum class Event { none, started, stopped, cancelled, ended, refused, busy, expired, changed, unsupported };

struct Session {
    Mode mode = Mode::idle;
    uintptr_t task = 0;
    uint32_t car = 0, driver = 0;
    uint64_t since = 0;
    Event clear(Event why) { *this = {}; return why; }
    Event press(uint64_t now, bool alreadyActive, bool available) {
        if (mode == Mode::start) return clear(Event::cancelled);
        if (mode == Mode::driving) {
            mode = Mode::stop;
            since = now;
            return Event::none;
        }
        if (mode == Mode::stop) return Event::none;
        if (alreadyActive) return Event::busy;
        if (!available) return Event::refused;
        mode = Mode::start;
        since = now;
        return Event::none;
    }
    Event expire(uint64_t now) {
        if ((mode == Mode::start || mode == Mode::stop) && now-since > 1500)
            return clear(Event::expired);
        return Event::none;
    }

    // Only entered for the local driver, while the vehicle task is alive.
    // Identifiers survive across frames for comparison only.
    template<class Tick, class Release>
    Event step(uint64_t now, uintptr_t key, uint32_t vehicleId, uint32_t playerId,
               Byte& phase, Byte& speed, Byte& flags, Tick tick, Release release) {
        Event reason = expire(now);
        if (mode == Mode::idle) { tick(); return reason; }
        if (task && (task != key || vehicleId != car || playerId != driver)) {
            tick(); return clear(Event::changed);
        }
        constexpr Byte request=4, blocked=16;
        if ((flags & (request | blocked)) || phase>2) {
            tick(); return clear(Event::busy);
        }
        if (mode == Mode::start) {
            if (phase==2) { tick(); return clear(Event::busy); }
            task=key; car=vehicleId; driver=playerId;
        } else {
            if (phase!=2) { tick(); return clear(Event::ended); }
            if (mode==Mode::stop) {
                // Native state 2 -> 0 cleanup, in place of this update.
                release();
                return clear(phase==0 ? Event::stopped : Event::refused);
            }
        }
        // Mirror the game's scripted drive request for just one native update.
        // Restore only our bit, never restore a snapshot of other flags.
        const auto before=phase;
        flags |= request;
        tick();
        flags &= Byte(~request);
        if (mode==Mode::start) {
            if (phase==2) {
                speed=2; // UI speeds 1..3 use indices 0..2. Set once.
                mode=Mode::driving;
                return Event::started;
            }
            if (phase==0 || before==1) return clear(Event::refused);
        } else if (phase!=2) return clear(Event::ended);
        return Event::none;
    }
};
}
