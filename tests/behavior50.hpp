#pragma once
#include "together.hpp"
#include "pacing.hpp"
// This part of the test suite can also run in the macOS command-line build.
static void commonMotionChecks() {
    using namespace paws;
    for (int k = 0; k < SpeciesCount; k++) {
        for (bool run : {false, true}) {
            double worst = 0, quantized = 0, maxJump = 0;
            int samples = 0;
            for (bool rear : {false, true})
                for (bool distant : {false, true}) {
                    double last = 0;
                    PawStep before{};
                    for (int j = 0; j <= 2000; j++) {
                        double t = j / 2000.;
                        auto p = footstep(Species(k), run, t, rear, distant);
                        double d = travelPerCycle(Species(k), run);
                        double at = p.reach + t * d;
                        if (j > 0 && p.phase >= before.phase && p.phase < p.support &&
                            before.phase < before.support) {
                            worst = std::max(worst, std::abs(at - last));
                            ++samples;
                        }
                        if (j)
                            maxJump = std::max(maxJump, std::abs(before.reach - p.reach));
                        int cells = frames[run ? Run : Walk];
                        double err = std::abs(t - nearestStep(t, cells) / double(cells));
                        quantized = std::max(quantized, std::min(err, 1 - err) * d * 96 / side);
                        before = p;
                        last = at;
                    }
                }
            printf("stance species=%d run=%d samples=%d worst=%.10f quantization96=%.4f maxDx=%.4f\n", k, run,
                   samples, worst, quantized, maxJump);
            check(samples > 1800 && worst < .01 && maxJump < .21, "continuous ground contact and swing");
            check(quantized < (run ? 1.5 : 1.), "actual stride quantization budget");
        }
    }
    // Interrupt a real edge pivot, including both halves of the animation. A new gait
    // goes inward immediately. Automatic landings keep the existing turn-or-sit policy.
    int interrupted = 0, plainTurns = 0, changedPace = 0, fromRest = 0;
    for (int size : {24, 48, 64, 96, 128, 160, 240}) {
        for (int dir : {-1, 1}) {
            for (int k = 0; k < SpeciesCount; ++k) {
                for (Pose action : {Walk, Run}) {
                    Cat edge;
                    edge.fit({-480, 0, 2080, 1528}, size, true);
                    edge.species = Species(k);
                    edge.facing = dir;
                    edge.x = dir > 0 ? edge.area.right - size - .05 : edge.area.x + .05;
                    edge.requestGait(action);
                    for (int tick = 0; tick < 20 && edge.pose != Pivot; ++tick)
                        edge.advance(.043);
                    if (edge.pose != Pivot || edge.pendingFacing != -dir)
                        continue;
                    auto inside = [&](const Cat& pet) {
                        return (pet.x - edge.x) * dir < 0 && pet.facing == -dir && pet.x >= pet.area.x &&
                               pet.x <= pet.area.right - size && pet.y == pet.floor();
                    };
                    Cat plain = edge;
                    for (int tick = 0; tick < 17; ++tick)
                        plain.advance(.043);
                    plainTurns += plain.pose == Walk && inside(plain);
                    Cat seated = edge;
                    seated.begin(Sit);
                    seated.requestGait(action);
                    seated.advance(.06);
                    fromRest += seated.pose == action && inside(seated);
                    for (int tick = 0; tick < 22; ++tick) {
                        Cat timed = edge;
                        for (int j = 0; j < tick; ++j)
                            timed.advance(.020);
                        if (timed.pose != Pivot)
                            continue;
                        for (Pose goal : {action, action == Run ? Walk : Run}) {
                            Cat pet = timed;
                            pet.requestGait(goal);
                            bool ok = pet.x == edge.x && pet.pose == goal && pet.facing == -dir;
                            for (int j = 0; j < 8; ++j) {
                                pet.advance(.043);
                                ok &= pet.pose == goal && inside(pet);
                            }
                            (goal == action ? interrupted : changedPace) += ok;
                        }
                    }
                }
            }
        }
    }
    printf("edge controls=%d repeat=%d switch=%d fromRest=%d\n", plainTurns, interrupted, changedPace,
           fromRest);
    check(plainTurns == 140, "automatic edge pivot remains intact");
    check(interrupted == 3080, "repeated gait during an edge turn moves inward at every phase");
    check(changedPace == 3080, "opposite gait during an edge turn moves inward at every phase");
    check(fromRest == 140, "first gait from rest facing out starts inward");
    Cat confinedPet;
    confinedPet.fit({-64, 0, 0, 600}, 64, true);
    confinedPet.begin(Sit);
    confinedPet.requestGait(Run);
    check(confinedPet.pose == Sit && confinedPet.x == -64, "no gait when the ledge has no spare width");
    Cat protectedPet;
    protectedPet.fit({0, 0, 800, 600}, 64, true);
    protectedPet.x = 0;
    protectedPet.facing = -1;
    protectedPet.begin(Sit);
    protectedPet.pinned = true;
    protectedPet.requestGait(Walk);
    bool kept = protectedPet.pose == Sit && protectedPet.facing == -1;
    protectedPet.pinned = false;
    protectedPet.reduced = true;
    protectedPet.requestGait(Run);
    kept &= protectedPet.pose == Sit && protectedPet.facing == -1;
    protectedPet.reduced = false;
    protectedPet.begin(Fall);
    protectedPet.requestGait(Walk);
    check(kept && protectedPet.pose == Fall && protectedPet.facing == -1,
          "manual direction does not override pin, reduced motion or flight");
    bool settle = true;
    for (int hz : {12, 24, 30, 60}) {
        Cat c;
        c.fit({-320, 0, 1800, 800}, 96, true);
        c.begin(Walk);
        c.easeTo(Sit);
        int prev = -1;
        while (c.pose == Settle) {
            settle &= c.sprite() >= prev;
            prev = c.sprite();
            c.advance(1. / hz);
        }
        settle &= c.pose == Sit;
        c.easeTo(Walk);
        prev = 10000;
        while (c.pose == Settle) {
            settle &= c.sprite() <= prev;
            prev = c.sprite();
            c.advance(1. / hz);
        }
        settle &= c.pose == Walk;
    }
    check(settle, "sit down and rise in opposite frame order");
    Cat c;
    c.fit({0, 0, 1920, 1080}, 96, true);
    c.begin(Nest);
    c.advance(.95);
    check(c.pose == Sleeping, "soft descent ends in sleep");
    c.begin(Walk);
    c.scout();
    c.advance(1.27);
    check(c.pose == Pivot && c.pendingFacing == -1, "peek before turning");
    c.begin(Sit);
    c.life = 30;
    double maxClosed = 0;
    int blinks = 0;
    while (c.clock < 19) {
        double dt = c.delay(1, false) / 1000.;
        if (c.blinking()) {
            ++blinks;
            maxClosed = std::max(maxClosed, dt);
        }
        c.advance(dt);
    }
    check(maxClosed <= .121 && blinks >= 3, "short variable blinks under adaptive timing");
    for (int mode : {0, 1, 2, 3}) {
        c.nap();
        check(c.delay(mode, true) == 0, "manual nap has no animation wake on battery");
    }
    for (int effect : {0, 1, 2, 3}) {
        Cat l, r;
        l.fit({0, 0, 1920, 1000}, 96, true);
        r.fit(l.area, 96, true);
        l.x = 520;
        r.x = 722;
        if (effect == 0)
            l.nap();
        if (effect == 1)
            r.pinned = true;
        if (effect == 2)
            l.reduced = true;
        if (effect == 3)
            r.area.bottom -= 20;
        Together p;
        check(!p.startPair(l, r, 0, 1, 0, 1920), "do not disturb unavailable partner");
    }
    Cat l, r;
    l.fit({0, 0, 1920, 1000}, 96, true);
    r.fit(l.area, 96, true);
    l.x = 100;
    r.x = 116;
    Together blocked;
    check(!blocked.startPair(l, r, 0, 1, 0, 1920), "reject overlapping start");
    r.x = 203;
    check(!blocked.startPair(l, r, 0, 1, 100, 299), "reject narrow support");
    bool valid = true;
    int completed = 0;
    for (int fps : {12, 24, 30, 60})
        for (int scale : {24, 64, 96, 160})
            for (int dir : {-1, 1})
                for (int species = 0; species < SpeciesCount; species++)
                    for (int sizeDelta : {0, 8}) {
                        Cat a, b;
                        a.fit({-300, 0, 2080, 960}, scale, true);
                        b.fit(a.area, scale + sizeDelta, true);
                        a.x = dir > 0 ? -100. : 1850 - 4.5 * scale;
                        b.x = a.x + 3.5 * scale;
                        a.species = Species(species);
                        b.species = Species((species + 1) % SpeciesCount);
                        a.facing = b.facing = -dir;
                        a.begin(Idle);
                        b.begin(Sit);
                        Together p;
                        bool ok = p.startPair(a, b, a.species, b.species, a.area.x, a.area.right);
                        valid &= ok;
                        if (!ok)
                            continue;
                        double xa = a.x, xb = b.x, firstX = xa, firstY = xb;
                        unsigned stages = 0;
                        bool stagger = false;
                        for (int i = 0; i < fps * 20; i++) {
                            bool live = p.step(a, b, 1. / fps);
                            stages |= 1U << p.stage;
                            if (p.stage == Together::Invite && a.pose == Bow && b.pose == Listen)
                                stagger = true;
                            valid &= a.x >= a.area.x && b.x + b.n <= b.area.right && a.y == a.floor() &&
                                     b.y == b.floor() &&
                                     Together::centre(b) - Together::centre(a) > .94 * scale &&
                                     std::abs(a.x - xa) < scale * 4.8 / fps &&
                                     std::abs(b.x - xb) < scale * 4.8 / fps && a.sprite() >= 0 &&
                                     b.sprite() < first(Count);
                            xa = a.x;
                            xb = b.x;
                            if (!live) {
                                valid &= stagger && stages == 254 && xa > firstX && xb < firstY &&
                                         std::abs(Together::centre(a) - p.meet[0]) < .001;
                                p.finish(a, b);
                                valid &= a.socialWait >= 20 && b.socialWait >= 20 && !p.active();
                                ++completed;
                                break;
                            }
                        }
                    }
    printf("paired approach, chase and return cycles=%d\n", completed);
    check(valid && completed == 320, "320 two-pet timelines finish without overlap or teleportation");
    Together confined;
    l.x = 10;
    r.x = 120;
    l.area.right = r.area.right = 238;
    check(confined.startPair(l, r, 0, 1, 0, 238) && !confined.offset, "greeting only when runway is short");
    r.area.bottom -= 5;
    check(!confined.step(l, r, .02), "changed support cancels pair");
    FrameDeadline deadline;
    double stamp = 30;
    bool stable = true;
    for (int i = 0; i < 1800; i++) {
        auto wait = deadline.delay100ns(stamp, 17, true);
        stable &= wait >= 40000 && wait <= 200000;
        stamp += double(wait) / 1e7 + (i % 5) * .00045 + .00025;
    }
    check(stable && std::abs(stamp - 60) < .004,
          "absolute cadence compensates rendering cost across 1800 frames");
    check(deadline.delay100ns(stamp + 3, 17, true) > 160000 && deadline.delay100ns(stamp, 0, false) == 0,
          "no burst after stalls");
    bool corners = true;
    for (int src : {24, 32, 64, 96, 240, 320})
        for (int dest : {24, 32, 64, 96, 240, 320})
            for (int anchor = 0; anchor < src; anchor++) {
                int scaled = scaleGrip(anchor, src, dest);
                corners &= scaled >= 0 && scaled < dest &&
                           std::abs((anchor + .5) * dest / src - scaled - .5) <= .50001;
            }
    check(corners, "DPI change keeps grip at same relative position");
    Flick crossing;
    Shake path;
    restartStroke(crossing, path, 260, 312, 1, 96, 1);
    path.feed(-580, 300, 1.03);
    restartStroke(crossing, path, -580, 300, 1.03, 144, 1);
    for (int j = 1; j <= 2; j++) {
        crossing.record(-580 + 30 * j, 1.03 + .021 * j);
        path.feed(-580 + 30 * j, 300, 1.03 + .021 * j);
    }
    check(!path.reversals && !path.triggered && crossing.release(1.08, 96) > 0,
          "monitor handoff forgets old shake direction");
    Flick f;
    f.reset(0, 1);
    f.record(2, 1.006);
    f.record(4, 1.012);
    check(!f.release(1.014, 96), "tiny horizontal jitter cannot launch");
    f.reset(0, 1);
    f.record(26, 1.02);
    f.record(52, 1.04);
    f.record(52, 1.055);
    check(f.release(1.06, 96) > 0 && f.release(1.10, 96) < f.release(1.06, 96) && f.release(1.14, 96) == 0,
          "inertia decays while held");
    for (unsigned v : {1u, 2u, 3u}) {
        Shake shake;
        shake.reset(0, 0, 1, 96);
        shake.configure(v);
        for (int i = 1; i <= 9; i++)
            shake.feed(i % 2 ? 21. : 0., 0., 1 + i * .045);
        check(shake.triggered == (v == 2), "light shake requires deliberate sensitivity setting");
    }
}
