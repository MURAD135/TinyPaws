#pragma once
#include "model.hpp"
#include <windows.h>
#include <dwmapi.h>
namespace paws {
struct Platform {
    HWND window{};
    RECT bounds{};
    DWORD process{}, thread{};
    int left{}, right{};
    double x{};
    bool read(HWND w, Area desk, int n) {
        window = w;
        thread = GetWindowThreadProcessId(w, &process);
        if (!thread || !process || process == GetCurrentProcessId() || !IsWindowVisible(w) ||
            !IsWindowEnabled(w) || IsIconic(w) || IsZoomed(w) || w == GetShellWindow() ||
            w == GetDesktopWindow())
            return false;
        LONG style = GetWindowLongW(w, GWL_STYLE), ex = GetWindowLongW(w, GWL_EXSTYLE);
        if ((style & WS_CAPTION) != WS_CAPTION || (style & WS_CHILD) ||
            (ex & (WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE)))
            return false;
        DWORD cloak = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloak, sizeof cloak)) && cloak)
            return false;
        if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof bounds)) ||
            IsRectEmpty(&bounds)) {
            if (!GetWindowRect(w, &bounds))
                return false;
        }
        left = std::max(desk.x, int(bounds.left));
        right = std::min(desk.right, int(bounds.right));
        return right - left >= n && bounds.top >= desk.y + n && bounds.top < desk.bottom &&
               bounds.bottom - bounds.top >= 28;
    }
    bool exposed(double at, int n) const {
        if (at < left || at + n > right)
            return false;
        for (int i : {12, 31, 50, 69, 88}) {
            POINT p{LONG(at + n * i / 100.), bounds.top + 8};
            auto hit = GetAncestor(WindowFromPoint(p), GA_ROOT);
            if (hit == window)
                continue;
            // The previous layered pet can still overlap the moved caption for one presentation.
            // Walk down the Z order only for this self-hit. Never ignore a different application's cover.
            DWORD pid = 0;
            if (!hit || !GetWindowThreadProcessId(hit, &pid) || pid != GetCurrentProcessId())
                return false;
            HWND below = hit;
            for (int depth = 0; depth < 64 && below != window; depth++) {
                below = GetWindow(below, GW_HWNDNEXT);
                if (!below)
                    return false;
                if (below == window)
                    break;
                if (!IsWindowVisible(below) || IsIconic(below))
                    continue;
                RECT r{};
                if (!GetWindowRect(below, &r) || !PtInRect(&r, p))
                    continue;
                DWORD other = 0, cloak = 0;
                GetWindowThreadProcessId(below, &other);
                if (other == pid && (GetWindowLongW(below, GWL_EXSTYLE) & WS_EX_LAYERED))
                    continue;
                if (SUCCEEDED(DwmGetWindowAttribute(below, DWMWA_CLOAKED, &cloak, sizeof cloak)) && cloak)
                    continue;
                return false;
            }
            if (below != window)
                return false;
        }
        return true;
    }
    Area floor(Area desk) const { return {left, desk.y, right, bounds.top}; }
};
struct Search {
    Area desk;
    const Cat& cat;
    HWND avoid{};
    bool leap{};
    Platform result{};
    double best = 1e12;
    int budget = 96;
    void consider(HWND w) {
        Platform edge;
        if (w == avoid || !edge.read(w, desk, cat.n))
            return;
        const double n = cat.n, rise = cat.y + n - edge.bounds.top;
        if (!leap) {
            if (rise > n * .16 || !edge.exposed(cat.x, cat.n))
                return;
            if (-rise < best) {
                best = -rise;
                edge.x = cat.x;
                result = edge;
            }
            return;
        }
        if (rise > n * 4.6 || rise < -n * 5 || (std::abs(rise) < n * .08 && !avoid))
            return;
        for (double shift : {0., 1., -1., 2., -2., 3., -3.}) {
            auto x = std::clamp(cat.x + shift * n, double(edge.left), double(edge.right - cat.n));
            double dx = x - cat.x;
            if (std::abs(dx) > 4.3 * n || (std::abs(dx) < .35 * n && std::abs(rise) < .18 * n))
                continue;
            double cost = std::abs(rise) + .8 * std::abs(dx) + (dx * cat.facing < 0 ? n * .28 : 0);
            if (cost < best && edge.exposed(x, cat.n)) {
                best = cost;
                edge.x = x;
                result = edge;
            }
        }
    }
    static BOOL CALLBACK visit(HWND w, LPARAM data) {
        auto& self = *reinterpret_cast<Search*>(data);
        self.consider(w);
        return --self.budget > 0;
    }
    Platform find() {
        EnumWindows(visit, reinterpret_cast<LPARAM>(this));
        return result;
    }
};
// Ballistic baseline with a small, continuous steering correction. The target
// is refreshed by handle only. The trajectory never enumerates other windows.
struct Flight {
    static constexpr double coil = .105;
    Platform target{};
    double x0{}, y0{}, x1{}, y1{}, age{}, duration{}, arch{}, gravity{}, launch{}, shiftX{}, shiftY{},
        targetVX{};
    void begin(Cat& c, Area desk, Platform goal) {
        *this = {};
        target = goal;
        x0 = c.x;
        y0 = c.y;
        x1 = goal.x;
        y1 = goal.bounds.top - c.n;
        double distance = std::hypot(x1 - x0, y1 - y0) / c.n;
        duration = std::clamp(.56 + .115 * distance, .60, 1.22);
        arch = std::max(0., std::min((.85 + .17 * distance) * c.n, std::min(y0, y1) - desk.y));
        const double top = std::min(y0, y1) - arch;
        double up = std::sqrt(y0 - top), down = std::sqrt(y1 - top), rate = (up + down) / duration;
        gravity = 2 * rate * rate;
        launch = -2 * up * rate;
        c.area = desk;
        c.begin(Jump);
        if (std::abs(x1 - x0) > .02 * c.n)
            c.facing = x1 < x0 ? -1 : 1;
    }
    double remaining() const { return duration - std::clamp(age - coil, 0., duration); }
    bool track(const Cat& c, Platform goal) {
        if (goal.window != target.window || goal.process != target.process || goal.thread != target.thread ||
            goal.right - goal.left < c.n || goal.bounds.top < c.area.y + c.n ||
            goal.bounds.top >= c.area.bottom)
            return false;
        const auto desired = std::clamp(target.x + goal.bounds.left - target.bounds.left, double(goal.left),
                                        double(goal.right - c.n));
        double dy = goal.bounds.top - c.n - y1;
        if (std::hypot(desired - x1, dy) > 1.85 * c.n ||
            std::hypot(desired - x1 - shiftX, dy - shiftY) > 2. + 3.5 * c.n * remaining() ||
            std::abs(desired - x0) > 5.5 * c.n)
            return false;
        goal.x = desired;
        target = goal;
        return true;
    }
    bool step(Cat& c, double dt) {
        if (!(dt > 0.) || !std::isfinite(dt))
            return false;
        double was = std::clamp(age - coil, 0., duration);
        age = std::min(age + dt, duration + coil);
        bool contact = age >= duration + coil;
        double t = contact ? duration : std::clamp(age - coil, 0., duration);
        double fraction = contact ? 1. : (t - was) / (duration - was);
        const double beforeX = c.x, prevShiftY = shiftY;
        shiftX += (target.x - x1 - shiftX) * fraction;
        shiftY += (target.bounds.top - c.n - y1 - shiftY) * fraction;
        c.x = x0 + (x1 - x0) * t / duration + shiftX;
        c.y = y0 + launch * t + gravity * t * t * .5 + shiftY;
        if (contact) {
            c.x = target.x;
            c.y = target.bounds.top - c.n;
        }
        c.velocity = launch + gravity * t + (t > was ? (shiftY - prevShiftY) / (t - was) : 0.);
        targetVX = (c.x - beforeX) / dt;
        if (t > .04 && c.velocity >= 0 && c.pose == Jump) {
            c.pose = Fall;
            c.clock = 0;
        }
        c.clock += dt;
        c.bound();
        return contact;
    }
};
} // namespace paws
