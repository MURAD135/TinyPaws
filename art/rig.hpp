// Source rig. All coordinates in a 160 by 160 design square, facing right.
#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include "gait.hpp"
using namespace Gdiplus;
using namespace paws;
namespace {
using F = float;
using C = unsigned;
const C ink = 0x56291f, red = 0xce5829, gold = 0xffa447, lite = 0xffc365, cream = 0xfff3d8, blush = 0xff9791,
        eye = 0x391c1b;
constexpr F pi = 3.14159265f;
Species kind = Ginger;
Color color(C c) {
    if (kind == Midnight) {
        switch (c) {
        case ink:
            c = 0x171428;
            break;
        case gold:
        case 0xffbd59:
            c = 0x403e52;
            break;
        case lite:
            c = 0x57566c;
            break;
        case red:
        case 0xe77c38:
            c = 0x242037;
            break;
        case 0xf08230:
        case 0xf88c33:
        case 0xed8737:
            c = 0x282638;
            break;
        case 0xffda88:
            c = 0x85859c;
            break;
        case 0xf4ab36:
            c = 0x72f2b7;
            break;
        case 0xb45b19:
            c = 0x2a9384;
            break;
        case 0x9e431f:
            c = 0xa19aaf;
            break;
        }
    }
    return Color(c | 0xff000000);
}
Graphics* g;
struct Path : GraphicsPath {
    F x, y;
    Path(F x0, F y0) : x(x0), y(y0) {}
    Path& c(F a, F b, F d, F e, F h, F j) {
        AddBezier(x, y, a, b, d, e, h, j);
        x = h;
        y = j;
        return *this;
    }
    Path& l(F a, F b) {
        AddLine(x, y, a, b);
        x = a;
        y = b;
        return *this;
    }
    void line(C col = ink, F w = 3) {
        Pen p(color(col), w);
        p.SetLineJoin(LineJoinRound);
        p.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        g->DrawPath(&p, this);
    }
    void fill(C col, F edge = 0, C bottom = 0) {
        CloseFigure();
        if (bottom) {
            RectF r;
            GetBounds(&r);
            r.Inflate(1, 1);
            LinearGradientBrush b(r, color(col), color(bottom), LinearGradientModeVertical);
            g->FillPath(&b, this);
        } else {
            SolidBrush b(color(col));
            g->FillPath(&b, this);
        }
        if (edge)
            line(ink, edge);
    }
};
void oval(F x, F y, F w, F h, C col, F edge = 0, C bottom = 0) {
    Path p(0, 0);
    p.AddEllipse(x - w, y - h, w * 2, h * 2);
    p.fill(col, edge, bottom);
}
struct Group {
    GraphicsState saved = g->Save();
    Group(F x, F y, F rot = 0, F sx = 1, F sy = 1) {
        g->TranslateTransform(x, y);
        g->RotateTransform(rot);
        g->ScaleTransform(sx, sy);
    }
    ~Group() { g->Restore(saved); }
};
void ear(F x, F y, F angle) {
    Group m(x, y, angle);
    Path(-18, 2).c(-19, -9, -18, -40, -11, -42).c(-5, -45, 16, -23, 20, -12).l(12, 6).fill(gold, 3.6f, red);
    Path(-13, -5).c(-13, -20, -13, -36, -10, -36).c(-5, -35, 5, -22, 12, -14).fill(0xff9780, 0, 0xf67567);
    Path(-11, -9).c(-14, -19, -10, -21, -6, -18).c(-9, -24, -1, -23, 5, -16).l(8, -7).fill(cream);
}
bool woozy{};
F spiral{};
void spark(F x, F y, F r) {
    Group shape(x, y, 0, r, r);
    Path(0, -1)
        .l(.27f, -.32f)
        .l(1, 0)
        .l(.28f, .31f)
        .l(0, 1)
        .l(-.27f, .32f)
        .l(-1, 0)
        .l(-.27f, -.31f)
        .fill(0xffde57, .21f);
}
void eyes(F x, F y, F w, F blink, F look, bool smile) {
    Group m(x, y, 0, w, 1);
    if (woozy) {
        oval(0, 0, 11.5f, 13, 0xfff6e1, 2.6f);
        Group swirl(0, 0, spiral);
        Path(0, 0).c(2, -4, 6, 0, 4, 3).c(1, 8, -7, 6, -7, -1).c(-7, -8, 2, -12, 8, -5).line(eye, 3.f);
        return;
    }
    if (blink > .9f || smile) {
        F lift = smile ? -9.f : 7.f;
        Path(-10, 0).c(-5, lift, 5, lift, 10, -1).line(eye, 4.2f);
        return;
    }
    Group squash(0, 0, 0, 1, 1 - blink * .85f);
    oval(0, 0, 11.8f, 14, 0xfff8eb, 2.8f);
    oval(1 + look, 0, 10.1f, 13, eye, 0, 0xb45b19);
    oval(1 + look, -2, 9, 10, eye);
    Path(-5, 8).c(-2, 12, 4, 12, 7, 7).line(0xf4ab36, 2.5f);
    oval(4 + look, -7, 3.8f, 4, 0xffffff);
    oval(-4 + look, 3, 1.6f, 1.6f, cream);
    Path(-12, 0).c(-11, -17, 7, -19, 11, -6).line(eye, 3);
}
void head(F x, F y, F tilt, F scale, F blink, F twitch, F look = 0, bool smile = false, F mouth = 0,
          bool surprised = false) {
    Group m(x, y, tilt, scale, scale);
    ear(-26, -13, -14 + twitch);
    {
        Group mirror(29, -15, 7 - twitch * .3f, -.84f, .98f);
        ear(0, 0, 0);
    }
    Path h(-46, 0);
    h.c(-45, -21, -28, -36, -9, -36)
        .c(-11, -38, -13, -40, -14, -40)
        .c(-10, -41, -5, -40, -1, -37)
        .c(27, -38, 44, -19, 45, 0)
        .c(55, 19, 36, 35, 6, 36)
        .c(-17, 37, -36, 34, -45, 25)
        .l(-41, 23)
        .c(-48, 22, -52, 18, -53, 13)
        .l(-47, 13)
        .c(-51, 11, -52, 9, -54, 6)
        .c(-49, 6, -47, 3, -46, 0);
    h.fill(lite, 0, 0xf88c33);
    auto s = g->Save();
    g->SetClip(&h, CombineModeIntersect);
    Path(-47, 27)
        .c(-28, 26, -14, 21, -4, 14)
        .c(4, 7, 13, 4, 21, 10)
        .c(29, 19, 40, 19, 49, 21)
        .l(45, 41)
        .l(-37, 40)
        .fill(cream, 0, 0xffdbb2);
    for (int i = -1; i <= 1; i++) {
        Group stripe(7 + i * 12.f, -36, 7 - i * 8.f);
        Path(-6, -6).c(-4, 6, 1, 17 - abs(i) * 4.f, 4, 17 - abs(i) * 4.f).c(7, 16, 5, 1, 4, -6).fill(red);
    }
    Path(-49, 9).c(-41, 1, -35, 0, -27, 3).c(-35, 3, -43, 12, -49, 19).fill(red);
    Path(-48, 21).c(-43, 14, -35, 12, -30, 13).c(-36, 15, -40, 23, -42, 26).fill(red);
    Path(48, 1).l(40, 5).l(48, 8).fill(red);
    Path(-43, -6).c(-37, -23, -23, -31, -12, -31).c(-22, -28, -33, -20, -43, -6).fill(0xffda88);
    g->Restore(s);
    h.line(ink, 3.7f);
    oval(-22, 14, 6.6f, 3.1f, blush);
    oval(38, 13, 4, 2.8f, blush);
    eyes(-11, 2, 1, blink, look, smile);
    eyes(29, 1, .84f, blink, look, smile);
    Path(-21, -17).c(-19, -20, -14, -21, -12, -20).line(0x9e431f, 2.1f);
    Path(25, -19).c(28, -21, 32, -20, 33, -18).line(0x9e431f, 2);
    if (surprised)
        oval(11, 22, 4, 5, ink);
    else {
        if (mouth > 0) {
            oval(11, 18 + mouth * 4, 6, 2 + mouth * 6, ink);
            oval(11, 20 + mouth * 7, 4.3f, 3 * mouth, blush);
        }
        Path(3, 16).c(5, 20, 10, 18, 11, 15).c(13, 18, 17, 19, 19, 15).line(ink, 2.1f);
    }
    Path(7, 11).c(7, 8, 16, 8, 15, 11).l(11, 15).fill(0xe16b57, 1.5f);
    Path(-26, 15).c(-35, 14, -40, 16, -45, 18).line(ink, 1.8f);
    Path(-25, 19).c(-32, 20, -38, 24, -40, 27).line(ink, 1.7f);
    Path(39, 16).c(45, 14, 49, 14, 52, 14).line(ink, 1.8f);
    Path(39, 19).c(44, 19, 48, 21, 50, 23).line(ink, 1.7f);
}
void tail(F x, F y, F wave, F scale = 1, F tip = 0) {
    Group m(x, y, 3 * wave, scale, scale);
    F bend = wave * 8, tx = -22 + tip * 10, ty = -62 + wave * 6 - tip * 5;
    // Sample one spine for the fur and its bands, from the pelvis to a delayed tip.
    auto at = [&](F t) {
        F u = 1 - t;
        return PointF(4 * u * u * u + 3 * u * u * t * (-52 + bend) + 3 * u * t * t * (17 + bend) +
                          t * t * t * tx,
                      3 * u * u * t * (-25) + 3 * u * t * t * (-92 + tip * 8) + t * t * t * ty);
    };
    auto stroke = [&](F from, F to, C c, F thickness) {
        GraphicsPath path;
        auto b = at(from);
        for (int j = 1; j <= 30; j++) {
            auto z = at(from + (to - from) * j / 30);
            path.AddLine(b, z);
            b = z;
        }
        Pen p(color(c), thickness);
        p.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        p.SetLineJoin(LineJoinRound);
        g->DrawPath(&p, &path);
    };
    stroke(0, 1, ink, 24);
    stroke(0, 1, gold, 17.5f);
    stroke(.19f, .23f, red, 16.5f);
    stroke(.48f, .51f, red, 16.5f);
    stroke(.91f, 1, cream, 17.5f);
}
void foot(F start, F top, F x, F y, bool distant, bool rear = false, F flex = 0) {
    // Two cubic limbs with a cream toe that stays tangent to the ground.
    F bend = x - start;
    F k = rear ? -4.f - .2f * bend : 2.5f + .13f * bend;
    F mid = (start + x) * .5f + k + flex * 5.f;
    Path leg(start - 10, top);
    leg.c(start - 13, top + 12, mid - 12, y - 21, x - 10, y - 10)
        .c(x - 10, y - 3, x - 7, y, x + 2, y)
        .c(x + 17, y, x + 15, y - 10, x + 9, y - 15)
        .c(mid + 8, y - 24, start + 14, top + 10, start + 11, top - 1);
    leg.fill(distant ? 0xe77c38 : gold, 3);
    auto s = g->Save();
    g->SetClip(&leg, CombineModeIntersect);
    oval(x + 1, y - 4, 14, 11, distant ? 0xefbb8d : cream);
    g->Restore(s);
    leg.line(ink, 3);
    if (!distant)
        Path(x + 6, y - 1).c(x + 7, y - 3, x + 7, y - 5, x + 5, y - 6).line(0xc87e56, 1.4f);
}
void body(F x, F y, F tilt, F w, F h) {
    Group m(x, y, tilt, w, h);
    Path b(-42, 6);
    b.c(-43, -25, -18, -29, 5, -26)
        .c(15, -25, 29, -31, 39, -14)
        .c(54, 15, 26, 30, 5, 29)
        .c(-15, 28, -40, 27, -42, 6);
    b.fill(0xffbd59, 0, 0xf08230);
    auto s = g->Save();
    g->SetClip(&b, CombineModeIntersect);
    Path(-27, 19).c(1, 26, 11, 9, 28, -4).l(47, -4).l(43, 29).l(-19, 35).fill(cream);
    for (int i = 0; i < 3; i++) {
        Group stripe(-30 + i * 14.f, -25, 17 - i * 3.f);
        Path(-5, -4).c(-7, 9, -2, 20, 3, 21).c(0, 14, 4, 2, 6, -5).fill(red);
    }
    g->Restore(s);
    b.line(ink, 3.4f);
}
void pawsFront(F x, F y) {
    oval(x, y, 12, 8, cream, 3);
    Path(x + 6, y + 5).c(x + 6, y + 3, x + 6, y + 1, x + 5, y).line(0xe7a377, 1.6f);
}
void curl(F breath) {
    body(76, 124 - breath, 2, 1.32f, 1.05f + breath * .03f);
    pawsFront(60, 148);
    pawsFront(82, 148);
    head(66, 111 - breath, -12, .88f, 1, breath * 2);
    Path t(123, 113);
    t.c(156, 150, 113, 146, 96, 145);
    t.line(ink, 26);
    t.line(gold, 19.5f);
    Path(133, 131).l(133, 133).line(red, 19);
    Path(119, 144).l(116, 145).line(red, 19);
    Path(102, 145).l(96, 145).line(cream, 19.5f);
}
void draw(int pose, int frame) {
    F u = F(frame) / frames[pose], q = u * 2 * pi, a = sinf(q), v = cosf(q),
      e = F(frame) / (frames[pose] - 1), h = sinf(pi * e);
    F blink = (pose == Idle && frame == 6) || (pose == Sit && frame == 8) ? 1.f : 0;
    woozy = pose == Dizzy || pose == Shaken;
    spiral = 360 * u;
    if (pose == Dizzy || pose == Shaken) {
        bool held = pose == Shaken;
        F sx = held ? 6 * a : 8 * a;
        tail(61, held ? 123.f : 142.f, a, .86f, -v);
        body(79, held ? 104.f : 116.f, -68 + 5 * a, .96f, .96f);
        oval(61, held ? 116.f : 133.f, 22, 20, gold, 3, 0xed8737);
        foot(64, 114, 61 - 5 * a, held ? 147.f : 156.f, true, true);
        foot(100, 112, 103 + 3 * a, held ? 150.f : 155.f, true);
        foot(81, 108, 79 - 5 * a, held ? 146.f : 156.f, false);
        head(82 + sx, held ? 70.f : 83 + 3 * v, 11 * a, .94f, 0, 5 * v, 0, false, 0, true);
        for (int i = 0; i < 3; i++) {
            F t = q + i * 2 * pi / 3;
            spark(80 + 48 * cosf(t), 16 + 6 * sinf(t), 6 + 1.2f * sinf(t));
        }
        return;
    }
    if (pose == Nest) {
        // Fold the cat down and wrap the tip around its nose.
        F s = e * e * (3 - 2 * e), r = 1 - s;
        if (s < .72f)
            tail(57 + 27 * s, 142 - 10 * s, -s, .90f - .45f * s, .75f * s);
        body(76 + 2 * r, 114 + 10 * s - 9 * h, -66 * r + 2 * s, 1 + .32f * s, 1 + .05f * s);
        if (s < .85f)
            oval(60 - 3 * s, 132, 24 - 8 * s, 23 - 6 * s, gold, 3.5f, 0xf18237);
        pawsFront(61, 148);
        if (r > .25f) {
            foot(100, 114, 103 - 11 * s, 156, true);
            foot(81, 111 + 25 * s, 80, 156, false);
        } else
            pawsFront(82, 148);
        head(84 - 18 * s, 78 + 33 * s, -4 - 8 * s, 1.07f - .19f * s, std::min(1.f, s * 2), -4 * h, 0);
        if (s > .28f) {
            F t = (s - .28f) / .72f;
            Path curlTail(101 + 22 * t, 117 - 4 * t);
            curlTail.c(114 + 42 * t, 120 + 30 * t, 116 - 3 * t, 126 + 20 * t, 112 - 16 * t, 130 + 15 * t);
            curlTail.line(ink, 11 + 15 * t);
            curlTail.line(gold, 6 + 13 * t);
            if (t > .45f) {
                Path(124 + 9 * t, 125 + 6 * t).l(124 + 9 * t, 127 + 6 * t).line(red, 8 + 10 * t);
            }
            oval(112 - 16 * t, 130 + 15 * t, 3 + 6 * t, 3 + 6 * t, cream);
        }
        return;
    }
    if (pose == Sleeping) {
        curl(1.6f * (1 - v));
        return;
    }
    if (pose == Sit || pose == Happy || pose == Groom || pose == Yawn || pose == Wake || pose == Nuzzle) {
        F rub = pose == Nuzzle ? h : 0;
        F lift = pose == Happy ? 6 * h : pose == Wake ? 12 * (e - 1) : pose == Yawn ? 4 * h : 0;
        tail(57, 142, a, .9f, .78f * sinf(q - 1.18f));
        body(78, 114 - std::max(0.f, lift) * .4f, -66, 1, .99f);
        oval(60, 132, 24, 23, gold, 3.5f, 0xf18237);
        Path(39, 126).c(49, 120, 51, 120, 57, 121).line(red, 4);
        pawsFront(61, 148);
        foot(100, 114, 103, 156, true);
        if (rub <= .01f && pose != Groom)
            foot(81, 111, 80, 156, false);
        oval(81, 113, 15, 15, gold);
        Path(74, 94)
            .c(61, 99, 64, 108, 65, 115)
            .l(69, 112)
            .l(75, 122)
            .l(79, 119)
            .l(84, 126)
            .l(91, 115)
            .l(95, 119)
            .l(106, 97)
            .fill(cream);
        F tilt = pose == Happy ? 9 * a : pose == Groom ? 9 + 5 * v : pose == Yawn ? -9 * h : -4 + 3 * a;
        if (pose == Wake)
            blink = 1 - e;
        if (rub > 0)
            blink = std::min(1.f, rub * 1.6f);
        head(84 - 9 * rub, 76 + 2 * v - lift + (pose == Groom ? 9 : 0) + 10 * rub + 3 * sinf(q * 2) * rub,
             tilt - 13 * rub + 5 * rub * sinf(q * 2), 1.07f, blink, 5 * sinf(q * 2), a * 1.5f,
             pose == Happy || pose == Groom || pose == Yawn,
             pose == Yawn    ? h
             : pose == Happy ? .65f
                             : 0);
        if (pose == Nuzzle && rub > .01f) {
            F x = 79 - 32 * rub, y = 145 - 48 * rub + 3 * rub * sinf(q * 2);
            Path arm(81, 119);
            arm.c(86, 139, 69 - 18 * rub, 146, x, y);
            arm.line(ink, 22);
            arm.line(gold, 16);
            oval(x, y, 11, 10, cream, 3);
        }
        if (pose == Groom) {
            Path p(76, 123);
            p.c(71, 110, 78, 108, 86, 105 + 5 * v);
            p.line(ink, 22);
            p.line(gold, 16);
            oval(87, 102 + 5 * v, 11, 9, cream, 3);
        }
        return;
    }
    bool run = pose == Run, moving = run || pose == Walk,
         loose = pose == Carry || pose == Fall || pose == Jump;
    const auto spinePose = spine(run, u);
    F sit = pose == Settle ? e * e * (3 - 2 * e) : 0;
    F bow = pose == Bow ? h * h : 0, peer = pose == Peer ? h * h : 0;
    F wiggle = pose == Wiggle ? h : 0;
    F liftPaw = pose == Reach ? h * h : 0;
    F shakeOff = pose == ShakeOff ? h * sinf(q * 2) : 0;
    F listen = pose == Listen ? h : 0;
    F sniff = pose == Sniff ? h * (.82f - .18f * cosf(3 * q)) : 0;
    F eat = pose == Eat ? h : 0;
    F bat = pose == Bat ? h : 0;
    F pivot = pose == Pivot ? e : 0;
    F bob = moving ? F(spinePose.drop) : 1.4f * v;
    F squat = pose == Land     ? h * 10
              : pose == Jump   ? (frame == 0 ? 8.f : -3.f)
              : pose == Crouch ? 9 * h
              : pose == Tuck   ? 7 * h
                               : 0;
    squat += wiggle * 8;
    F dy = bob + squat - (loose ? 12.f : 0) + 4 * sniff - 3 * listen - 5 * liftPaw;
    F stretch = pose == Stretch ? h : 0;
    F play = pose == Play ? h : 0;
    if (pose == Hop) {
        dy -= h * 18;
        loose = true;
    }
    dy += 2 * sit + 4 * bow + 2 * peer - 3 * sit * (1 - sit);
    F y = 110 + dy, tilt = stretch * 17 + play * 9 + sniff * 8 + eat * 10 - 5 * bat + 10 * wiggle -
                           11 * liftPaw + 4 * shakeOff;
    if (moving)
        tilt += F(spinePose.pitch);
    tilt += 15 * bow + 8 * peer;
    F sweep = moving ? F(spinePose.tail) : sinf(q - .6f), tip = moving ? F(spinePose.tip) : sinf(q - 1.35f);
    sweep += .25f * bow * sinf(2 * q);
    sweep += .35f * wiggle * sinf(q * 2) + .15f * shakeOff;
    tail(45 + 16 * pivot - 3 * wiggle + 12 * sit,
         y + 2 * sweep - 6 * wiggle + 27 * sit - 6 * bow - (moving ? tilt * .48f : 0), sweep,
         .86f - .22f * pivot + .04f * sit, tip);
    auto limb = [&](bool back, bool distant) {
        F cx = (back ? 50.f : 92.f) + (distant ? 6 : -4);
        F x = cx, ground = 156 - (distant ? 3.f : 0.f);
        F flex = 0;
        if (moving) {
            auto leg = footstep(kind, run, u, back, distant);
            x += F(leg.reach);
            ground -= F(leg.lift);
            flex = F(leg.flex);
            cx += F(back ? spinePose.hip : spinePose.shoulder);
        }
        if (back) {
            x += 11 * sit;
            cx += 9 * sit;
            ground -= 4 * sit;
        } else {
            x += 19 * bow + 7 * peer + (distant ? 5 : -8) * sit;
            cx -= 7 * sit;
        }
        if (loose) {
            x += (back ? -1 : 1) * ((pose == Carry ? 4.f : 14.f) + 6 * a);
            ground -= pose == Jump ? 10 + h * 13 : 7 + 3 * v;
        }
        if (!back) {
            x += stretch * 28 + play * 19;
            ground -= !distant ? play * (16 + 7 * a) : 0;
        }
        if (!back && !distant) {
            x += bat * (17 - 7 * v);
            ground -= bat * (14 + 5 * a);
        }
        if (!back && liftPaw) {
            x += liftPaw * (distant ? 12.f : 35.f);
            ground -= liftPaw * (distant ? 0.f : 45.f);
        }
        if (back)
            x += wiggle * 5 * sinf(q * 2);
        x += (back ? 1 : -1) * pivot * 8;
        foot(cx, y + 5 + (back ? -1 : 1) * tilt * .55f, x, ground, distant, back, flex);
    };
    limb(true, true);
    limb(false, true);
    body(69 + 9 * pivot + 9 * sit, y, tilt - 66 * sit,
         (moving ? F(spinePose.length) : 1.f) + stretch * .18f - .2f * pivot + .08f * bow,
         1 - squat * .017f - (moving ? .012f * bob : 0));
    if (sit > .18f) {
        oval(53 + 7 * sit, 131 + sit, 14 + 10 * sit, 16 + 7 * sit, gold, 3, 0xf18237);
        pawsFront(55 + 6 * sit, 148);
    }
    if (sit < .48f)
        limb(true, false);
    limb(false, false);
    // Overlapping fur bridges the upper joints into the shoulder and hip.
    if (sit < .48f)
        oval(46 + (moving ? F(spinePose.hip) : 0) + 9 * sit, y + 5 - tilt * .55f, 12.5f, 9, gold);
    oval(88 + (moving ? F(spinePose.shoulder) : 0) - 7 * sit, y + 5 + tilt * .55f, 12.5f, 9, gold);
    Path(77, y + 4).c(86, y + 10, 94, y + 8, 98, y + 5).l(94, y + 16).l(89, y + 13).l(85, y + 18).fill(cream);
    F rot = pose == Carry ? 7 * a
                          : stretch * 8 + play * 7 + (run ? 4 : -4) + 1.9f * sinf(q - .5f) + 9 * sniff +
                                10 * eat - 10 * listen - 4 * bat;
    F headY = y - 32 + stretch * 29 + play * 14 + (loose ? 5 : 0) + sniff * 23 + eat * 36 - listen * 4;
    headY += 9 * wiggle - 4 * liftPaw + 3 * shakeOff;
    rot += 15 * shakeOff - 10 * liftPaw;
    if (pose == ShakeOff && h > .4f)
        blink = 1;
    if (moving) {
        headY += F(spinePose.head) - bob;
        rot = (run ? 2.f : -3.f) + tilt * .34f;
    }
    headY += 23 * bow + 17 * peer - 5 * sit;
    rot += 8 * bow + 16 * peer;
    if (bow > .68f)
        blink = .96f;
    head(103 + stretch * 2 - 23 * pivot + 2 * sniff - 7 * liftPaw + 3 * shakeOff - 19 * sit + 2 * peer, headY,
         rot, .92f + .15f * sit, blink,
         (moving ? F(spinePose.ear) : 4 * a) + listen * 8 + 9 * shakeOff + 6 * bow,
         pose == Idle ? a * 2 : 1 - 2 * pivot, stretch > .3f || eat > .5f, run ? .58f : play,
         pose == Carry || pose == Fall);
    if (pose == Eat) {
        oval(125, 143, 21, 7, 0xa74822, 2);
        for (int i = 0; i < 4; i++)
            oval(112 + i * 8.f, 141 + 2 * sinf(F(i)), 5, 4, 0xe28a44, 1);
        Path(101, 143)
            .l(108, 155)
            .l(141, 155)
            .l(149, 143)
            .c(144, 147, 109, 147, 101, 143)
            .fill(0x55cebf, 3, 0x247e89);
    }
}

} // namespace
