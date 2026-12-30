#pragma once
#include "poses.hpp"
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace paws {
struct Area {
    int x = 0, y = 0, right = 1920, bottom = 1040;
    int size(int units, int dpi) const {
        return std::min(
            {(std::clamp(units, 24, 160) * std::clamp(dpi, 48, 768) + 48) / 96, right - x, bottom - y});
    }
};
struct Gates {
    bool hidden{}, paused{}, locked{}, off{}, suspended{}, fullscreen{};
    bool invisible() const { return hidden || locked || off || suspended || fullscreen; }
    bool frozen() const { return invisible() || paused; }
};
struct Cat {
    Area area;
    double x{}, y{}, velocity{}, clock{}, life{}, phase{}, rest{}, energy = .8, curiosity = .6,
                                                                   happiness = .6;
    int facing = 1, n = 64;
    uint32_t seed = 1;
    bool pinned{}, reduced{}, manualNap{};
    Pose pose = Walk, previous = Idle;
    Species species = Ginger;
    bool shaken = false, afterShake = false;
    double speed = 1., tempo = 1., socialWait = 0., sniffWait = 0.;
    int pendingFacing = 0;
    double airVX{};
    // Integrate the ease-in curve rather than sampling its last point. This keeps
    // the distance almost independent of the selected presentation rate.
    static double rampArea(double t, double duration) {
        if (t <= 0)
            return 0;
        if (t >= duration)
            return t - duration * .5;
        double f = t / duration;
        return duration * f * f * f * (1 - .5 * f);
    }
    static double travelTime(double t, double life, bool run) {
        double up = run ? .21 : .31, down = run ? .30 : .39;
        t = std::clamp(t, 0., life);
        if (t <= life - down)
            return rampArea(t, up);
        return life - (up + down) * .5 - rampArea(life - t, down);
    }
    void carry(bool dizzy) {
        if (pose != Carry)
            begin(Carry);
        shaken = dizzy && !reduced;
    }
    void drop(bool released) {
        bool dizzy = shaken && released && !reduced;
        begin(Fall);
        afterShake = dizzy;
    }
    // Two pets on the same ledge. Yield before contact, including while running.
    // Only the approaching animal changes state. A sleeping neighbour is never woken.
    bool meet(const Cat& other) {
        if ((pose != Walk && pose != Run) || pinned || reduced || other.airborne() ||
            std::abs(area.bottom - other.area.bottom) > std::min(n, other.n) * .18)
            return false;
        double gap = (other.x + other.n * .5 - x - n * .5) * facing;
        double width = (n + other.n) * .5;
        if (gap <= 0 || gap > width * (pose == Run ? 1.14 : .97))
            return false;
        bool crowded = gap < width * .76;
        if (socialWait > 0 && !crowded)
            return false;
        double behind = facing > 0 ? x - area.x : area.right - x - n;
        socialWait = 9 + random() * 8;
        if (behind < width * .25)
            begin(Sit);
        else if (crowded || pose == Run || other.pose == Sleeping || other.pinned || other.pose == Walk ||
                 other.pose == Run || random() < .45)
            turn();
        else
            begin(random() < .5 ? Bat : Listen);
        return true;
    }
    void turn() {
        pendingFacing = -facing;
        begin(Pivot);
    }
    int direction() const { return pose == Pivot && clock >= life * .5 ? pendingFacing : facing; }
    static double smooth(double t) {
        t = std::clamp(t, 0., 1.);
        return t * t * (3 - 2 * t);
    }
    double random() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed / 4294967296.;
    }
    int floor() const { return area.bottom - n; }
    bool airborne() const { return pose == Jump || pose == Fall || pose == Carry; }
    void bound() {
        x = std::clamp(x, double(area.x), double(area.right - n));
        y = std::clamp(y, double(area.y), double(floor()));
    }
    void fit(Area a, int size, bool initial = false) {
        x = initial ? a.x + (a.right - a.x - size) * .31 : x + (n - size) * .5;
        n = size;
        area = a;
        if (!airborne() || initial)
            y = floor();
        bound();
    }
    double length(Pose p) {
        switch (p) {
        case Wiggle:
            return .60;
        case Reach:
            return .86;
        case ShakeOff:
            return .64;
        case Walk:
            return 4 + random() * 6;
        case Run:
            return 1.8 + 2 * random();
        case Sit:
            return 6 + random() * 10;
        case Idle:
            return 3 + random() * 4;
        case Sleeping:
            return manualNap ? 1e10 : 55 + random() * 120;
        case Wake:
            return .84;
        case Land:
            return .31;
        case Jump:
        case Fall:
        case Carry:
            return 1e10;
        case Yawn:
            return 1.5;
        case Stretch:
            return 1.7;
        case Groom:
            return 2.6;
        case Happy:
            return 1.25;
        case Dizzy:
            return 2.1;
        case Pivot:
            return .44;
        case Sniff:
            return 1.52;
        case Crouch:
            return .55;
        case Listen:
            return 1.4;
        case Eat:
            return 2.25;
        case Tuck:
            return .55;
        case Bat:
            return 1.05;
        case Hop:
            return .78;
        case Play:
            return 1.1;
        default:
            return 3;
        }
    }
    void begin(Pose p) {
        // A second request for the same gait means "keep going". Retain contact phase
        // and speed, including the mirrored ramp when a request interrupts braking.
        if ((p == Walk || p == Run) && pose == p && life > 0) {
            const double up = p == Run ? .21 : .31, down = p == Run ? .30 : .39;
            if (life - clock < down)
                clock = up * std::clamp((life - clock) / down, 0., 1.);
            else
                clock = std::min(clock, up);
            life = clock + length(p);
            return;
        }
        if (p == Happy && pose == Happy && clock < .95)
            return;
        if (p != Sleeping)
            manualNap = false;
        if (pose == Pivot && p != Pivot)
            facing = direction();
        if (p != Fall && p != Land)
            afterShake = false;
        if (p != Carry)
            shaken = false;
        if (p == Walk || p == Run) {
            if (pose != p) {
                constexpr double pace[] = {1., .83, 1.13, .72, .94};
                tempo = pace[species] * (.92 + .16 * random());
            }
        }
        previous = pose;
        pose = p;
        clock = 0;
        life = length(p);
        if (p != Walk && p != Run)
            phase = 0;
        if (!airborne())
            y = floor();
        velocity = p == Jump ? -5.6 * n : 0;
        airVX = p == Jump && !pinned ? facing * n *
                                           (previous == Run      ? 1.64
                                            : previous == Wiggle ? 1.33
                                                                 : .85)
                                     : 0;

        if (p == Happy || p == Play)
            happiness = std::min(1., happiness + .18);
        bound();
    }
    void requestGait(Pose p) {
        if (pinned || reduced || airborne())
            return;
        begin(p);
        // Deliberate play commands should sustain a short dash before resting.
        if (p == Run)
            life = std::max(life, clock + 3.);
    }
    void nap() {
        manualNap = true;
        begin(Sleeping);
    }
    void decide() {
        switch (pose) {
        case Wiggle:
            begin(pinned || reduced ? Sit : Jump);
            return;
        case Reach:
            begin(Happy);
            return;
        case ShakeOff:
            begin(Idle);
            return;
        case Sleeping:
            begin(Wake);
            return;
        case Wake:
            begin(Stretch);
            return;
        case Yawn:
            begin(Sleeping);
            return;
        case Play:
            begin(reduced || pinned ? Happy : Jump);
            return;
        case Pivot:
            facing = pendingFacing;
            begin(pinned || reduced ? Sit : Walk);
            return;
        case Sniff:
            begin(random() < .5 ? Listen : Idle);
            return;
        case Listen:
            begin(pinned || reduced ? Sit : random() < .35 ? Reach : Bat);
            return;
        case Bat:
            begin(Idle);
            return;
        case Eat:
            begin(Happy);
            return;
        case Hop:
            begin(Idle);
            return;
        case Crouch:
            begin(pinned || reduced ? Sit : Jump);
            return;
        case Tuck:
            begin(Yawn);
            return;
        case Dizzy:
            begin(Sit);
            return;
        case Land:
            begin(afterShake && !reduced ? Dizzy : Idle);
            return;
        case Run:
            begin(Sit);
            return;
        default:
            break;
        }
        if (energy < .22) {
            begin(Yawn);
            return;
        }
        double dice = random();
        if (!pinned && !reduced && random() < .19 && previous != Pivot) {
            turn();
            return;
        }
        if (!reduced && sniffWait <= 0 && random() < .41) {
            sniffWait = 11 + random() * 14;
            if (energy < .38) {
                begin(Tuck);
                return;
            }
            double pick = random();
            begin(pick < .32   ? Sniff
                  : pick < .56 ? Listen
                  : pick < .78 ? Bat
                  : pinned     ? Groom
                  : pick < .83 ? Crouch
                  : pick < .89 ? Wiggle
                  : pick < .94 ? ShakeOff
                               : Hop);
            return;
        }
        if (dice < .09 && rest <= 0 && !reduced) {
            begin(Play);
            rest = 30;
            return;
        }
        if (dice < .23 && pose != Groom) {
            begin(Groom);
            return;
        }
        if (dice < .32 + curiosity * .1 && pose != Idle) {
            begin(Idle);
            return;
        }
        if (dice < .55 || pinned || reduced || pose == Walk) {
            begin(Sit);
            return;
        }
        if (dice > .97 - happiness * .11 && rest <= 0) {
            begin(Run);
            rest = 22;
            return;
        }
        begin(Walk);
    }
    void advance(double dt) {
        if (dt <= 0 || pose == Carry)
            return;
        clock += dt;
        sniffWait = std::max(0., sniffWait - dt);
        socialWait = std::max(0., socialWait - dt);
        rest = std::max(0., rest - dt);
        const bool running = pose == Run;
        energy = std::clamp(energy + dt * (pose == Sleeping ? .017
                                           : running        ? -.038
                                           : pose == Walk   ? -.012
                                                            : -.004),
                            0., 1.);
        curiosity = std::clamp(curiosity + dt * (pose == Sit ? .013 : -.004), .2, 1.);
        happiness = std::max(.25, happiness - .001 * dt);
        if ((pose == Walk || running) && !pinned && !reduced) {
            const double before = travelTime(clock - dt, life, running);
            const double after = travelTime(clock, life, running);
            double ramp = std::max(0., after - before) / dt;
            double remaining = facing > 0 ? area.right - n - x : x - area.x;
            if (remaining > 0 && remaining < n * .32)
                ramp *= .24 + .76 * smooth(remaining / (n * .32));
            // Very small pace changes follow the stride. Feet remain anchored to distance.
            const double wave = 1 + .026 * std::sin(phase * 12.566370614);
            double step = n * (running ? 1.58 : .53) * tempo * speed * dt * ramp * wave;
            auto was = x;
            x += step * facing;
            bound();
            phase += std::abs(x - was) * side / (n * stride(running));
            phase -= std::floor(phase);
            if ((x <= area.x && facing < 0) || (x >= area.right - n && facing > 0)) {
                if (!pinned && !reduced && was > area.x && was < area.right - n)
                    turn();
                else {
                    facing = -facing;
                    begin(Sit);
                }
                return;
            }
        }
        if (pose == Jump || pose == Fall) {
            double t = dt;
            if (pose == Jump)
                t = std::min(dt, std::max(0., clock - .075));
            if (!pinned)
                x += airVX * t;
            const double gravity = 14 * n;
            y += velocity * t + gravity * t * t * .5;
            velocity += gravity * t;
            if (y < area.y)
                velocity = std::max(0., velocity);
            bound();
            if (y >= floor() && velocity >= 0) {
                begin(Land);
                return;
            }
            if (velocity > 0 && pose == Jump) {
                pose = Fall;
                clock = 0;
            }
        }
        if (clock >= life)
            decide();
    }
    int sprite() const {
        int count = frames[pose];
        double fraction = clock / life;
        switch (pose) {
        case Walk:
        case Run:
            return first(pose) + nearestStep(phase, count);
        case Sit:
        case Idle:
            fraction = std::fmod(clock, 3.8) / 3.8;
            break;
        case Jump:
            fraction = clock / .48;
            break;
        case Fall:
            fraction = clock / .39;
            break;
        case Carry:
            if (shaken && !reduced)
                return first(Shaken) + int(std::fmod(clock * 12., double(frames[Shaken])));
            fraction = std::fmod(clock, 1.);
            break;
        case Sleeping:
            fraction = std::fmod(clock, 6.) / 6;
            break;
        case Pivot:
            fraction = clock < life * .5 ? clock * 2 / life : (life - clock) * 2 / life;
            break;
        case Dizzy:
            fraction = std::fmod(clock / .7, 1.);
            break;
        case Eat:
            fraction = std::fmod(clock / .75, 1.);
            break;
        case Groom:
            fraction = std::fmod(clock, 1.3) / 1.3;
            break;
        default:
            break;
        }
        if (reduced && !airborne())
            fraction = 0;
        return first(pose) + std::clamp(int(count * fraction), 0, count - 1);
    }
    int delay(int mode, bool battery) const {
        if (pose == Carry)
            return 0;
        if (pose == Sleeping)
            return reduced || mode == 0 || battery ? (manualNap ? 0 : int(std::ceil((life - clock) * 1000)))
                                                   : 1500;
        if (reduced && !airborne())
            return 1000;
        if (pose == Sit || pose == Idle)
            return battery || mode == 0 ? 500 : 240;
        if (battery || mode == 0)
            return pose == Walk ? 73 : 83;
        if (mode == 3)
            return 17;
        if (pose == Walk)
            return mode == 1 ? 44 : 39;
        return mode == 1 ? 37 : 34;
    }
};
} // namespace paws
