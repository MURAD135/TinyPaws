#include "Desktop.hpp"
#include <cstdio>
using namespace tiny_mac;
static int errors = 0, passes = 0;
static void check(bool ok, const char* name) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (ok)
        ++passes;
    else
        ++errors;
}
#include "behavior50.hpp"
int main() {
    commonMotionChecks();
    Box mainSpace{0, 63, 1512, 887}, aux{-1440, -60, 1440, 880};
    Desktop state;
    state.start(mainSpace, 1, 1013);
    auto& a = state.pets[0];
    check(state.live(0) && !state.live(1) && Box::cocoaY(a.c) == 63, "visible frame above Dock");
    double px = a.c.x + 20;
    state.press(0, px, 80, 1.1);
    state.drag(0, aux, -580, 250, 1.13);
    state.drag(0, aux, -550, 252, 1.16);
    state.drag(0, aux, -520, 252, 1.18);
    check(a.c.pose == Carry && a.c.area.x == -1440 && a.c.x < 0 && Box::cocoaY(a.c) == 235,
          "Cocoa drag preserves grip on left monitor");
    state.release(0, 1, 1.19);
    check(a.c.drift > 0 && a.c.pose == Fall, "Cocoa flick projects to model");
    double tick = 1.2;
    while (tick < 3)
        tick += std::max(.004, state.tick(tick));
    check(Box::cocoaY(a.c) == -60 && a.c.pose != Fall, "settle at negative desktop origin");
    state.place(0, mainSpace, 3.1);
    state.units = 128;
    state.place(0, mainSpace, 3.2);
    check(a.c.n == 128 && a.c.x >= 0 && Box::cocoaY(a.c) == 63, "refit after monitor removal");
    state.press(0, a.c.x + 48, 100, 3.3);
    state.release(0, 2, 3.34);
    check(a.c.pose == Play, "double click");
    state.command(0, Nap, 3.5);
    state.lowPower = true;
    check(state.tick(3.5) == 0, "suspended manual sleep");
    state.lowPower = false;
    state.mask = 3;
    state.start(mainSpace, 5, 404);
    check(state.beginPair(0, 5, false), "start menu play");
    unsigned seen = 0;
    for (double t = 5; t < 22 && state.pair.active(); t += .02) {
        state.tick(t);
        seen |= 1u << state.pair.stage;
    }
    check(!state.pair.active() && (seen & 254) == 254, "native model two-pet return");
    state.mask = 1;
    state.cancel(25);
    for (int k = 0; k < 5; k++) {
        double start = 26 + k * 24.;
        a.c.begin(Idle);
        state.command(0, ToyBall + k, start);
        check(state.player == 0 && state.toy.type == ToyBall + k, "start game");
        for (int j = 0; j <= 1100; j++)
            state.tick(start + j * .02, 470, 120);
        check(state.player < 0 && state.toy.type == 0, "timed game stops");
    }
    state.start(mainSpace, 151, 912);
    state.press(0, 260, 75, 151.03);
    for (int j = 0; j < 8; j++)
        state.drag(0, mainSpace, j % 2 ? 210 : 315, 153, 151.06 + j * .043);
    check(a.c.shaken, "shake on mac model");
    state.release(0, 1, 151.40);
    check(a.c.drift == 0 && a.c.afterShake, "dizziness excludes glide");
    state.hidden = true;
    double x = a.c.x;
    check(state.tick(211) == 0 && x == a.c.x, "hidden means no evolution");
    state.hidden = false;
    state.mask = 31;
    bool within = true;
    for (int m : {0, 1, 2, 3}) {
        state.mode = m;
        state.start(aux, 220, 3425);
        double t = 220;
        for (int j = 0; j < 18000; j++) {
            double delay = state.tick(t);
            within &= delay >= .004 && std::isfinite(delay) && delay <= 181;
            t += std::max(.004, delay);
            for (auto& p : state.pets)
                within &= p.c.x >= aux.x && p.c.x + p.c.n <= 0 && p.c.y <= p.c.floor() && p.c.sprite() >= 0 &&
                          p.c.sprite() < first(Count);
        }
    }
    check(within, "72k one-shot scheduler checks across five companions");
    // The other pet may already have received its ordinary, slower idle deadline.
    Desktop late;
    late.mask = 3;
    late.start(mainSpace, 1, 5721);
    late.pets[0].c.begin(Sit);
    late.pets[0].next = 8.33;
    late.pets[1].c.begin(Walk);
    late.pets[1].c.facing = -1;
    late.pets[1].c.x = late.pets[0].c.x + 128;
    late.pets[1].last = 7.999;
    double answer = late.tick(8);
    check(late.pair.active() && answer >= .004 && answer <= .043, "right-side invitation deadline");
    late.mask = 7;
    late.pets[2].c.x = late.pets[0].c.x + late.pets[0].c.n;
    late.tick(8.05);
    check(!late.pair.active(), "third arrival interrupts a pair safely");
    Desktop quiet;
    quiet.start(mainSpace, 0, 955);
    quiet.command(0, Nap, 0);
    quiet.command(0, ToyBall, .1);
    check(quiet.player == -1 && quiet.pets[0].c.pose == Sleeping, "unavailable game preserves nap");
    quiet.command(0, WakeUp, .2);
    quiet.pinned = true;
    quiet.cancel(.3);
    quiet.command(0, ToyYarn, .4);
    quiet.command(0, JumpNow, .5);
    check(quiet.player == -1 && !quiet.pets[0].c.airborne(), "pin guards games and jump");
    quiet.pinned = false;
    quiet.reduce = true;
    quiet.cancel(.6);
    quiet.command(0, RunNow, .7);
    quiet.command(0, JumpNow, .8);
    check(quiet.pets[0].c.pose != Run && !quiet.pets[0].c.airborne(), "motion override guards commands");
    Desktop options;
    options.mask = 3;
    options.setActivity(1, 2);
    options.setActivity(1, 3);
    options.start(mainSpace, 0, 1047);
    check(options.pets[1].c.speed == 1.23 && options.pets[0].c.speed == 1., "independent pace on startup");
    options.setActivity(0, 0);
    check(options.pets[0].c.speed == .75 && options.pets[1].c.speed == 1.23, "pace changes only selected pet");
    check(options.offered(0, TogetherNow) && !options.pair.active() && options.offered(0, TogetherNow),
          "menu availability never starts a pair");
    options.command(0, TogetherNow, .1);
    check(options.offered(1, EndGame) && !options.offered(0, TogetherNow), "partner can stop the pair");
    options.command(1, EndGame, .2);
    check(!options.pair.active() && !options.offered(0, EndGame), "menu cancellation");
    options.command(1, ToyBall, .3);
    options.command(0, Nap, .4);
    check(options.player == 1 && options.offered(0, WakeUp) && !options.offered(0, ToyBall) &&
              !options.offered(0, EndGame) && !options.offered(0, TogetherNow),
          "sleep and menu actions do not cancel another animal's toy");
    options.command(0, WalkNow, .5);
    check(options.pets[0].c.pose == Sleeping, "stale menu item cannot wake the pet");
    options.command(0, WakeUp, .6);
    check(options.pets[0].c.pose == Wake && !options.offered(0, WakeUp), "explicit wake and menu update");
    options.paused = true;
    check(!options.offered(1, ToyBall) && !options.offered(1, Nap), "paused menu has no live actions");
    std::printf("shared-checks=%d failures=%d\n", passes, errors);
    return errors ? 1 : 0;
}
