#pragma once

namespace StartupMovie {
    enum class Status {
        Off,
        Active,
        Unsupported,
    };

    void Apply(bool enabled);
    Status CurrentStatus();
} // namespace StartupMovie
