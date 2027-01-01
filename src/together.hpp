#pragma once
#include "model.hpp"
namespace paws {
// The caller leases two slots on the same visible support and drives them with one timer.
// No references to a window or a pet survive a callback. Positions use centres in physical pixels.
struct Together {
    enum Stage {
        Off,
        Face,
        Approach,
        Invite,
        Out,
        Swap,
        BackAgain,
        Thanks
    };
    Stage stage = Off;
    int left = -1, right = -1, leader = 1;
    double age{}, approach{}, run{}, offset{}, start[2]{}, meet[2]{};
    int y{}, lo{}, hi{}, widths[2]{};
    bool active() const { return stage != Off; }
    bool owns(int k) const { return active() && (left == k || right == k); }
    static bool available(const Cat& c) {
        return !c.pinned && !c.reduced && !c.airborne() && c.pose != Sleeping && c.pose != Nest &&
               c.pose != Dizzy && c.pose != Wake && c.pose != Land && c.pose != Yawn;
    }
    static double centre(const Cat& c) { return c.x + c.n * .5; }
    bool startPair(Cat& l, Cat& r, int a, int b, int limitL, int limitR) {
        if (active() || a == b || !available(l) || !available(r) || l.area.bottom != r.area.bottom)
            return false;
        const int begin = std::max({limitL, l.area.x, r.area.x}),
                  end = std::min({limitR, l.area.right, r.area.right});
        const double n = (l.n + r.n) * .5, x = centre(l), z = centre(r);
        if (n < 8 || x >= z || l.x < begin || r.x + r.n > end || end - begin < 2.2 * n || z - x < .80 * n ||
            z - x > 19 * n)
            return false;
        const double gap = 1.04 * n;
        const double middle = std::clamp((x + z) * .5, begin + .5 * (gap + l.n), end - .5 * (gap + r.n));
        meet[0] = middle - .5 * gap;
        meet[1] = middle + .5 * gap;
        // Room to the outer sides. Only the front pet accelerates first, so no crossing.
        const double roomL = meet[0] - begin - l.n * .5, roomR = end - meet[1] - r.n * .5;
        leader = roomL > roomR ? -1 : 1;
        double space = std::max(roomL, roomR);
        offset = space > .9 * n ? leader * std::min(3.15 * n, .86 * space) : 0.;
        double pace = std::clamp((l.speed + r.speed) * .5, .75, 1.23);
        approach =
            std::max(.38, .31 + std::max(std::abs(x - meet[0]), std::abs(z - meet[1])) / (n * 1.6 * pace));
        run = .48 + std::abs(offset) / (n * 1.74 * pace);
        left = a;
        right = b;
        y = l.area.bottom;
        lo = l.area.x;
        hi = l.area.right;
        widths[0] = l.n;
        widths[1] = r.n;
        start[0] = x;
        start[1] = z;
        age = 0;
        stage = Face;
        return true;
    }
    static double paceCurve(double v, double duration) {
        // A short smooth acceleration followed by steady travel and an equal braking ramp.
        double ramp = std::min(.28, duration * .32);
        return (Cat::rampArea(v, ramp) - Cat::rampArea(v - duration + ramp, ramp)) / (duration - ramp);
    }
    static void sample(Cat& c, Pose pose, int facing, double time, double length, double x) {
        if (c.pose != pose)
            c.begin(pose);
        if (pose == Pivot) {
            c.facing = -facing;
            c.pendingFacing = facing;
        } else
            c.facing = facing;
        if (pose == Run || pose == Walk)
            c.strideBy(x - centre(c), pose == Run);
        c.x = x - c.n * .5;
        c.y = c.floor();
        c.clock = std::clamp(time, 0., length);
        c.life = length;
        c.bound();
    }
    // Stagger the reply and first stride. The invitation also works on a short window with no chase room.
    void perform(Cat& c, int i) const {
        double t = age, which = i ? 1. : -1.;
        int face = i ? -1 : 1;
        double lag = i ? .135 : 0;
        if (t < .50) {
            if (c.pose == Pivot || c.facing != face)
                sample(c, Pivot, face, t - lag, .36, start[i]);
            else
                sample(c, Idle, face, t, .50, start[i]);
            return;
        }
        t -= .50;
        if (t < approach + .14) {
            double s = std::clamp(t - lag, 0., approach);
            double d = meet[i] - start[i];
            double p = start[i] + d * paceCurve(s, approach);
            Pose gait = std::abs(d) < c.n * .04 ? Idle : std::abs(d) > c.n * 1.1 ? Run : Walk;
            // A small backward step makes space for a close greeting.
            sample(c, gait, face, s, approach, p);
            return;
        }
        t -= approach + .14;
        if (t < 1.28) {
            double reply = i ? .32 : 0;
            if (t < reply)
                sample(c, Listen, face, t, 1.4, meet[i]);
            else
                sample(c, i ? Bat : Bow, face, t - reply, .93, meet[i]);
            return;
        }
        t -= 1.28;
        if (offset != 0) {
            for (int pass = 0; pass < 2; pass++) {
                int dir = pass ? -leader : leader;
                bool first = which * dir > 0;
                double from = meet[i] + (pass ? offset : 0.);
                if (t < .50) {
                    if (pass || first)
                        sample(c, Pivot, dir, t - (first ? 0 : .12), .36, from);
                    else
                        sample(c, Wiggle, dir, t, .50, from);
                    return;
                }
                t -= .50;
                if (t < run + .22) {
                    double s = t - (first ? 0. : .21);
                    auto p = from + (pass ? -offset : offset) * paceCurve(std::clamp(s, 0., run), run);
                    if (s < 0)
                        sample(c, Crouch, dir, s + .21, .21, p);
                    else if (s >= run)
                        sample(c, Idle, dir, s - run, 1., p);
                    else
                        sample(c, Run, dir, s, run, p);
                    return;
                }
                t -= run + .22;
            }
        }
        if (t < .44 && c.facing != face)
            sample(c, Pivot, face, t, .44, meet[i]);
        else
            sample(c, i ? Happy : Nuzzle, face, std::max(0., t - .44 - i * .16), 1.13, meet[i]);
    }
    double duration() const {
        return .50 + approach + .14 + 1.28 + (offset ? 2 * (.50 + run + .22) : 0.) + 1.74;
    }
    bool step(Cat& l, Cat& r, double dt) {
        if (!active() || !available(l) || !available(r) || l.area.bottom != y || r.area.bottom != y ||
            l.area.x != lo || l.area.right != hi || r.area.x != lo || r.area.right != hi ||
            l.n != widths[0] || r.n != widths[1] || !std::isfinite(dt) || dt < 0)
            return false;
        age = std::min(age + dt, duration());
        double t = age - (.50 + approach + .14 + 1.28);
        stage = age < .50                    ? Face
                : age < .50 + approach + .14 ? Approach
                : t < 0                      ? Invite
                : !offset                    ? Thanks
                : t < run + .72              ? Out
                : t < run + 1.22             ? Swap
                : t < 2 * (run + .72)        ? BackAgain
                                             : Thanks;
        perform(l, 0);
        perform(r, 1);
        return age < duration();
    }
    void finish(Cat& l, Cat& r) {
        for (Cat* pet : {&l, &r}) {
            pet->socialWait = 20 + pet->random() * 19;
            pet->rest = std::max(pet->rest, 14.);
            if (available(*pet)) {
                pet->begin(Idle);
                pet->energy = std::max(.1, pet->energy - .04);
                pet->happiness = std::min(1., pet->happiness + .1);
            }
        }
        *this = {};
    }
};
} // namespace paws
