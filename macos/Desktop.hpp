#pragma once
#include "games.hpp"
#include "gesture.hpp"
#include "together.hpp"
#include <array>
namespace tiny_mac {
using namespace paws;
struct Box {
    int x{}, y{}, width{}, height{};
    Area work() const { return {x, -y - height, x + width, -y}; }
    static double cocoaY(const Cat& c) { return -c.y - c.n; }
    bool usable() const { return width >= 24 && height >= 24; }
};
struct Desktop {
    struct Pet {
        Cat c;
        double last{}, next{};
        Shake shake;
        Flick flick;
        bool pressed{}, carrying{}, shakable{};
        double grabX{}, grabY{}, pressX{}, pressY{}, nextShake{};
    };
    std::array<Pet, SpeciesCount> pets{};
    std::array<int, SpeciesCount> activity{1, 1, 1, 1, 1};
    void setActivity(int id, int level) {
        if (id < 0 || id >= SpeciesCount || level < 0 || level > 2)
            return;
        constexpr double speeds[] = {.75, 1., 1.23};
        activity[id] = level;
        pets[id].c.speed = speeds[level];
    }
    unsigned mask = 1;
    int units = 64, mode = 1, shakeLevel = 1;
    bool paused{}, hidden{}, suspended{}, lowPower{}, pinned{}, reduce{}, social = true, avoid{},
                                                                          momentum = true;
    Together pair;
    PlaySession toy;
    int player = -1;
    double nextInvite{};
    bool live(int id) const { return id >= 0 && id < SpeciesCount && (mask & (1u << id)); }
    bool blocked() const { return hidden || suspended || paused; }
    void start(Box frame, double t, unsigned seed) {
        pair = {};
        player = -1;
        toy = {};
        for (int i = 0; i < SpeciesCount; i++) {
            auto& p = pets[i];
            p = Pet{};
            p.c.species = Species(i);
            setActivity(i, activity[i]);
            p.c.seed = (seed + 98317 * i) | 1;
            p.c.pinned = pinned;
            p.c.reduced = reduce;
            auto a = frame.work();
            p.c.fit(a, a.size(units, 96), true);
            p.c.x = a.x + (.20 + i * .15) * (a.right - a.x - p.c.n);
            p.c.facing = (i % 2) ? -1 : 1;
            p.c.begin(i || pinned || reduce ? Sit : Walk);
            p.last = p.next = t;
        }
        nextInvite = t + 5;
    }
    void stopPair(double t) {
        if (pair.active()) {
            auto& l = pets[pair.left];
            auto& r = pets[pair.right];
            pair.finish(l.c, r.c);
            l.last = l.next = r.last = r.next = t;
            nextInvite = t + 23;
        }
    }
    void cancel(double t) {
        stopPair(t);
        player = -1;
        toy = {};
        for (auto& p : pets) {
            if (p.carrying)
                p.c.drop(false);
            p.carrying = p.pressed = false;
            p.last = p.next = t;
            p.c.pinned = pinned;
            p.c.reduced = reduce;
            if ((pinned || reduce) && (p.c.pose == Run || p.c.pose == Walk))
                p.c.begin(Sit);
        }
    }
    void place(int i, Box frame, double t) {
        if (!frame.usable())
            return;
        auto a = frame.work();
        auto& p = pets[i];
        p.c.fit(a, a.size(units, 96));
        p.last = p.next = t;
    }
    bool beginPair(int id, double t, bool automatic, bool preview = false) {
        if (blocked() || !live(id) || player >= 0 || pair.active() || pinned || reduce ||
            (automatic && (!social || mode == 0 || lowPower || t < nextInvite)))
            return false;
        auto& pet = pets[id];
        if (pet.pressed || !Together::available(pet.c) || (automatic && pet.c.socialWait > 0))
            return false;
        int partner = -1;
        double best = 1e8;
        for (int k = 0; k < SpeciesCount; k++) {
            auto& other = pets[k];
            if (!live(k) || id == k || other.pressed || !Together::available(other.c) ||
                other.c.area.x != pet.c.area.x || other.c.area.right != pet.c.area.right ||
                other.c.area.bottom != pet.c.area.bottom || (automatic && other.c.socialWait > 0))
                continue;
            double d = std::abs(Together::centre(other.c) - Together::centre(pet.c));
            if (d < best && (!automatic || d < 3.6 * pet.c.n)) {
                partner = k;
                best = d;
            }
        }
        if (partner < 0)
            return false;
        int a = id, b = partner;
        if (pets[a].c.x > pets[b].c.x)
            std::swap(a, b);
        auto& l = pets[a];
        auto& r = pets[b];
        int lo = l.c.area.x, hi = l.c.area.right;
        for (int i = 0; i < SpeciesCount; i++) {
            const auto& third = pets[i].c;
            if (!live(i) || i == a || i == b || third.area.bottom != l.c.area.bottom)
                continue;
            if (third.x + third.n <= l.c.x)
                lo = std::max(lo, int(std::ceil(third.x + third.n)));
            else if (third.x >= r.c.x + r.c.n)
                hi = std::min(hi, int(third.x));
            else
                return false;
        }
        Together next;
        if (!next.startPair(l.c, r.c, a, b, lo, hi))
            return false;
        if (preview)
            return true;
        pair = next;
        l.last = l.next = r.last = r.next = t;
        pair.step(l.c, r.c, 0);
        return true;
    }
    bool interrupted() const {
        if (!pair.active())
            return false;
        if (!live(pair.left) || !live(pair.right))
            return true;
        auto& l = pets[pair.left].c;
        auto& r = pets[pair.right].c;
        for (int k = 0; k < SpeciesCount; ++k) {
            const auto& c = pets[k].c;
            if (live(k) && !pair.owns(k) && c.area.bottom == l.area.bottom &&
                c.x + c.n > l.x + .1 * l.n && c.x < r.x + .9 * r.n)
                return true;
        }
        return false;
    }
    void press(int id, double x, double y, double t) {
        if (blocked() || !live(id))
            return;
        stopPair(t);
        auto& p = pets[id];
        p.pressed = true;
        p.carrying = false;
        p.pressX = x;
        p.pressY = y;
        p.grabX = x - p.c.x;
        p.grabY = -y - p.c.y;
        restartStroke(p.flick, p.shake, x, -y, t, 96, unsigned(shakeLevel));
        p.shakable = shakeLevel && !reduce && t >= p.nextShake;
        p.last = p.next = t;
    }
    void drag(int id, Box screen, double x, double y, double t) {
        if (blocked() || !live(id) || !screen.usable())
            return;
        auto& p = pets[id];
        if (!p.pressed)
            return;
        if (!p.carrying) {
            if (std::hypot(x - p.pressX, y - p.pressY) < 2)
                return;
            p.carrying = true;
            if (player == id) {
                player = -1;
                toy = {};
            }
            p.c.carry(false);
        }
        Area work = screen.work();
        if (work.x != p.c.area.x || work.y != p.c.area.y || work.right != p.c.area.right ||
            work.bottom != p.c.area.bottom) {
            place(id, screen, t);
            restartStroke(p.flick, p.shake, x, -y, t, 96, unsigned(shakeLevel));
        }
        p.flick.record(x, t);
        if (p.shakable && !p.c.shaken && p.shake.feed(x, -y, t)) {
            p.c.carry(true);
            p.nextShake = t + 3.5;
        }
        p.c.x = x - p.grabX;
        p.c.y = -y - p.grabY;
        p.c.bound();
        p.next = t;
    }
    void release(int id, int clicks, double t) {
        if (!live(id))
            return;
        auto& p = pets[id];
        if (!p.pressed)
            return;
        p.pressed = false;
        if (p.carrying)
            p.c.drop(true, momentum && !p.shake.reversals ? p.flick.release(t, p.c.n) : 0);
        else if (!p.c.airborne() && !blocked()) {
            if (player == id)
                toy.toss(p.c);
            else
                p.c.begin(p.c.pose == Sleeping ? Wake : clicks >= 2 && !reduce ? Play : Happy);
        }
        p.carrying = false;
        p.last = p.next = t;
    }
    // Used both when AppKit opens the actions menu and when it dispatches the choice.
    // The second check matters because an animal can fall asleep while the menu is open.
    bool offered(int id, int cmd) {
        if (!live(id) || blocked() || pets[id].pressed)
            return false;
        auto& c = pets[id].c;
        if (cmd == EndGame)
            return player == id || pair.owns(id);
        if (cmd == WakeUp)
            return c.pose == Sleeping;
        if (c.airborne() || c.pose == Sleeping)
            return false;
        if (cmd == TogetherNow)
            return beginPair(id, 0, false, true);
        if (cmd == WalkNow || cmd == RunNow || cmd == JumpNow || (cmd >= ToyBall && cmd <= ToyLaser))
            return !pinned && !reduce;
        return cmd == Nap || cmd == SitNow || cmd == NuzzleNow || cmd == BowNow || cmd == FeedNow;
    }
    void command(int id, int cmd, double t) {
        if (!offered(id, cmd))
            return;
        if (cmd == TogetherNow) {
            beginPair(id, t, false);
            return;
        }
        if (pair.owns(id) || (cmd >= ToyBall && cmd <= ToyLaser))
            stopPair(t);
        if (id == player || (cmd >= ToyBall && cmd <= ToyLaser)) {
            player = -1;
            toy = {};
        }
        auto& p = pets[id];
        auto& c = p.c;
        p.last = p.next = t;
        if (cmd == EndGame || c.airborne())
            return;
        if (cmd >= ToyBall && cmd <= ToyLaser) {
            if (!pinned && !reduce) {
                player = id;
                toy.start(cmd, c);
            }
            return;
        }
        switch (cmd) {
        case WalkNow:
            c.requestGait(Walk);
            break;
        case RunNow:
            c.requestGait(Run);
            break;
        case SitNow:
            c.easeTo(Sit);
            break;
        case JumpNow:
            if (!pinned && !reduce)
                c.begin(Jump);
            break;
        case WakeUp:
            c.begin(Wake);
            break;
        case Nap:
            c.nap();
            break;
        case NuzzleNow:
            c.begin(Nuzzle);
            break;
        case BowNow:
            c.begin(Bow);
            break;
        case FeedNow:
            c.begin(Eat);
            break;
        default:
            break;
        }
    }
    // Called on a one-shot scene deadline. The caller supplies the pointer only
    // for opt-in avoidance or a user-started laser game.
    double tick(double t, double pointerX = 0, double pointerY = 0) {
        if (blocked())
            return 0;
        if (interrupted())
            stopPair(t);
        double soon = 1e20;
        for (int i = 0; i < SpeciesCount; i++)
            if (live(i)) {
                auto& p = pets[i];
                auto& c = p.c;
                if (pair.active() && i == pair.right)
                    continue;
                if (p.pressed && !p.carrying)
                    continue;
                if (p.next <= t + .0002) {
                    double dt = std::clamp(t - p.last, 0., c.pose == Sleeping ? 200. : c.reduced ? 1.5 : .55);
                    p.last = t;
                    if (pair.active() && i == pair.left) {
                        auto& r = pets[pair.right];
                        if (!pair.step(c, r.c, std::min(dt, .15)) || interrupted())
                            stopPair(t);
                        else
                            r.last = t;
                    } else if (p.carrying)
                        c.clock += dt;
                    else {
                        if (avoid && player != i)
                            c.makeRoom(pointerX, -pointerY);
                        c.advance(dt);
                        if (i == player) {
                            if (!toy.step(c, std::min(dt, .14), pointerX, -pointerY)) {
                                player = -1;
                                toy = {};
                                if (!c.airborne())
                                    c.begin(Happy);
                            }
                        } else if ((mask & (mask - 1)) && (c.pose == Walk || c.pose == Run)) {
                            if (t >= nextInvite && social && !pair.active() && mode && !lowPower) {
                                if (!beginPair(i, t, true))
                                    nextInvite = t + 2.5;
                            }
                            if (!pair.owns(i))
                                for (int k = 0; k < SpeciesCount; k++)
                                    if (live(k) && k != i && !pets[k].pressed && c.meet(pets[k].c))
                                        break;
                        }
                    }
                    int ms = p.carrying ? 80 : c.delay(mode, lowPower);
                    if (pair.owns(i) || i == player)
                        ms = lowPower || mode == 0 ? 83 : mode == 3 ? 17 : 42;
                    p.next = ms ? t + ms / 1000. : 1e20;
                }
                soon = std::min(soon, p.next);
            }
        return soon >= 1e19 ? 0 : std::max(.004, soon - t);
    }
};
} // namespace tiny_mac
