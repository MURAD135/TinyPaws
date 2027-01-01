// Optional companions. Loaded and rasterized only on first selection.
#include "../art/rig.hpp"
#include <memory>
#include "commands.hpp"
namespace {
struct DrawingSession {
    ULONG_PTR token{};
    DrawingSession() {
        GdiplusStartupInput init;
        if (GdiplusStartup(&token, &init, nullptr) != Ok)
            token = 0;
    }
    ~DrawingSession() {
        if (token)
            GdiplusShutdown(token);
    }
};
constexpr C cloud = 0xfffcf3, cocoa = 0x543137, polar = 0x313852, blue = 0x536580;
void companion(Pose pose, int f) {
    if (kind == Midnight || kind == Ginger) {
        draw(pose, f);
        return;
    }
    F t = F(f) / frames[pose], q = 2 * pi * t, a = sinf(q), b = cosf(q),
      h = sinf(pi * f / (frames[pose] - 1));
    const F progress = F(f) / (frames[pose] - 1),
            fold = pose == Settle ? progress * progress * (3 - 2 * progress) : 0;
    const F nest = pose == Nest ? progress * progress * (3 - 2 * progress) : 0;
    const F bow = pose == Bow ? h * h : 0, peer = pose == Peer ? h * h : 0, rub = pose == Nuzzle ? h : 0;
    bool dog = kind == Corgi, rabbit = kind == Bunny, bird = kind == Penguin;
    bool moving = pose == Walk || pose == Run, fast = pose == Run, asleep = pose == Sleeping;
    bool held = pose == Carry || pose == Shaken, flying = held || pose == Jump || pose == Fall;
    bool sit =
        pose == Sit || pose == Listen || pose == Happy || pose == Yawn || pose == Groom || pose == Wake;
    bool play = pose == Bat || pose == Play || pose == Happy;
    woozy = pose == Shaken || pose == Dizzy;
    spiral = t * 360;
    F down = asleep                           ? 32.f
             : pose == Eat || pose == Sniff   ? 24 * h
             : pose == Land || pose == Crouch ? 9 * h
                                              : 0;
    down += nest * 32 + bow * 13 + peer * 14 + rub * 8;
    F bounce =
        moving ? (rabbit ? -(fast ? 21.f : 13.f) * powf(sinf(pi * std::clamp((t - .23f) / .54f, 0.f, 1.f)), 2)
                  : bird ? -3.f * std::abs(a)
                         : 3.f * cosf(2 * q))
               : b * 1.5f;
    bounce += bow * 3 + fold * 3 - rub * 2;
    if (pose == Hop)
        bounce -= 20 * h;
    F lean = moving ? (bird ? 10 * a : dog ? 3 * a : 4 * b) : woozy ? 11 * a : play ? 5 * a : 2 * a;
    lean += bow * 12 + peer * 12 - rub * (11 + 3 * sinf(2 * q));
    if (pose == Wiggle) {
        lean += 6 * h * a;
        down += 14 * h;
        bounce += 5 * h;
    }
    if (pose == Reach) {
        lean -= 5 * h;
        bounce -= bird ? 6 * h : 2 * h;
    }
    if (pose == ShakeOff)
        lean += (rabbit ? 5.f : 13.f) * sinf(2 * q) * h;
    F base = 154 + (flying ? -15.f : 0) + std::min(0.f, bounce) * (rabbit || pose == Hop);
    F y = 111 + bounce + down * .36f - (flying ? 10.f : 0);
    C fur = bird ? polar : rabbit ? cloud : 0xed8a3b, shadow = bird ? 0x1c223e : rabbit ? 0xeadcf0 : 0xbc5626;
    F cx = dog ? 67.f : 76.f, fx = sit || woozy ? 82.f : bird ? 81.f : dog ? 101.f : 94.f;
    fx += (82 - fx) * fold + (78 - fx) * nest - 6 * rub - (dog ? 7.f : 3.f) * (bow + peer);
    if (nest > 0)
        y += (118 - y) * nest;
    if (asleep) {
        fx = 78;
        y = 118;
    }
    auto paw = [&](F x, bool dark) {
        F anchor = x;
        F lift = 0;
        bool rear = anchor < 70;
        if (moving) {
            const auto step = footstep(kind, fast, t, rear, bird ? rear : dark);
            x += F(step.reach);
            lift = F(step.lift);
        }
        if (!rear) {
            x += 10 * bow + 4 * peer - fold * 6;
            if (!dark)
                lift += rub * 21;
        } else
            x += 5 * fold;
        x -= 6 * nest;
        if (play && !dark)
            lift += 12 * h;
        if (pose == Reach && !dark && x > 70) {
            lift += 32 * h;
            x += 17 * h;
        }
        if (asleep)
            x -= 6;
        if (!bird) {
            F hip = anchor < 70 ? 52.f : 91.f;
            Path leg(hip, y + 8);
            leg.c(hip - 4, y + 18, x - 5, base - 14 - lift, x, base - 8 - lift);
            leg.line(ink, 21);
            leg.line(dark ? shadow : fur, 15);
        }
        oval(x, base - 6 - lift, rabbit ? 16.f : 12.f, 8,
             bird   ? 0xffb842
             : dark ? 0xd2b9b4
                    : cloud,
             3, bird ? 0xf27b21 : 0xf2d9c1);
    };
    if (!bird) {
        paw(54, true);
        paw(103, true);
    }
    if (dog) {
        Path p(39, y);
        F wag = moving ? sinf(q - .82f) : play || pose == Bow ? sinf(2 * q) : a * .48f;
        p.c(18, y - 1, 12, y - 17, 21 + 5 * wag, y - 24 + 12 * wag);
        p.line(ink, 17);
        p.line(cloud, 11);
    } else if (rabbit)
        oval(31, y, 15, 15, cloud, 3, 0xeddff3);
    if (bird && fast) {
        oval(72, 128, 58, 23, blue, 3, polar);
        oval(71, 140, 47, 11, cloud, 2);
        oval(20, 123 - 7 * a, 12, 7, 0xffac33, 3);
        y = 137;
        fx = 105;
    } else {
        oval(cx, y, dog ? 48.f : bird ? 39.f : 37.f, sit || bird ? 36.f : 30.f + 6 * fold, fur, 3.6f, shadow);
        oval(cx + 9, y + 8, 26, 22, cloud);
        if (bird) {
            Group wing(48, y - 8, 24 + lean + (play ? 29 * a : 0));
            oval(0, 0, 10, 24, blue, 3, polar);
        }
        paw(bird ? 60.f : 45.f, false);
        if (rub <= .07f)
            paw(bird ? 99.f : 94.f, false);
    }
    F fy = bird && fast ? 110.f : (rabbit ? 86.f : 76.f) + down + bounce * .56f - (flying ? 5.f : 0);
    fy += bow * 7 + 2 * peer + 4 * rub + fold * 1.5f;
    if (nest > 0)
        fy += (111 - fy) * nest;
    if (woozy)
        fy = 87;
    if (rabbit)
        fy += 3;
    if (pose == ShakeOff && rabbit)
        fy += 6 * h;
    if (asleep)
        fy = 111;
    {
        Group face(fx + (woozy ? 6 * a : 0), fy,
                   lean + (asleep        ? 8
                           : pose == Eat ? 10 * h
                                         : 0),
                   dog ? .94f : .98f, dog ? .94f : .98f);
        if (!bird) {
            for (int sign : {-1, 1}) {
                F sideSign = F(sign);
                Group earPose(sideSign * 25, -21,
                              sideSign * (rabbit ? 14 + 8 * sinf(q + sign - .45f) + bow * 12 : 14) +
                                  lean * .4f,
                              sideSign, 1);
                if (rabbit) {
                    Group tilt(0, 0, asleep ? 32.f : 32 * nest, 1, woozy ? .70f : .9f);
                    oval(0, -21, 12, 32, cloud, 3.6f, 0xe9ddec);
                    oval(0, -24, 5.8f, 22, 0xffacb4);
                } else {
                    Path(-18, -5).c(-9, -34, 11, -49, 15, -35).c(21, -13, 15, 2, 10, 9).fill(fur, 4);
                    Path(-10, -3).c(-5, -18, 9, -33, 10, -29).c(13, -16, 9, -7, 7, -2).fill(0xfd9a86);
                }
            }
        }
        oval(0, 0, 46, 38, bird ? blue : fur, 3.8f, shadow);
        if (dog) {
            oval(-20, -20, 6, 3, cloud);
            oval(20, -20, 6, 3, cloud);
        }
        if (dog)
            Path(-42, 12)
                .c(-11, 12, -13, -32, 2, -34)
                .c(14, -34, 6, 9, 42, 13)
                .c(34, 43, -31, 45, -42, 12)
                .fill(cloud);
        if (bird)
            Path(-38, 9)
                .c(-39, -25, -12, -27, 0, -10)
                .c(16, -28, 41, -21, 39, 8)
                .c(38, 40, -32, 50, -38, 9)
                .fill(cloud);
        if (rabbit) {
            oval(3, 16, 25, 16, cloud);
            Path(-26, 15).l(-45, 11).line(0x916c7b, 1.7f);
            Path(-26, 18).l(-44, 22).line(0x916c7b, 1.7f);
            Path(28, 15).l(45, 11).line(0x916c7b, 1.7f);
        }
        oval(-27, 11, 7, 4, blush);
        oval(31, 10, 6, 4, blush);
        F blink = asleep || rub > .55f || nest > .52f || (pose == ShakeOff && h > .4f) ||
                          (pose == Idle && f == 6) || (pose == Sit && f == 8)
                      ? 1.f
                      : 0;
        eyes(-16, -1, .80f, blink, 1 + peer, pose == Happy || pose == Yawn);
        eyes(20, -1, .80f, blink, 1 + peer, pose == Happy || pose == Yawn);
        if (bird) {
            Path(-7, 11).c(-4, 5, 7, 4, 12, 10).l(3, 17).fill(0xffb839, 2);
        } else {
            if (!asleep && (play || pose == Yawn || fast))
                oval(3, 20, 6, 6, blush, 2);
            Path(-6, 15).c(-3, 20, 2, 19, 3, 14).c(4, 19, 10, 19, 12, 15).line(cocoa, 2);
            oval(3, 10 + (rabbit ? 1.1f * sinf(2 * q) : 0), dog ? 6.f : 4.f, dog ? 4.f : 3.f,
                 dog ? eye : 0xf78c9b, 1.5f);
            if (dog)
                oval(1, 8, 2, 1, cloud);
        }
    }
    if (rub > .07f) {
        F x = 84 - 22 * rub, py = 143 - 42 * rub + 4 * rub * sinf(q * 2);
        Path pawPath(75, 132);
        pawPath.c(71, 137, 58, 130, x, py);
        pawPath.line(ink, 20);
        pawPath.line(fur, 14);
        oval(x, py, 10, 9, bird ? blue : cloud, 3);
    }
    if (woozy)
        for (int i = 0; i < 3; i++) {
            F v = q + i * 2 * pi / 3;
            spark(80 + 42 * cosf(v), 14 + 5 * sinf(v), 6);
        }
    if (pose == Eat) {
        Path(103, 142).l(110, 155).l(136, 155).l(145, 142).fill(0x52c6aa, 3);
        oval(124, 141, 20, 4, 0xbb673c, 2);
    }
}
} // namespace
bool rasterCompanions(int id, int n, int band, DWORD* out) {
    static DrawingSession session;
    if (!session.token || id < Ginger || id >= SpeciesCount)
        return false;
    kind = Species(id);
    Bitmap dest(n * columns, n, n * columns * 4, PixelFormat32bppPARGB, (BYTE*)out);
    Graphics atlas(&dest);
    atlas.Clear(Color(0, 0, 0, 0));
    atlas.SetPixelOffsetMode(PixelOffsetModeHalf);
    atlas.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    const int raw = std::max(n * 2, 160);
    Bitmap cell(raw, raw, PixelFormat32bppPARGB);
    for (int k = 0; k < columns; k++) {
        int index = band * columns + k, p = 0;
        while (p < Count && index >= first(p + 1))
            ++p;
        if (p >= Count)
            continue;
        {
            Graphics pen(&cell);
            pen.Clear(Color(0, 0, 0, 0));
            g = &pen;
            pen.SetPixelOffsetMode(PixelOffsetModeHalf);
            pen.SetSmoothingMode(SmoothingModeAntiAlias);
            pen.ScaleTransform(raw / 160.f, raw / 160.f);
            companion(Pose(p), index - first(p));
            g = nullptr;
        }
        if (atlas.DrawImage(&cell, k * n, 0, n, n) != Ok)
            return false;
    }
    return true;
}
namespace {
void paintToy(int id, float t) {
    const F pulse = sinf(2 * pi * t);
    if (id == ToyBall) {
        Group spin(80, 80, t * 360);
        oval(0, 0, 66, 66, 0xff8669, 7, 0xe84f65);
        Path(-63, -4)
            .c(-25, -26, 15, -32, 57, -25)
            .c(61, -14, 64, 1, 63, 11)
            .c(24, 2, -27, 11, -57, 29)
            .fill(0xffefb5);
        spark(0, -8, 21);
    } else if (id == ToyYarn) {
        Group spin(80, 80, t * 360);
        oval(0, 0, 59, 59, 0x98eddb, 7, 0x36bdb3);
        for (F d : {-22.f, -8.f, 6.f, 20.f}) {
            Path(-49, d + 4).c(-13, d - 21, 15, d - 16, 48, d + 10).line(0x20777c, 5);
        }
        Path(-26, -51).c(15, -22, 13, 30, -20, 52).line(0x237e85, 24);
        Path(-26, -51).c(15, -22, 13, 30, -20, 52).line(0x90efdb, 14);
        Path(-46, 31).c(-50, 74, 12, 39, 24, 66).line(ink, 11);
        Path(-46, 31).c(-50, 74, 12, 39, 24, 66).line(0x8de7d2, 5);
    } else if (id == ToyButterfly) {
        for (F sign : {-1.f, 1.f}) {
            Group wing(80, 80, sign * pulse * 6, sign * (.73f + .25f * pulse), 1);
            Path(2, 0).c(10, -39, 77, -76, 65, -21).c(61, 7, 37, 17, 5, 11).fill(0xf5baff, 6, 0xa35aff);
            Path(4, 6).c(47, -2, 62, 42, 35, 49).c(15, 53, 7, 29, 4, 6).fill(0xff8bc5, 6, 0xdd518b);
            oval(44, -23, 10, 12, cream);
            oval(30, 27, 7, 7, 0xffef96);
            Path(0, 0).c(2, -26, 10, -39, 19, -44).line(ink, 5);
        }
        oval(80, 85, 7, 26, ink);
    } else if (id == ToyFeather) {
        Group flutter(80, 80, 27 + pulse * 23);
        Path(0, 54)
            .c(-55, 10, -37, -41, 3, -65)
            .c(28, -59, 42, -23, 32, -2)
            .l(11, 6)
            .l(30, 8)
            .c(24, 32, 6, 50, 0, 54)
            .fill(0x89dcff, 6, 0x5272e9);
        Path(-6, 69).c(-2, 40, 1, -5, 4, -46).line(ink, 7);
        Path(-3, 34).l(-23, 6).line(0xdaecff, 6);
        Path(1, -9).l(20, -29).line(0xd9f8ff, 6);
    } else {
        oval(80, 80, 44 + 5 * pulse, 44 + 5 * pulse, 0xff507a, 6, 0xc22353);
        oval(80, 80, 26, 26, 0xffae9f);
        oval(80, 80, 14, 14, 0xfffcf1);
    }
}
} // namespace
bool rasterToy(int type, int n, DWORD* out) {
    static DrawingSession session;
    if (!session.token || !out || n < 8 || n > 112 || type < ToyBall || type > ToyLaser)
        return false;
    kind = Ginger;
    Bitmap target(n * 12, n, n * 12 * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(out));
    Graphics dest(&target);
    dest.Clear(Color(0, 0, 0, 0));
    dest.SetPixelOffsetMode(PixelOffsetModeHalf);
    dest.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    Bitmap cell(240, 240, PixelFormat32bppPARGB);
    for (int k = 0; k < 12; ++k) {
        {
            Graphics pen(&cell);
            pen.Clear(Color(0, 0, 0, 0));
            pen.SetSmoothingMode(SmoothingModeAntiAlias);
            pen.ScaleTransform(1.5f, 1.5f);
            g = &pen;
            paintToy(type, F(k) / 12);
            g = nullptr;
        }
        if (dest.DrawImage(&cell, n * k, 0, n, n) != Ok)
            return false;
    }
    return true;
}
