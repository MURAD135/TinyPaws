#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace paws {
// Relative waits tied to a monotonic grid. Do not add render cost to every 60 Hz period.
// Skip missed slots after long stalls, never spin or replay a burst to catch up.
struct FrameDeadline {
    double next{};
    int64_t delay100ns(double stamp, int ms, bool precise) {
        constexpr double period = 1. / 60.;
        if (!precise || ms != 17) {
            next = 0;
            return std::max<int64_t>(0, int64_t(ms) * 10000);
        }
        if (!next || stamp < next - period * 1.2 || stamp - next > period * 2)
            next = stamp + period;
        else if (stamp >= next - .001)
            next += period;
        if (next - stamp < .004)
            next = stamp + period;
        return std::clamp<int64_t>(std::llround((next - stamp) * 10000000.), 40000, 200000);
    }
};
} // namespace paws
