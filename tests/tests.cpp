#include "model.hpp"
#include "platforms.hpp"
#include "play.hpp"
#include "gesture.hpp"
#include "storage.hpp"
#include <commctrl.h>
#include "panel.hpp"
#include <cstdio>
#include <string>
using namespace paws;
static int errors = 0;
static void check(bool ok, const char* label) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok)
        ++errors;
}
#include "behavior50.hpp"
static bool fixture(const std::wstring& path, const void* ptr, DWORD n) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    DWORD bytes{};
    bool ok = WriteFile(f, ptr, n, &bytes, nullptr) && bytes == n;
    CloseHandle(f);
    return ok;
}
static void storage() {
    wchar_t temp[MAX_PATH]{};
    if (!GetTempPathW(MAX_PATH, temp)) {
        check(false, "temp");
        return;
    }
    auto dir = std::wstring(temp) + L"TinyPaws-fixture-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
               std::to_wstring(GetTickCount64());
    if (!CreateDirectoryW(dir.c_str(), nullptr)) {
        check(false, "isolated directory");
        return;
    }
    Store st{dir};
    Settings a = st.load();
    check(a.size == 64 && !st.blocked, "new profile");
    a.size = 128;
    a.arabic = 1;
    a.mode = 2;
    check(st.save(a), "round trip A");
    a.size = 32;
    check(st.save(a), "round trip B");
    Store reopen{dir};
    auto from = reopen.load();
    check(from.size == 32 && from.arabic == 1 && from.mode == 2, "newest slot");
    check(fixture(st.file(1), &a, 3), "truncate fixture");
    Store restore{dir};
    check(restore.load().size == 128 && restore.recovered, "truncated newest restores A");
    check(restore.save(a), "recovery writes alternate");
    Settings future = a;
    future.version = 2;
    future.generation = 9;
    future.check = future.digest();
    check(fixture(st.file(0), &future, sizeof future), "future fixture");
    Store guard{dir};
    check(guard.load().size == 32 && guard.blocked && !guard.save(a), "preserve future version");
    a.generation = 5;
    a.check = a.digest();
    check(fixture(st.file(0), &a, sizeof a) && fixture(st.file(1), &future, sizeof future),
          "future second fixture");
    Store reverse{dir};
    check(reverse.load().size == 32 && reverse.blocked && !reverse.save(a), "preserve future slot B");
    Settings invalid = a;
    invalid.generation = 8;
    invalid.check = invalid.digest();
    invalid.mode = 1;
    check(!invalid.valid(), "bad checksum");
    invalid.size = 161;
    invalid.check = invalid.digest();
    check(!invalid.valid(), "semantic invalid");
    check(fixture(st.file(0), &invalid, sizeof invalid) && fixture(st.file(1), &invalid, sizeof invalid),
          "damage both");
    Store defaults{dir};
    check(defaults.load().size == 64 && defaults.recovered, "safe defaults");
    check(!defaults.save(invalid), "refuse invalid save");
}
int main() {
    check(Panel::fitDpi(144, 2540, 1450) == 144, "wide settings 150 percent");
    check(Panel::fitDpi(144, 1300, 638) * 500 / 96 <= 638, "short settings 150 percent");
    check(Panel::fitDpi(192, 580, 1100) * 400 / 96 <= 580, "narrow settings 200 percent");
    Store unspecified{};
    auto safe = unspecified.load();
    check(unspecified.blocked && !unspecified.save(safe), "unknown profile refuses writes");
    Area a{-1920, 0, 0, 1040};
    check(a.size(64, 144) == 96 && a.size(64, 192) == 128 && a.size(1, 96) == 24 && a.size(1000, 96) == 160,
          "DPI bounds");
    Cat c;
    c.fit(a, 96, true);
    c.begin(Walk);
    c.x = -1920;
    c.facing = -1;
    c.advance(.1);
    check(c.pose == Sit && c.facing == 1 && c.x == -1920, "left edge");
    c.x = -96;
    c.begin(Run);
    c.advance(.05);
    check(c.pose == Sit && c.facing == -1 && c.x == -96, "right edge");
    c.fit({0, 0, 1280, 720}, 64);
    check(c.x >= 0 && c.y == 656, "resolution changed");
    c.fit({0, 0, 1280, 718}, 64);
    check(c.floor() == 654 && c.y == 654, "auto-hide clearance");
    c.x = 230;
    c.begin(Jump);
    double apex = 0;
    bool falling = false, land = false;
    for (int i = 0; i < 200; i++) {
        c.advance(.01);
        apex = std::max(apex, c.floor() - c.y);
        falling |= c.pose == Fall;
        land |= c.pose == Land;
    }
    check(apex > 64 && falling && land && c.y == c.floor(), "jump fall land");
    c.y = 0;
    c.begin(Carry);
    c.advance(1);
    check(c.y == 0 && c.pose == Carry, "carry");
    c.begin(Fall);
    for (int i = 0; i < 80; i++)
        c.advance(.03);
    check(c.y == c.floor(), "drop");
    c.nap();
    c.advance(300);
    check(c.pose == Sleeping && c.delay(0, false) == 0 && c.delay(1, false) == 1500, "sleep lifetime");
    c.begin(Wake);
    c.advance(.9);
    check(c.pose == Stretch, "wake stretch");
    c.begin(Play);
    c.advance(1.11);
    check(c.pose == Jump, "play chain");
    c.begin(Yawn);
    c.advance(1.6);
    check(c.pose == Sleeping && !c.manualNap, "auto sleep");
    c.advance(180);
    check(c.pose == Wake, "automatic wake");
    c.begin(Happy);
    int framesSeen = 0, frame = c.sprite();
    for (int i = 0; i < 80; i++) {
        c.advance(.15);
        c.begin(Happy);
        if (c.sprite() != frame)
            ++framesSeen;
        frame = c.sprite();
    }
    check(framesSeen >= 60, "continuous petting progresses");
    c.begin(Run);
    check(c.delay(3, false) == 17 && c.delay(3, true) == 83, "battery override");
    for (int fps : {12, 24, 30, 60}) {
        c.x = 250;
        c.facing = 1;
        c.begin(Sit);
        c.begin(Walk);
        for (int i = 0; i < fps * 3; i++)
            c.advance(1. / fps);
        double turns = (c.x - 250) * side / (c.n * stride(false));
        check(std::abs(turns - std::floor(turns) - c.phase) < 1e-9, "stride follows displacement");
    }
    Gates g;
    bool visibility = true;
    for (int mask = 0; mask < 128; mask++) {
        g = {bool(mask & 1),  bool(mask & 2),  bool(mask & 4), bool(mask & 8),
             bool(mask & 16), bool(mask & 32), bool(mask & 64)};
        visibility &= g.invisible() == bool(mask & 125) && g.frozen() == bool(mask);
    }
    check(visibility, "all 128 gate combinations");
    bool bounds = true;
    uint64_t poses = 0;
    static_assert(Count < 64);
    for (unsigned seed = 1; seed <= 20; seed++) {
        Cat p;
        p.seed = seed;
        p.fit({-640, -320, 640, 400}, 160, true);
        p.begin(Walk);
        for (int i = 0; i < 60000; i++) {
            if (i % 3000 == 0)
                p.fit(i % 6000 ? Area{-640, 0, 0, 370} : Area{0, 0, 320, 200}, i % 6000 ? 160 : 32);
            p.advance(.05);
            poses |= 1ULL << p.pose;
            bounds &= p.x >= p.area.x && p.x + p.n <= p.area.right && p.y >= p.area.y && p.y <= p.floor() &&
                      p.sprite() >= first(p.pose) && p.sprite() < first(p.pose + 1) && p.energy >= 0 &&
                      p.energy <= 1;
        }
    }
    check(bounds, "1.2M randomized state and geometry checks");
    check((poses & ((1 << Sleeping) | (1 << Walk) | (1 << Run))) ==
              ((1 << Sleeping) | (1 << Walk) | (1 << Run)),
          "autonomous diversity");
    for (int dpi : {96, 144, 192}) {
        for (int pattern = 0; pattern < 6; pattern++) {
            Shake v;
            v.reset(0, 0, 0, dpi);
            for (int i = 1; i <= 12; i++) {
                double step = 40. * dpi / 96., wave = (i % 2 ? 1. : -1.);
                double dx = pattern == 0   ? step * i
                            : pattern == 1 ? wave * 2
                            : pattern == 3 ? 0
                                           : wave * step;
                v.feed(dx, pattern >= 3 ? wave * step : 0, i * (pattern == 2 ? .45 : .075));
            }
            check(v.triggered == (pattern >= 3), "shake vs straight, jitter, slow, vertical, diagonals");
        }
        Shake horizontal;
        horizontal.reset(0, 0, 0, dpi);
        for (int i = 1; i <= 4; i++)
            horizontal.feed((i % 2 ? 1 : -1) * dpi, 0, i * .085);
        check(horizontal.triggered, "horizontal shake");
    }
    Cat d;
    d.fit({0, 0, 1280, 800}, 96, true);
    d.carry(true);
    check(d.sprite() == first(Shaken), "immediate stars");
    d.y = 400;
    d.drop(true);
    for (int i = 0; i < 120; i++)
        d.advance(.01);
    check(d.pose == Dizzy, "dizzy after landing");
    for (int i = 0; i < 215; i++)
        d.advance(.01);
    check(d.pose == Sit, "dizzy recovers");
    d.carry(true);
    d.drop(false);
    check(!d.afterShake, "cancel resets shake");
    d.reduced = true;
    d.carry(true);
    d.drop(true);
    check(!d.afterShake, "reduced motion disables dizziness");
    for (bool run : {false, true}) {
        int cells = frames[run ? Run : Walk];
        double worst = 0;
        for (int i = 0; i < 10000; i++) {
            double p = i / 10000.;
            double err = std::abs(p - double(nearestStep(p, cells)) / cells);
            worst = std::max(worst, std::min(err, 1. - err) * stride(run) * 96 / side);
        }
        printf("maximum stance phase quantization %.3f px at 96px\n", worst);
        check(worst <= 2, "stance phase quantization");
    }
    Settings bounds2{};
    bounds2.generation = 1;
    bounds2.animals = 32;
    bounds2.check = bounds2.digest();
    check(!bounds2.valid(), "no sixth pet");
    bounds2.animals = 31;
    bounds2.hotkey = 4;
    bounds2.check = bounds2.digest();
    check(!bounds2.valid(), "reject unknown hotkey");
    Settings profiles{};
    profiles.generation = 1;
    profiles.profiles[Bunny].pace = 3;
    profiles.profiles[Midnight].pace = 1;
    wcscpy_s(profiles.profiles[Bunny].name, L"لوز");
    profiles.check = profiles.digest();
    check(profiles.valid() && profiles.speed(Ginger) == 1 && profiles.speed(Bunny) > 1 &&
              profiles.speed(Midnight) < 1,
          "independent pace and Arabic name");
    profiles.profiles[1].pace = 4;
    profiles.check = profiles.digest();
    check(!profiles.valid(), "reject invalid individual pace");
    Profile p{};
    p.name[23] = L'x';
    check(!p.valid(), "unterminated name");
    p = {};
    p.name[0] = 0xd800;
    check(!p.valid(), "truncated surrogate");
    p.name[1] = 0xdc00;
    check(p.valid(), "surrogate pair");
    p.name[0] = 0x202e;
    p.name[1] = 0;
    check(!p.valid(), "bidi control");
    Cat walker, b;
    walker.fit({0, 0, 1200, 800}, 96, true);
    b.fit(walker.area, 96, true);
    walker.x = 300;
    b.x = 385;
    walker.begin(Run);
    b.nap();
    check(walker.meet(b) && walker.pose == Pivot && b.pose == Sleeping && b.manualNap,
          "yield to sleeping pet");
    walker.facing = 1;
    walker.begin(Walk);
    walker.socialWait = 0;
    b.begin(Sit);
    b.pinned = true;
    check(walker.meet(b) && walker.pose == Pivot && b.pose == Sit && b.x == 385, "yield to pinned pet");
    walker.begin(Walk);
    walker.pinned = true;
    check(!walker.meet(b), "pin prevents social motion");
    walker.pinned = false;
    b.area.bottom -= 200;
    check(!walker.meet(b), "different elevations");
    for (int fps : {12, 24, 30, 60}) {
        Cat jumper;
        Area desk{-640, 0, 1280, 920};
        jumper.fit(desk, 96, true);
        jumper.x = 17;
        jumper.begin(Jump);
        double lastX = jumper.x;
        bool forward = true, fallingMotion = false;
        for (int i = 0; i < fps * 2 && jumper.pose != Land; i++) {
            Pose old = jumper.pose;
            jumper.advance(1. / fps);
            if (old == Fall && jumper.pose == Fall)
                fallingMotion |= jumper.x > lastX;
            forward &= jumper.x >= lastX;
            lastX = jumper.x;
        }
        check(forward && fallingMotion && jumper.pose == Land, "momentum retained on descent");
        Flight arc{};
        Platform dest{};
        dest.x = -150;
        dest.bounds.top = 620;
        arc.begin(jumper, desk, dest);
        double high = jumper.y;
        for (int i = 0; i < fps * 2; ++i) {
            if (arc.step(jumper, 1. / fps))
                break;
            high = std::min(high, jumper.y);
        }
        check(high < 524 && jumper.y == 524 && jumper.x == -150, "window leap at variable fps");
        for (int game = ToyBall; game <= ToyLaser; game++) {
            Cat player;
            player.fit(desk, 96, true);
            PlaySession toy;
            toy.start(game, player);
            bool withinBounds = true, ended = false;
            for (int i = 0; i < fps * 21; i++) {
                player.advance(1. / fps);
                if (!toy.step(player, 1. / fps, player.x + 120, desk.bottom - 48)) {
                    ended = true;
                    break;
                }
                withinBounds &= toy.x >= desk.x && toy.x <= desk.right && toy.y >= desk.y &&
                                toy.y <= desk.bottom && toy.frame() >= 0 && toy.frame() < 12 &&
                                player.x >= desk.x && player.x + player.n <= desk.right;
            }
            check(withinBounds && ended && toy.age >= 20 && toy.age < 20.1,
                  "toy physics, bounds and lifetime");
        }
    }
    bool catches = true;
    for (int fps : {12, 24, 30, 60})
        for (unsigned seed = 1; seed <= 80; ++seed) {
            Cat chaser;
            chaser.seed = seed * 717;
            chaser.fit({0, 0, 2560, 1528}, 96, true);
            PlaySession ball;
            ball.start(ToyBall, chaser);
            for (int i = 0; i < fps * 4.7; i++) {
                chaser.advance(1. / fps);
                ball.step(chaser, 1. / fps, 0, 0);
            }
            catches &= ball.contacts > 0;
        }
    check(catches, "ball catch within 4.7 s across 320 timing and seed cases");
    // A repeated movement command must retain foot phase and forward speed.
    int regressions = 0;
    for (unsigned seed = 1; seed <= 256; seed++) {
        Cat stridePet;
        stridePet.seed = seed * 7919;
        stridePet.fit({0, 0, 4096, 900}, 96, true);
        stridePet.begin(Sit);
        stridePet.begin(Run);
        for (int i = 0; i < 12; i++)
            stridePet.advance(1. / 24);
        double phaseBefore = stridePet.phase, xBefore = stridePet.x;
        stridePet.begin(Run);
        if (stridePet.phase != phaseBefore)
            ++regressions;
        stridePet.advance(1. / 24);
        if (stridePet.x - xBefore < .85 * stridePet.n * 1.58 * stridePet.tempo / 24)
            ++regressions;
    }
    printf("pace restarts=%d / 256\n", regressions);
    check(!regressions, "repeated movement preserves speed");
    bool continuous = true;
    for (int seed = 1; seed <= 128; seed++) {
        Cat jog;
        jog.seed = seed * 1003;
        jog.fit({0, 0, 6000, 900}, 96, true);
        jog.requestGait(Run);
        for (int i = 0; i < 320; i++) {
            if (i == 60 || (i > 60 && (i - 60) % 30 == 0))
                jog.requestGait(Run);
            jog.advance(.04);
            continuous &= jog.pose == Run;
        }
    }
    check(continuous, "continuous deliberate run with repeated cues");
    Cat tired;
    tired.reduced = true;
    tired.begin(Sit);
    tired.requestGait(Run);
    check(tired.pose == Sit, "reduce motion blocks manual run");
    FocusRules rules;
    check(!rules.enabled() && !rules.avoid && rules.invalidSlot() == -1, "rules off by default");
    wcscpy_s(rules.apps[1], L"Editor.exe");
    check(rules.enabled() && rules.invalidSlot() == -1 && rules.matches(L"C:\\Test\\EDITOR.EXE") &&
              !rules.matches(L"C:\\Editor.exe\\Other.exe") && !rules.matches(L"MyEditor.exe"),
          "foreground basename only");
    for (auto entry : {L"editor.EXE", L"Editor", L" app.exe", L"a?.exe", L"c:\\App.exe", L"x/ab.exe",
                       L"abc\u202e.exe", L"x\u200b.exe", L".exe", L"TinyPaws.exe"}) {
        FocusRules copy = rules;
        wcscpy_s(copy.apps[3], entry);
        check(copy.invalidSlot() == 3, "reject unsafe rule or duplicate");
    }
    wcscpy_s(rules.apps[2], L"محرر.exe");
    check(rules.invalidSlot() == -1 && rules.matches(L"D:\\محرر.exe"), "Arabic executable name");
    rules.apps[0][63] = L'a';
    check(rules.invalidSlot() == 0, "nonterminated name refused");
    Settings bad{};
    bad.generation = 1;
    bad.focus.avoid = 2;
    bad.check = bad.digest();
    check(!bad.valid(), "invalid avoidance with valid checksum");
    Flick flick;
    flick.reset(0, 1);
    flick.record(90, 1.02);
    check(!flick.release(1.025, 64), "single reposition has no inertia");
    flick.record(180, 1.04);
    check(flick.release(1.05, 64) > 80 && !flick.release(1.12, 64), "flick and pause");
    flick.record(-20, 1.055);
    check(!flick.release(1.060, 64), "reversal cancels old velocity");
    flick.record(-60, 1.075);
    check(flick.release(1.08, 64) < -80, "left flick");
    flick.record(200, 1.4);
    check(!flick.release(1.406, 64), "stale sample reset");
    bool accurate = true;
    double worst = 0;
    for (int width : {24, 64, 160, 240})
        for (int sign : {-1, 1})
            for (double height : {.2, 1., 3., 6.}) {
                double reference = 0;
                for (int fps : {12, 24, 30, 60}) {
                    Cat cat;
                    cat.fit({-4000, -1800, 4000, 1200}, width, true);
                    cat.x = 0;
                    cat.carry(false);
                    cat.y = cat.floor() - height * width;
                    cat.drop(true, sign * 8. * width);
                    for (int k = 0; k < fps * 2 && cat.pose == Fall; k++)
                        cat.advance(1. / fps);
                    if (fps == 12)
                        reference = cat.x;
                    worst = std::max(worst, std::abs(cat.x - reference));
                    accurate &= cat.pose == Land && cat.x * sign > 0 && std::abs(cat.x) <= width * 1.5 &&
                                cat.y == cat.floor();
                }
            }
    printf("drift sample spread px=%.10f\n", worst);
    check(accurate && worst < 1, "bounded independent flick across 128 cases");
    for (int flag = 0; flag < 5; flag++) {
        Cat cat;
        cat.fit({0, 0, 1280, 840}, 96, true);
        cat.carry(flag == 0);
        cat.pinned = flag == 1;
        cat.reduced = flag == 2;
        cat.y = cat.floor() - (flag == 3 ? 2 : 200);
        cat.drop(flag != 4, 100);
        check(cat.drift == 0, "precise drop or inhibited flick");
    }
    Cat nearby;
    nearby.fit({-900, -200, 900, 500}, 64, true);
    nearby.x = 834;
    nearby.carry(false);
    nearby.y = 200;
    nearby.drop(true, 80);
    nearby.advance(.3);
    check(nearby.x == 836, "drift stops at screen edge");
    nearby.x = 20;
    nearby.begin(Walk);
    check(!nearby.makeRoom(5, 460) && !nearby.makeRoom(88, 100), "ignore pointer behind or above");
    check(nearby.makeRoom(99, 450) && nearby.pose == Pivot, "approaching cursor pivots");
    nearby.advance(1);
    check(nearby.facing == -1 && nearby.makeRoom(6, 480) && nearby.pose == Sit, "avoid repeated reversals");
    nearby.nap();
    check(!nearby.makeRoom(6, 470) && nearby.pose == Sleeping, "pointer does not wake sleeper");
    bool rgbaExact = true;
    for (unsigned f = 0; f < 256; f++)
        for (DWORD pxA : {0u, 0x7f786014u, 0xffac2578u, 0x1a0b1808u})
            for (DWORD pxB : {0u, 0x68120433u, 0xff877e18u}) {
                DWORD out = Renderer::between(pxA, pxB, f);
                for (unsigned shift : {0u, 8u, 16u, 24u}) {
                    DWORD expected =
                        (((pxA >> shift) & 255) * (256 - f) + ((pxB >> shift) & 255) * f + 128) >> 8;
                    rgbaExact &= expected == ((out >> shift) & 255) && expected <= (out >> 24);
                }
            }
    check(rgbaExact, "fractional translation preserves premultiplied alpha and exact channel weights");
    DWORD sprite[]{0, 0xffffffffu, 0, 0};
    Renderer::translate(sprite, 2, 128);
    check(sprite[1] == 0x80808080u && sprite[2] == 0, "fractional coverage never wraps into another row");
    commonMotionChecks();
    Settings settings;
    settings.generation = 3;
    settings.explore = 1;
    settings.check = settings.digest();
    check(!settings.valid(), "exploration requires enabled surfaces");
    settings.ledges = 1;
    settings.check = settings.digest();
    check(settings.valid(), "explore and surface combination");
    settings.shake = 4;
    settings.check = settings.digest();
    check(!settings.valid(), "reject unknown sensitivity");
    for (int fps : {12, 24, 30, 60}) {
        Cat mover;
        Area desk{-800, -200, 1280, 920};
        mover.fit(desk, 96, true);
        mover.x = 60;
        Platform goal{};
        goal.x = 320;
        goal.bounds = {300, 620, 700, 820};
        goal.left = 300;
        goal.right = 700;
        Flight arc;
        arc.begin(mover, desk, goal);
        bool corrected = false, smoothPath = true;
        for (int i = 0; i < fps * 2; i++) {
            double oldX = mover.x, oldY = mover.y;
            if (i == fps / 3) {
                auto changed = goal;
                OffsetRect(&changed.bounds, 52, -46);
                changed.left += 52;
                changed.right += 52;
                corrected = arc.track(mover, changed);
                smoothPath &= oldX == mover.x && oldY == mover.y;
            }
            if (arc.step(mover, 1. / fps))
                break;
            smoothPath &= std::abs(mover.x - oldX) < 96. * 6 / fps && mover.y >= desk.y;
        }
        check(corrected && smoothPath && std::abs(mover.x - 372) < .001 && std::abs(mover.y - 478) < .001,
              "steered jump reaches a moved target");
        Platform changed = goal;
        changed.thread++;
        check(!arc.track(mover, changed), "changed target identity rejected");
        changed = goal;
        changed.bounds.top = goal.bounds.top - 300;
        check(!arc.track(mover, changed), "unreachable target rejected");
    }
    storage();
    printf("failures=%d\n", errors);
    return errors ? 1 : 0;
}
