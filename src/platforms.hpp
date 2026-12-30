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
// A fixed landing point. Revalidate the real support on contact, never snap onto a moving target.
struct Flight {
    Platform target{};
    double x0{}, y0{}, x1{}, y1{}, age{}, duration{}, arch{};
    void begin(Cat& c, Area desk, Platform goal) {
        target = goal;
        x0 = c.x;
        y0 = c.y;
        x1 = goal.x;
        y1 = goal.bounds.top - c.n;
        double distance = std::hypot(x1 - x0, y1 - y0) / c.n;
        duration = std::clamp(.56 + .115 * distance, .60, 1.22);
        arch = std::min((.85 + .17 * distance) * c.n, std::min(y0, y1) - desk.y);
        // The sharper of the two endpoints needs enough lift to clear the higher ledge.
        arch = std::max(0., arch);
        age = 0;
        c.area = desk;
        c.begin(Jump);
        c.facing = x1 < x0 ? -1 : 1;
    }
    bool step(Cat& c, double dt) {
        age += dt;
        double t = std::clamp((age - .105) / duration, 0., 1.);
        double u = Cat::smooth(t);
        c.x = x0 + (x1 - x0) * t;
        c.y = y0 + (y1 - y0) * u - 4 * arch * t * (1 - t);
        c.velocity = ((y1 - y0) * 6 * t * (1 - t) - 4 * arch * (1 - 2 * t)) / duration;
        if (t > .05 && c.velocity >= 0 && c.pose == Jump) {
            c.pose = Fall;
            c.clock = 0;
        }
        c.clock += dt;
        c.bound();
        return t >= 1;
    }
};
} // namespace paws
