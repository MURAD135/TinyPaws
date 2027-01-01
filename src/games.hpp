#pragma once
#include "model.hpp"
#include "actions.hpp"
namespace paws {
struct PlaySession {
    int type{}, contacts{}, tosses{};
    double x{}, y{}, vx{}, vy{}, angle{}, age{}, wait{}, look{}, origin{};
    bool flying() const { return type == ToyButterfly || type == ToyFeather || type == ToyLaser; }
    int frame() const {
        double cycles = flying() ? age * (type == ToyButterfly ? 3.1 : 1.5) : angle;
        return int(std::floor(std::abs(cycles) * 12)) % 12;
    }
    void toss(Cat& cat) {
        double n = cat.n, mid = (cat.area.x + cat.area.right) * .5;
        double dir = cat.x + .5 * n < mid ? 1. : -1.;
        x = cat.x + (.5 + .36 * dir) * n;
        y = cat.floor() + .43 * n;
        vx = dir * n * (type == ToyYarn ? 1.35 : 1.55);
        vy = -n * (type == ToyYarn ? 1.55 : 3.3);
        wait = .55;
        ++tosses;
        cat.facing = int(dir);
        cat.begin(flying() ? Listen : Bat);
    }
    void start(int chosen, Cat& cat) {
        *this = {};
        type = chosen;
        origin = cat.x + cat.n * .5;
        toss(cat);
    }
    bool step(Cat& c, double dt, double pointerX, double pointerY) {
        if (!type || dt <= 0)
            return type != 0;
        age += dt;
        if (age >= 20 || c.pinned || c.reduced)
            return false;
        double n = c.n, ground = c.area.bottom, margin = std::min(n * .45, std::max(6., n * .20));
        double left = c.area.x + margin, right = c.area.right - margin;
        wait = std::max(0., wait - dt);
        look = std::max(0., look - dt);
        if (!flying()) {
            const double g = 8.2 * n;
            const double floor = ground - margin;
            double old = x;
            x += vx * dt;
            if (x < left || x > right)
                vx = -vx * .76;
            x = std::clamp(x, left, right);
            angle += (x - old) / (2 * margin * 3.14159265359);
            y += vy * dt + g * dt * dt * .5;
            vy += g * dt;
            if (y >= floor) {
                y = floor;
                if (vy > n * .52)
                    vx *= .82;
                vy = vy > n * .52 ? -vy * (type == ToyBall ? .61 : .29) : 0;
                vx *= std::exp(-dt * (type == ToyBall ? 1.3 : 2.4));
            }
        } else {
            double goalX = pointerX, goalY = pointerY;
            if (type == ToyButterfly) {
                goalX = origin + n * (1.9 * std::sin(age * 1.23) + .48 * std::sin(age * 3.7));
                goalY = ground - n * (.88 + .48 * std::cos(age * 2.4));
            } else if (type == ToyFeather) {
                goalX = origin + n * 1.62 * std::sin(age * 1.72);
                goalY = ground - n * (.35 + 1.17 * std::pow(.5 + .5 * std::sin(age * 2.3), 2));
            }
            goalY = std::clamp(goalY, ground - 1.62 * n, ground - margin);
            double mix = 1 - std::exp(-dt * (type == ToyLaser ? 13. : 7.5));
            x += (std::clamp(goalX, left, right) - x) * mix;
            y += (goalY - y) * mix;
        }
        y = std::clamp(y, c.area.y + margin, ground - margin);
        double delta = x - (c.x + n * .5);
        if (wait <= 0 && !c.airborne() && c.pose != Land) {
            if (std::abs(delta) < .54 * n) {
                ++contacts;
                if (!flying()) {
                    vx = n * (x < (left + right) * .5 ? 1. : -1.) * (type == ToyBall ? 1.75 : 1.45);
                    vy = -n * (type == ToyBall ? 3.1 : 1.35);
                    c.facing = vx > 0 ? 1 : -1;
                    c.begin(Bat);
                } else {
                    if (std::abs(delta) > n * .1)
                        c.facing = delta > 0 ? 1 : -1;
                    if (y < ground - n * 1.02) {
                        c.begin(Jump);
                        c.airVX = std::clamp(delta * 1.4, -n * .65, n * .65);
                    } else
                        c.begin(Reach);
                }
                wait = .82;
            } else if (c.pose != Pivot && look <= 0) {
                if (delta * c.facing < 0) {
                    c.turn();
                    look = .46;
                } else {
                    Pose pace = std::abs(delta) > n * .95 ? Run : Walk;
                    if (c.pose != pace)
                        c.begin(pace);
                    look = .16;
                }
            }
        }
        return true;
    }
};
} // namespace paws
