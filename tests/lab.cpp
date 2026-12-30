// Preliminary per-window cost, separate from the delivered application's measurements.
// This program never switches desktops, creates a tray icon or writes a user profile.
#include <windows.h>
#include <psapi.h>
#include <chrono>
#include <cstdio>
#include <array>
#include <string>
#include <cmath>
#include "model.hpp"
#include "render.hpp"
using namespace paws;
namespace {
constexpr int sizePx = 96;
void require(bool condition, const char* stage) {
    if (!condition) {
        fprintf(stderr, "FAIL %s Windows=%lu\n", stage, GetLastError());
        exit(2);
    }
}
double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
double cpu() {
    FILETIME a, b, c, d;
    require(GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d) != FALSE, "cpu");
    auto file = [](FILETIME t) { return (4294967296. * t.dwHighDateTime + t.dwLowDateTime) / 1e7; };
    return file(c) + file(d);
}
HWND window() {
    HWND w =
        CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TOPMOST, L"STATIC", L"",
                        WS_POPUP, 0, 0, sizePx, sizePx, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    require(w, "window");
    return w;
}
void recovery() {
    Renderer r;
    auto stale = window();
    DestroyWindow(stale);
    require(!r.paint(stale, 100, 100, sizePx, 0, 1), "stale HWND was accepted");
    require(!r.image.dc && !r.image.bitmap && r.last < 0, "stale DIB retained");
    HWND fresh = window();
    require(r.paint(fresh, 100, 100, sizePx, 0, 1), "new surface");
    require(r.image.dc && r.image.pixels && r.last == 0, "no pixels");
    require(DestroyWindow(fresh) != FALSE, "close");
    puts("PASS invalid presentation target, surface release and recreation");
}
struct Sprite {
    Cat cat;
    Surface buffer;
    HWND w{};
    void create(int i) {
        w = window();
        require(buffer.create(sizePx), "DIB");
        cat.fit({0, 0, 2300, 840}, sizePx, true);
        cat.x = 100 + 185 * i;
        cat.begin(Walk);
        cat.phase = i * .19;
        cat.life = 300;
    }
    void show(const Tabby& atlas, double dt) {
        cat.advance(dt);
        atlas.draw(buffer, cat.sprite(), cat.facing < 0);
        POINT pos{LONG(cat.x), LONG(cat.y)}, origin{};
        SIZE size{sizePx, sizePx};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        require(UpdateLayeredWindow(w, nullptr, &pos, &size, buffer.dc, &origin, 0, &blend, ULW_ALPHA) !=
                    FALSE,
                "present");
    }
    ~Sprite() {
        if (w)
            DestroyWindow(w);
    }
};
void trial(int count) {
    PROCESS_MEMORY_COUNTERS_EX2 m{sizeof m};
    HANDLE self = GetCurrentProcess();
    Tabby atlas;
    require(atlas.load(sizePx), "preload shared atlas");
    HANDLE timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    require(timer, "timer");
    std::array<Sprite, 5> sprites;
    for (int i = 0; i < count; i++) {
        auto& p = sprites[i];
        p.create(i);
        p.show(atlas, 0);
        ShowWindow(p.w, SW_SHOWNOACTIVATE);
    }
    Sleep(1000);
    double start = now(), prev = start, c = cpu();
    unsigned rounds = 0;
    if (count == 0)
        Sleep(15000);
    else
        while (prev - start < 15) {
            LARGE_INTEGER due{};
            due.QuadPart = -550000;
            require(SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) != FALSE, "arm");
            for (;;) {
                auto result = MsgWaitForMultipleObjectsEx(1, &timer, 1000, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                if (result == WAIT_OBJECT_0)
                    break;
                require(result == WAIT_OBJECT_0 + 1, "timer wait");
                MSG msg{};
                while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            }
            double t = now();
            for (int i = 0; i < count; i++)
                sprites[i].show(atlas, t - prev);
            prev = t;
            rounds++;
        }
    double dt = now() - start;
    double busy = cpu() - c;
    DWORD handles = 0;
    require(GetProcessHandleCount(self, &handles) != FALSE, "handles");
    require(GetProcessMemoryInfo(self, (PROCESS_MEMORY_COUNTERS*)&m, sizeof m) != FALSE, "memory");
    printf("%d,%.4f,%.6f,%.3f,%zu,%zu,%zu,%lu,%lu,%lu,%u\n", count, dt,
           100 * busy / dt / GetActiveProcessorCount(ALL_PROCESSOR_GROUPS), busy * 1000, m.WorkingSetSize,
           m.PrivateWorkingSetSize, m.PrivateUsage, handles, GetGuiResources(self, GR_GDIOBJECTS),
           GetGuiResources(self, GR_USEROBJECTS), rounds);
    CloseHandle(timer);
}
} // namespace
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    auto name = L"TinyPawsRenderLab" + std::to_wstring(GetCurrentProcessId());
    HDESK d = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    require(d && SetThreadDesktop(d), "private desktop");
    require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM");
    if (!strcmp(argv[1], "recovery"))
        recovery();
    else {
        int count = atoi(argv[1]);
        require(count == 0 || count == 1 || count == 2 || count == 5, "count");
        trial(count);
    }
    CoUninitialize();
    return 0;
}
