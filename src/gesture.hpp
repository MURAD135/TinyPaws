#pragma once
#include <algorithm>
#include <cmath>
namespace paws {
// Only motion near the release counts. Require two independent steps, not a single
// repositioning message or a stale delta from before a pause or a monitor change.
struct Flick {
    double lastX{}, stamp{}, speed{}, travel{};
    int steps{};
    void reset(double x, double t) { *this = {x, t, 0., 0., 0}; }
    void record(double x, double t) {
        double dt = t - stamp;
        if (dt < 0 || dt > .095) {
            reset(x, t);
            return;
        }
        if (dt < .004 || x == lastX)
            return;
        double v = (x - lastX) / dt;
        if (v * speed <= 0) {
            steps = 0;
            travel = 0;
        }
        travel += std::abs(x - lastX);
        const double w = std::exp(-dt / .023);
        speed = steps ? speed * w + v * (1. - w) : v;
        ++steps;
        stamp = t;
        lastX = x;
    }
    double release(double t, int width) const {
        if (steps < 2 || travel < width * .17 || t < stamp || t - stamp > .075 || width <= 0)
            return 0;
        const double units = std::abs(speed) / width * std::clamp((.075 - (t - stamp)) / .04, 0., 1.);
        if (units <= 3.)
            return 0;
        return std::copysign(std::min(1.45, (units - 3.) * .13) * width, speed);
    }
};
// Points are observed only while dragging. Track successive excursions along their own axis.
struct Shake {
    double baseX{}, baseY{}, axisX{}, axisY{}, tipX{}, tipY{}, stamp{}, firstTurn{}, threshold{};
    int reversals{};
    bool armed{}, triggered{};
    void reset(double x, double y, double time, double dpi) {
        *this = {};
        baseX = tipX = x;
        baseY = tipY = y;
        stamp = time;
        threshold = std::clamp(24. * dpi / 96., 16., 160.);
    }
    void configure(unsigned sensitivity) {
        if (sensitivity == 2)
            threshold *= .72;
        if (sensitivity == 3)
            threshold *= 1.55;
    }
    bool feed(double x, double y, double time) {
        if (triggered)
            return true;
        const double dt = time - stamp;
        if (dt < 0 || dt > .32) {
            reset(x, y, time, threshold * 4);
            return false;
        }
        if (!armed) {
            double dx = x - baseX, dy = y - baseY;
            double d = std::hypot(dx, dy);
            if (d < threshold)
                return false;
            axisX = dx / d;
            axisY = dy / d;
            armed = true;
            tipX = x;
            tipY = y;
            stamp = time;
            return false;
        }
        double dx = x - tipX, dy = y - tipY;
        double along = dx * axisX + dy * axisY;
        if (along > 0) {
            tipX = x;
            tipY = y;
            stamp = time;
            return false;
        }
        if (-along < threshold)
            return false;
        double d = std::hypot(dx, dy);
        if (-along < .72 * d || dt > .215) {
            reset(x, y, time, threshold * 4);
            return false;
        }
        axisX = dx / d;
        axisY = dy / d;
        tipX = x;
        tipY = y;
        stamp = time;
        if (!reversals || time - firstTurn > .62) {
            firstTurn = time;
            reversals = 0;
        }
        return triggered = ++reversals >= 3;
    }
};
// The old monitor must not supply the first direction of a reversal in a new coordinate space.
inline void restartStroke(Flick& flick, Shake& shake, double x, double y, double t, double dpi,
                          unsigned level) {
    flick.reset(x, t);
    shake.reset(x, y, t, dpi);
    shake.configure(level);
}
inline int scaleGrip(int point, int oldSide, int newSide) {
    if (oldSide < 1 || newSide < 1)
        return 0;
    return std::clamp(int(std::lround((point + .5) * newSide / oldSide - .5)), 0, newSide - 1);
}
} // namespace paws
