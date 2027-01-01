// Headless event-time stress test of the shared C++ engine and the macOS adapter.
// A simulated day does not measure wall-clock endurance, resource usage or AppKit.
#include "Desktop.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>

using namespace tiny_mac;

namespace {
constexpr double day = 86400.;
constexpr Box screens[] = {
    {0, 52, 1512, 890}, {-1440, -84, 1440, 876}, {0, 1010, 2560, 1540}, {0, 25, 1024, 715}};
constexpr int sizes[] = {32, 48, 64, 96, 128};

struct Trial {
    Desktop world;
    unsigned rng;
    unsigned seed;
    int scenario;
    double t{}, alarm{}, event{};
    int edits{}, moves{}, carries{}, shakes{}, recovered{}, naps{}, turns{}, invites{}, crossed{},
        hiddenCalls{}, pausedCalls{}, awayCalls{}, lowCalls{}, resize{}, changes{}, empty{};
    int toys[5]{};
    std::uint64_t ticks{}, active{}, walking{}, asleep{};
    int screen[SpeciesCount]{};

    Trial(unsigned value, int id) : rng(value), seed(value), scenario(id) {}
    unsigned next(unsigned count) {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng % count;
    }
    [[noreturn]] void fail(const char* name, int i) const {
        std::fprintf(stderr, "FAIL case=%d seed=%u t=%.6f event=%d slot=%d reason=%s\n", scenario, seed, t,
                     edits, i, name);
        if (i >= 0 && i < SpeciesCount) {
            const Cat& c = world.pets[i].c;
            std::fprintf(stderr,
                         "pose=%d previous=%d n=%d x=%.8f y=%.8f work=%d,%d,%d,%d phase=%.8f "
                         "timer=%.8f life=%.8f\n",
                         int(c.pose), int(c.previous), c.n, c.x, c.y, c.area.x, c.area.y, c.area.right,
                         c.area.bottom, c.phase, c.clock, c.life);
        }
        std::exit(1);
    }
    void require(bool ok, const char* what, int id = -1) const {
        if (!ok)
            fail(what, id);
    }
    void state(int i) {
        const auto& p = world.pets[i];
        const auto& c = p.c;
        const Area& a = c.area;
        require(c.species == i && c.pose >= Walk && c.pose < Count, "identity", i);
        require(std::isfinite(c.x) && std::isfinite(c.y) && std::isfinite(c.phase) &&
                    std::isfinite(c.clock) && std::isfinite(c.life) && std::isfinite(c.velocity) &&
                    std::isfinite(c.airVX) && std::isfinite(c.drift) && std::isfinite(p.next) &&
                    std::isfinite(p.last),
                "finite", i);
        require(c.x >= a.x - .00001 && c.x + c.n <= a.right + .00001 && c.y >= a.y - .00001 &&
                    c.y + c.n <= a.bottom + .00001,
                "inside workspace", i);
        require(c.n == a.size(world.units, 96) && c.n > 0, "logical size", i);
        require(c.airborne() || std::abs(c.y - c.floor()) < .00001, "floor", i);
        require((c.direction() == -1 || c.direction() == 1) && c.phase >= 0 && c.phase < 1 && c.life > 0 &&
                    c.clock >= 0,
                "orientation, clock and phase", i);
        require(c.energy >= 0 && c.energy <= 1 && c.curiosity >= 0 && c.curiosity <= 1 && c.happiness >= 0 &&
                    c.happiness <= 1,
                "personality bounds", i);
        require(c.sprite() >= 0 && c.sprite() < first(Count), "valid frame", i);
        require(p.carrying == (c.pose == Carry) && (!p.carrying || p.pressed), "carry state", i);
        if (c.pose == Walk || c.pose == Run)
            ++walking;
        if (c.pose == Sleeping)
            ++asleep;
        if (c.pose == Dizzy)
            ++shakes;
        if (c.pose != Dizzy && c.previous == Dizzy)
            ++recovered;
        if (c.pose == Pivot)
            ++turns;
        ++active;
    }
    using Snapshot = std::array<std::array<double, 11>, SpeciesCount>;
    Snapshot positions() const {
        Snapshot result{};
        for (int i = 0; i < SpeciesCount; ++i) {
            const auto& p = world.pets[i];
            const auto& c = p.c;
            result[i] = {c.x,
                         c.y,
                         c.clock,
                         c.phase,
                         c.energy,
                         c.life,
                         double(c.pose),
                         double(c.seed),
                         double(c.facing),
                         p.next,
                         p.last};
        }
        return result;
    }
    void refresh() {
        Snapshot previous{};
        bool stopped = world.blocked();
        if (stopped)
            previous = positions();
        bool oldPair = world.pair.active();
        double wait = world.tick(t, 1730. * std::sin(t * .9), 178. + 501. * std::sin(t * .35));
        ++ticks;
        require(std::isfinite(wait) && (wait == 0 || wait >= .004), "one-shot deadline");
        if (world.blocked() || !world.mask)
            require(wait == 0, "suspended timer");
        if (stopped)
            require(previous == positions(), "no progression while suspended");
        if (!world.mask)
            ++empty;
        if (world.hidden)
            ++hiddenCalls;
        if (world.paused)
            ++pausedCalls;
        if (world.suspended)
            ++awayCalls;
        if (world.lowPower)
            ++lowCalls;
        if (world.pair.active()) {
            if (!oldPair)
                ++invites;
            const int l = world.pair.left, r = world.pair.right;
            require(l != r && world.live(l) && world.live(r) && world.player == -1, "valid pair ownership");
            require(world.pets[l].c.x < world.pets[r].c.x, "order of paired pets");
        }
        if (world.player >= 0) {
            require(world.live(world.player) && world.toy.type >= ToyBall && world.toy.type <= ToyLaser &&
                        !world.pair.active(),
                    "valid toy ownership");
            require(std::isfinite(world.toy.x) && std::isfinite(world.toy.y) && world.toy.frame() >= 0 &&
                        world.toy.frame() < 12,
                    "toy state");
        }
        for (int i = 0; i < SpeciesCount; ++i)
            if (world.live(i))
                state(i);
        alarm = wait == 0 ? day + 1 : t + wait;
    }
    void interact() {
        ++edits;
        const int i = int(next(SpeciesCount));
        auto& c = world.pets[i].c;
        auto point = [&] { world.press(i, c.x + c.n * .5, Box::cocoaY(c) + c.n * .5, t); };
        auto choice = next(44);
        if (choice < 12) {
            constexpr int actions[] = {WalkNow, RunNow,      SitNow,  JumpNow,   FeedNow, Nap,
                                       WakeUp,  TogetherNow, EndGame, NuzzleNow, BowNow,  RunNow};
            auto cmd = actions[choice];
            if (world.offered(i, cmd)) {
                if (cmd == Nap)
                    ++naps;
                if (cmd == TogetherNow)
                    ++invites;
            }
            world.command(i, cmd, t);
        } else if (choice < 17) {
            int toy = int(choice - 12);
            world.command(i, ToyBall + toy, t);
            if (world.player == i && world.toy.type == ToyBall + toy)
                ++toys[toy];
        } else if (choice < 24) {
            if (world.blocked() || !world.live(i))
                return;
            const auto held = c.x;
            point();
            if (choice < 22) {
                int dest = int(next(4));
                if (screen[i] != dest)
                    ++crossed;
                screen[i] = dest;
                auto space = screens[dest];
                refresh();
                for (int k = 0; k < 8; ++k) {
                    const double inputTime = t + .06;
                    while (alarm < inputTime) {
                        require(alarm > t, "drag deadline progress");
                        t = alarm;
                        refresh();
                    }
                    t = inputTime;
                    double x = space.x + space.width * .5 + (k % 2 ? -100 : 100);
                    if (choice & 1)
                        x = space.x + k * (space.width / 7.);
                    world.drag(i, space, x, space.y + 201, t);
                    require(world.pets[i].carrying, "drag begins", i);
                    ++carries;
                    refresh();
                }
            }
            world.release(i, choice == 22 ? 2 : 1, t);
            if (c.x != held)
                ++moves;
        } else {
            switch (choice) {
            case 24:
                world.hidden = !world.hidden;
                break;
            case 25:
                world.suspended = !world.suspended;
                break;
            case 26:
                world.paused = !world.paused;
                break;
            case 27:
                world.reduce = !world.reduce;
                break;
            case 28:
                world.pinned = !world.pinned;
                break;
            case 29:
                world.lowPower = !world.lowPower;
                break;
            case 30:
                world.avoid = !world.avoid;
                break;
            case 31:
                world.social = !world.social;
                break;
            case 32:
                world.momentum = !world.momentum;
                break;
            case 33:
                world.shakeLevel = int(next(4));
                break;
            case 34:
                world.setActivity(i, int(next(3)));
                break;
            case 35:
                world.mode = int(next(4));
                break;
            case 36:
            case 37:
                world.units = sizes[next(5)];
                world.cancel(t);
                for (int k = 0; k < SpeciesCount; ++k)
                    world.place(k, screens[screen[k]], t);
                ++resize;
                break;
            case 38:
            case 39:
            case 40:
                world.mask ^= 1u << i;
                if (world.live(i))
                    c.begin(world.pinned || world.reduce ? Sit : Idle);
                ++changes;
                break;
            default:
                world.hidden = world.suspended = world.paused = false;
                world.pinned = world.reduce = false;
                break;
            }
            world.cancel(t);
        }
    }
    void run() {
        world.mask = scenario == 0 ? 1 : scenario == 1 ? 3 : 31;
        world.mode = scenario == 0 ? 0 : scenario == 2 ? 2 : 1;
        world.start(screens[0], 0, seed);
        event = scenario == 3 ? 1 : day + 1;
        refresh();
        while (std::min(alarm, event) <= day) {
            const double previous = t;
            if (event <= alarm) {
                t = event;
                interact();
                event = t + 1. + next(3500) / 1000.;
                // Leave room for all eight drag samples, including intervening timer callbacks.
                if (event > day - .5)
                    event = day + 1;
            } else
                t = alarm;
            require(t > previous, "time progress");
            refresh();
        }
        require(alarm > day && event > day && t <= day, "full horizon");
        t = day;
        if (scenario < 3)
            require(walking > 100 && asleep > 100 && ticks > 1000 && turns > 0, "autonomous motion");
        if (scenario == 3) {
            require(edits > 25000 && moves > 0 && carries > 0 && shakes > 0 && recovered > 0 && crossed > 0 &&
                        resize > 0 && changes > 0 && empty > 0 && lowCalls && pausedCalls && hiddenCalls &&
                        awayCalls,
                    "interaction coverage");
            for (int count : toys)
                require(count > 0, "toy coverage");
        }
        std::printf(
            "case=%d virtual_s=%.0f seed=%u ticks=%llu inspected=%llu gait=%llu sleep=%llu "
            "pivot_samples=%d pairs=%d events=%d resize=%d switches=%d crossed=%d moves=%d "
            "carry=%d dizzy_samples=%d recovery_samples=%d hidden=%d pause=%d away=%d low=%d empty=%d "
            "toys=%d,%d,%d,%d,%d\n",
            scenario, t, seed, (unsigned long long)ticks, (unsigned long long)active,
            (unsigned long long)walking, (unsigned long long)asleep, turns, invites, edits, resize, changes,
            crossed, moves, carries, shakes, recovered, hiddenCalls, pausedCalls, awayCalls, lowCalls, empty,
            toys[0], toys[1], toys[2], toys[3], toys[4]);
        std::fflush(stdout);
    }
};
} // namespace

int main(int argc, char** argv) {
    const bool extended = argc == 2 && !std::strcmp(argv[1], "--extended");
    if (argc > 1 && !extended)
        return 2;
    for (unsigned round = 0; round < (extended ? 9u : 1u); ++round) {
        for (int k = 0; k < 4; ++k)
            Trial(78137u + 93251u * k + round * 1600303u, k).run();
        std::puts("PASS four independent virtual days, CPU model only");
    }
}
