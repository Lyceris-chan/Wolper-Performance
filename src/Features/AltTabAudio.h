#pragma once

#include <cstdint>

// Keeps announcer lines synchronized across Alt-Tab and prevents overlapping
// voice lines by tracking Wwise playing IDs, pruning stale unfocused queue
// entries, and falling back to wall-clock timer sync if hooks are unavailable.
// Called after the local controller has been refreshed on the game thread.
namespace AltTabAudio {
    enum class Status {
        Off,
        Active,
        TimerFallback,
    };

    void Update(std::uint64_t sequence, bool foreground, bool inMatch, bool enabled = true);
    Status CurrentStatus();
} // namespace AltTabAudio
