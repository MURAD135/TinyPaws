#pragma once
#include <algorithm>
#include <cmath>
namespace paws {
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
} // namespace paws
