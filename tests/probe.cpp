// External sampler. No keyboard or pointer synthesis on the input desktop.
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <gdiplus.h>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "commands.hpp"
#include "poses.hpp"
#include "storage.hpp"
#include "simulation.hpp"
using namespace paws;
using namespace std::chrono;
static double sec() {
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}
static HWND host, pet;
static PROCESS_INFORMATION pi{};
static double started;
static bool failed;
static void verify(bool b, const char* name) {
    printf("%s %s\n", b ? "PASS" : "FAIL", name);
    if (!b)
        failed = true;
    fflush(stdout);
}
static HWND owned(const wchar_t* name) {
    HWND w = FindWindowW(name, nullptr);
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == pi.dwProcessId ? w : nullptr;
}
static int ask(HWND w, UINT msg, WPARAM p, LPARAM l = 0) {
    DWORD_PTR v = 0;
    if (!w || !SendMessageTimeoutW(w, msg, p, l, SMTO_ABORTIFHUNG | SMTO_BLOCK, 3000, &v)) {
        failed = true;
        return -1;
    }
    return static_cast<int>(v);
}
static int metric(int k) {
    return ask(host, stats, k);
}
static void action(int id) {
    ask(host, WM_COMMAND, id);
}
static double filetime(FILETIME t) {
    return (4294967296. * t.dwHighDateTime + t.dwLowDateTime) / 1e7;
}
static unsigned threads() {
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    THREADENTRY32 e{sizeof e};
    unsigned n = 0;
    if (Thread32First(h, &e))
        do {
            if (e.th32OwnerProcessID == pi.dwProcessId)
                ++n;
        } while (Thread32Next(h, &e));
    CloseHandle(h);
    return n;
}
struct Sample {
    double time{}, cpu{}, systemBusy{}, systemAll{};
    PROCESS_MEMORY_COUNTERS_EX2 mem{sizeof mem};
    IO_COUNTERS io{};
    DWORD handles{}, gdi{}, user{};
    int draws{}, wakes{}, pose{};
    unsigned n{};
    bool read() {
        HANDLE h = pi.hProcess;
        FILETIME a, b, c, d, idle, kernel, usr;
        if (!GetProcessTimes(h, &a, &b, &c, &d) || !GetSystemTimes(&idle, &kernel, &usr) ||
            !GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS*)&mem, sizeof mem) ||
            !GetProcessHandleCount(h, &handles) || !GetProcessIoCounters(h, &io))
            return false;
        time = sec();
        cpu = filetime(c) + filetime(d);
        systemAll = filetime(kernel) + filetime(usr);
        systemBusy = systemAll - filetime(idle);
        gdi = GetGuiResources(h, GR_GDIOBJECTS);
        user = GetGuiResources(h, GR_USEROBJECTS);
        draws = metric(0);
        wakes = metric(1);
        pose = metric(2);
        n = threads();
        return n > 0 && draws >= 0 && wakes >= 0 && pose >= 0;
    }
    void report(FILE* f, const char* trial, const Sample& prev, double start) const {
        const double dt = time - prev.time;
        fprintf(f, "%s,%.4f,%.5f,%.6f,%.5f,%zu,%zu,%zu,%u,%lu,%lu,%lu,%llu,%llu,%d,%d,%d,%.4f,%d\n", trial,
                time - start, dt, 100 * (cpu - prev.cpu) / dt / GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),
                100 * (cpu - prev.cpu) / dt, mem.WorkingSetSize, mem.PrivateWorkingSetSize, mem.PrivateUsage,
                n, handles, gdi, user, io.ReadTransferCount - prev.io.ReadTransferCount,
                io.WriteTransferCount - prev.io.WriteTransferCount, draws - prev.draws, wakes - prev.wakes,
                pose, 100 * (systemBusy - prev.systemBusy) / (systemAll - prev.systemAll), metric(4));
        fflush(f);
    }
};
static void sample(bool soak, bool simulate) {
    FILE* f{};
    fopen_s(&f, soak ? "endurance.csv" : "samples.csv", "wx");
    if (!f) {
        failed = true;
        return;
    }
    fprintf(f, "case,elapsed_s,dt_s,cpu_pct,core_pct,ws_B,pws_B,private_B,threads,handles,gdi,user,ioRead_B,"
               "ioWrite_B,updates,timerSignals,pose,systemBusy_pct,drawErrors\n");
    if (soak) {
        Sleep(2000);
        Sample previous{};
        if (!previous.read()) {
            printf("sample failed %lu\n", GetLastError());
            failed = true;
            fclose(f);
            return;
        }
        double start = previous.time;
        int n = 0, concealed = 0, repeatSignals = 0;
        while (previous.time - start < 1800) {
            // Account for sampler cost, including the process/thread snapshot and file flush.
            // Never fabricate samples for missed deadlines or extend a stall to hide a coverage gap.
            const double wait = previous.time + 10.0 - sec();
            if (wait > 0)
                Sleep(static_cast<DWORD>(std::ceil(wait * 1000)));
            Sample s{};
            if (!s.read()) {
                verify(false, "sample");
                break;
            }
            s.report(f, "autonomous", previous, start);
            ++n;
            bool visible = IsWindowVisible(pet) != FALSE;
            if (!visible) {
                ++concealed;
                // Exercise a synthetic display restoration only in the explicitly simulated run.
                // Keep the suspended interval in the CSV. Never change Windows session state.
                if (simulate && repeatSignals < 3) {
                    ++repeatSignals;
                    verify(resumeTestWindow(host, pi.dwProcessId), "display signal delivered");
                }
            }
            if (n % 12 == 0 || !visible) {
                printf(
                    "sample=%d elapsed=%.2f visible=%d hiddenSamples=%d frames=%d pws=%zu gdi=%lu user=%lu\n",
                    n, s.time - start, visible, concealed, s.draws, s.mem.PrivateWorkingSetSize, s.gdi,
                    s.user);
                fflush(stdout);
            }
            if (s.time - previous.time > 20 || s.mem.PrivateWorkingSetSize > 20 * 1048576 || metric(4))
                failed = true;
            previous = s;
        }
        printf("endurance samples=%d wall=%.3f hiddenSamples=%d repeatDisplaySignals=%d\n", n,
               previous.time - start, concealed, repeatSignals);
        verify(concealed <= 3, "isolated visibility coverage");
        verify(previous.time - start >= 1800 && n >= 179 && previous.draws > 100, "coverage");
    } else {
        struct Case {
            int id;
            const char* name;
            int expected;
        };
        for (auto trial :
             {Case{Nap, "sleep", Sleeping}, Case{SitNow, "sit", Sit}, Case{WalkNow, "walk", Walk},
              Case{RunNow, "run", Run}, Case{PetNow, "interaction", Happy},
              Case{SettingsPage, "panel_open", -1}, Case{ClosePanel, "panel_closed", -1},
              Case{Pause, "paused", -1}, Case{Visibility, "hidden", -1}}) {
            if (trial.id == ClosePanel) {
                ask(owned(panelClass), WM_CLOSE, 0);
                action(WalkNow);
            } else {
                if (trial.id == Visibility)
                    action(Pause);
                action(trial.id);
            }
            // The happy expression lasts exactly 1250 ms. Keep the interaction stream
            // running over the full warm-up so sampling cannot race a solitary expression ending.
            if (trial.id == PetNow) {
                for (int stroke = 0; stroke < 8; ++stroke) {
                    Sleep(150);
                    action(PetNow);
                    verify(metric(2) == Happy, "warm-up interaction pose");
                }
                Sleep(50);
            } else {
                Sleep(1250);
            }
            bool visibleBefore = IsWindowVisible(pet) != FALSE;
            SYSTEM_POWER_STATUS power{};
            auto ac = GetSystemPowerStatus(&power) ? int(power.ACLineStatus) : -1;
            Sample a{}, z{};
            if (!a.read()) {
                printf("sample failed %lu\n", GetLastError());
                failed = true;
                break;
            }
            int gap = trial.id == PetNow       ? 150
                      : trial.expected == Run  ? 1200
                      : trial.expected == Walk ? 3000
                      : trial.expected == Sit  ? 4500
                                               : 0;
            double end = a.time + 12, next = a.time + gap * .001;
            int sent = 0, missedInteractions = 0;
            while (sec() < end) {
                if (gap && sec() >= next) {
                    action(trial.id);
                    if (trial.id == PetNow && metric(2) != Happy)
                        ++missedInteractions;
                    next += gap * .001;
                    ++sent;
                }
                Sleep(DWORD(std::clamp(1000 * ((gap ? std::min(end, next) : end) - sec()), 1., 12000.)));
            }
            if (!z.read()) {
                failed = true;
                break;
            }
            z.report(f, trial.name, a, a.time);
            auto after = GetSystemPowerStatus(&power) ? int(power.ACLineStatus) : -1;
            bool visibleAfter = IsWindowVisible(pet) != FALSE;
            printf("%s visible=%d/%d AC=%d/%d timer=%d draws=%d\n", trial.name, visibleBefore, visibleAfter,
                   ac, after, z.wakes - a.wakes, z.draws - a.draws);
            verify(visibleBefore == (trial.id != Visibility) && visibleAfter == visibleBefore,
                   "visibility matches scenario");
            if (trial.expected >= 0)
                verify(z.draws > a.draws, "active motion");
            printf("case=%s start=%d end=%d commands=%d\n", trial.name, a.pose, z.pose, sent);
            verify(trial.expected < 0 || (a.pose == trial.expected && z.pose == trial.expected),
                   "endpoint poses");
            if (trial.id == PetNow) {
                verify(z.draws - a.draws > 48, "interaction progressed");
                verify(sent >= 78 && missedInteractions == 0, "every interaction acknowledged");
            }
            if (z.draws - a.draws > 1 && z.draws - a.draws <= 512) {
                std::vector<int> us;
                for (int k = a.draws + 1; k < z.draws; k++)
                    us.push_back(ask(host, stats, 11, k % 512));
                std::sort(us.begin(), us.end());
                auto rank = [&](double q) { return us[size_t(std::ceil(us.size() * q)) - 1] * .001; };
                printf("interval_ms case=%s n=%zu p50=%.3f p95=%.3f p99=%.3f max=%.3f\n", trial.name,
                       us.size(), rank(.50), rank(.95), rank(.99), rank(1.));
            }
            if (trial.id == Pause || trial.id == Visibility)
                verify(z.draws == a.draws, "no draws");
            if (trial.id == Visibility)
                verify(z.wakes == a.wakes, "no timer");
        }
    }
    fclose(f);
}
static int windows() {
    int n = 0;
    HWND w = nullptr;
    while ((w = FindWindowExW(nullptr, w, petClass, nullptr)) != nullptr) {
        DWORD id = 0;
        GetWindowThreadProcessId(w, &id);
        if (id == pi.dwProcessId && IsWindowVisible(w))
            ++n;
    }
    return n;
}
static void groupTrial() {
    for (int count : {1, 2, 5, 1, 0, 1}) {
        unsigned mask = (1u << count) - 1;
        double t0 = sec();
        for (int i = 0; i < 5; i++)
            if ((metric(14) ^ mask) & (1u << i))
                action(Pets0 + i);
        printf("mask=%d prepare_ms=%.2f cache=%d\n", metric(14), (sec() - t0) * 1000, metric(15));
        verify(windows() == count, "matching live pet windows");
        Sleep(1400);
        Sample a{}, z{};
        verify(a.read(), "before");
        Sleep(12000);
        verify(z.read(), "after");
        double dt = z.time - a.time;
        printf("group count=%d interval=%.3f CPU=%.6f WS=%zu PWS=%zu private=%zu handles=%lu GDI=%lu "
               "USER=%lu threads=%u writes=%llu\n",
               count, dt, 100 * (z.cpu - a.cpu) / dt / GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),
               z.mem.WorkingSetSize, z.mem.PrivateWorkingSetSize, z.mem.PrivateUsage, z.handles, z.gdi,
               z.user, z.n, z.io.WriteTransferCount - a.io.WriteTransferCount);
        verify(windows() == count, "retained visible windows");
        if (count == 5) {
            action(SleepAll);
            action(Visibility);
            verify(windows() == 0, "hide five");
            action(Visibility);
            verify(windows() == 5, "restore five");
            action(Pets0);
            verify(windows() == 4 && metric(15) == 0, "release main cache");
            action(Solo);
            verify(windows() == 1 && metric(14) == 1, "return to solo");
            action(WalkNow);
        }
    }
}
// Isolated exercise of the released EXE. Only use a new extracted portable profile.
static void footprint() {
    if (metric(5) != 64 || metric(14) != 1) {
        verify(false, "default portable profile required");
        return;
    }
    action(Ultra);
    action(WalkNow);
    Sleep(350);
    auto inspect = [](int logical) {
        Sleep(750);
        Sample s{};
        verify(s.read(), "footprint sample");
        RECT r{};
        int px = MulDiv(logical, metric(10), 96);
        verify(GetWindowRect(pet, &r) && r.right - r.left == px && r.bottom - r.top == px &&
                   metric(5) == logical && windows() == 1,
               "DPI size");
        printf("logical=%d pixels=%d PWS=%zu WS=%zu private=%zu cache=%d handles=%lu gdi=%lu user=%lu\n",
               logical, px, s.mem.PrivateWorkingSetSize, s.mem.WorkingSetSize, s.mem.PrivateUsage, metric(15),
               s.handles, s.gdi, s.user);
        verify(s.mem.PrivateWorkingSetSize > 0 && s.mem.PrivateWorkingSetSize <= 20 * 1048576,
               "solo resident memory ceiling");
    };
    inspect(64);
    for (int n : {96, 128}) {
        action(SizeCycle);
        inspect(n);
    }
    for (int i = 128; i < 160; i++)
        action(SizeUp);
    inspect(160);
    action(SizeCycle);
    inspect(32);
    for (int i = 32; i > 24; i--)
        action(SizeDown);
    inspect(24);
    for (int n : {32, 48, 64}) {
        action(SizeCycle);
        inspect(n);
    }
    action(Pets1);
    action(FocusMode);
    verify(windows() == 0, "focus hides both");
    Sleep(150);
    int before = metric(0), signals = metric(1);
    Sleep(2400);
    verify(windows() == 0 && metric(0) == before && metric(1) == signals, "focus stops updates");
    ask(host, WM_TIMER, 2);
    verify(windows() == 2, "simulated focus timeout restores both");
    action(FocusMode);
    action(Visibility);
    verify(windows() == 2, "manual focus cancellation");
    action(Solo);
    action(Normal);
    verify(metric(9) == 0 && windows() == 1, "solo restored and saved");
}
static RECT boxOf(HWND w) {
    RECT r{};
    if (!GetWindowRect(w, &r))
        failed = true;
    return r;
}
static void pump(unsigned milliseconds) {
    auto end = GetTickCount64() + milliseconds;
    MSG msg{};
    while (GetTickCount64() < end) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(10);
    }
}
static void dragTo(int x, int y) {
    action(SitNow);
    RECT r = boxOf(pet);
    ask(pet, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(22, 24));
    ask(pet, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(22 + x - r.left, 24 + y - r.top));
    ask(pet, WM_LBUTTONUP, 0, MAKELPARAM(22, 24));
}
static void platforms() {
    // Real, blank top-level windows from this harness, on its private desktop only.
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.lpszClassName = L"TinyPawsFixture";
    wc.hInstance = GetModuleHandleW(nullptr);
    verify(RegisterClassW(&wc) != 0, "fixture registered");
    auto create = [&](int x, int y, int w, int h) {
        HWND f = CreateWindowExW(0, wc.lpszClassName, L"Fixture", WS_OVERLAPPEDWINDOW, x, y, w, h, nullptr,
                                 nullptr, wc.hInstance, nullptr);
        verify(f != nullptr, "create window");
        ShowWindow(f, SW_SHOWNOACTIVATE);
        pump(75);
        return f;
    };
    action(SitNow);
    RECT initial = boxOf(pet);
    int base = initial.bottom, n = initial.bottom - initial.top;
    int x = initial.left, y = base - 3 * n;
    HWND a = create(x - n, y, 5 * n, 3 * n);
    auto checkTop = [&](HWND w, const char* label) {
        auto p = boxOf(pet), r = boxOf(w);
        printf("support=%d top=%ld feet=%ld left=%ld expected-left=%ld\n", metric(18), r.top, p.bottom,
               p.left, r.left);
        verify(metric(18) == 1 && std::abs(p.bottom - r.top) < 16 && p.left >= r.left && p.right <= r.right,
               label);
    };
    dragTo(x, y - 2 * n);
    pump(1050);
    verify(!metric(18) && boxOf(pet).bottom == base, "taskbar only by default");
    action(Ledges);
    dragTo(x, y - 2 * n);
    pump(800);
    checkTop(a, "drop to caption");
    verify(metric(23) == 1, "targeted event hooks");
    auto placed = boxOf(pet);
    SetWindowPos(a, nullptr, x - n + 52, y - 37, 4 * n, 3 * n, SWP_NOZORDER | SWP_NOACTIVATE);
    pump(400);
    checkTop(a, "resize and follow");
    verify(std::abs(boxOf(pet).left - placed.left - 52) < 3, "follow horizontal move");
    HWND b = create(x + 2 * n, y - n - 37, 4 * n, 3 * n);
    pump(440);
    checkTop(a, "uncovered edge persists");
    auto from = boxOf(pet);
    action(LeapToEdge);
    verify(metric(19) == 1, "flight started");
    pump(380);
    auto mid = boxOf(pet);
    verify(mid.bottom < from.bottom && mid.left > from.left, "arc advances");
    pump(1200);
    checkTop(b, "land on second window");
    ShowWindow(b, SW_MINIMIZE);
    pump(1350);
    verify(!metric(18) && !metric(23) && boxOf(pet).bottom == base, "minimize detaches");
    DestroyWindow(b);
    dragTo(x, y - 2 * n);
    pump(750);
    checkTop(a, "reacquire");
    HWND cover = create(x - n, y - n, 5 * n, 2 * n);
    SetWindowPos(cover, HWND_TOP, x - n, y - n, 5 * n, 2 * n, SWP_NOACTIVATE);
    pump(1300);
    verify(!metric(18) && boxOf(pet).bottom == base, "covered edge detaches");
    DestroyWindow(cover);
    dragTo(x, y - 2 * n);
    pump(800);
    checkTop(a, "reacquire after reveal");
    DestroyWindow(a);
    pump(1250);
    verify(!metric(18) && !metric(23) && boxOf(pet).bottom == base, "destroy falls to taskbar");
    HWND target = create(x - n, y, 4 * n, 3 * n);
    action(LeapToEdge);
    pump(210);
    verify(metric(19) == 1, "second flight begins");
    DestroyWindow(target);
    pump(2000);
    verify(!metric(18) && !metric(19) && boxOf(pet).bottom == base, "target gone during flight");
    action(Ledges);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
}
static HWND gameLayer() {
    HWND w = FindWindowW(L"Static", L"TinyPaws.Play");
    DWORD pid{};
    GetWindowThreadProcessId(w, &pid);
    return pid == pi.dwProcessId ? w : nullptr;
}
static void games() {
    verify(!gameLayer() && metric(20) == 0, "no toy at startup");
    for (int id : {WiggleNow, ReachNow, ShakeOffNow}) {
        action(SitNow);
        action(id);
        int expected = id == WiggleNow ? Wiggle : id == ReachNow ? Reach : ShakeOff;
        int before = metric(0);
        pump(330);
        verify(metric(2) == expected && metric(0) > before, "new animation advances");
    }
    for (int id = ToyBall; id <= ToyLaser; ++id) {
        action(SitNow);
        double time = sec();
        action(id);
        double startCost = (sec() - time) * 1000;
        HWND w = gameLayer();
        verify(w && metric(20) == id, "game launched");
        if (!w)
            continue;
        auto style = GetWindowLongW(w, GWL_EXSTYLE);
        auto expected = WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT;
        verify((style & expected) == expected && GetForegroundWindow() != w, "no activation or clicks");
        auto r = boxOf(w);
        verify(WindowFromPoint({(r.left + r.right) / 2, (r.top + r.bottom) / 2}) != w, "actual pass through");
        Sample a{}, z{};
        verify(a.read(), "before play");
        pump(360);
        auto moved = boxOf(w);
        verify(!EqualRect(&r, &moved) || id == ToyLaser, "moving object");
        ask(pet, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(22, 24));
        ask(pet, WM_LBUTTONUP, 0, MAKELPARAM(22, 24));
        verify(metric(22) == 2, "tap to toss");
        pump(4750);
        verify(z.read(), "during play");
        double cpu =
            100 * (z.cpu - a.cpu) / (z.time - a.time) / GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
        printf("game=%d start_ms=%.3f seconds=%.3f contacts=%d draws=%d CPU=%.6f PWS=%zu writes=%llu\n", id,
               startCost, z.time - a.time, metric(21), z.draws - a.draws, cpu, z.mem.PrivateWorkingSetSize,
               z.io.WriteTransferCount - a.io.WriteTransferCount);
        verify(z.draws - a.draws > 30 && (id == ToyLaser || metric(21) > 0), "pet pursuit and contact");
        verify(cpu < 1.0 && z.mem.PrivateWorkingSetSize <= 20 * 1048576, "play budget");
        action(EndGame);
        verify(!gameLayer() && metric(20) == 0, "stop releases toy");
    }
    action(SitNow);
    action(ToyBall);
    action(Visibility);
    verify(!gameLayer() && !IsWindowVisible(pet), "hide cancels");
    action(Visibility);
    action(SitNow);
    action(ToyYarn);
    ask(pet, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 22));
    ask(pet, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(70, -20));
    verify(!gameLayer(), "drag cancels");
    ask(pet, WM_LBUTTONUP, 0, 0);
    action(SitNow);
    action(ToyBall);
    action(Motion);
    verify(!gameLayer(), "reduce cancels");
    action(ToyBall);
    verify(!gameLayer(), "reduce blocks start");
    action(Motion);
    action(SitNow);
    action(ToyBall);
    action(Pets0);
    verify(!gameLayer() && !windows(), "remove releases toy");
    action(Solo);
    action(SitNow);
    action(ToyButterfly);
    verify(gameLayer() != nullptr, "restart toy");
    pump(20700);
    verify(!gameLayer() && metric(20) == 0, "automatic game timeout");
}

static void ui();
int wmain(int argc, wchar_t** argv) {
    bool simulate = argc == 3 && !wcscmp(argv[2], L"--simulate-display");
    if ((argc != 2 && !simulate) || GetFileAttributesW(L"portable.mode") == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(L"TinyPaws.exe") == INVALID_FILE_ATTRIBUTES)
        return 2;
    if (!wcscmp(argv[1], L"footprint") && (GetFileAttributesW(L"TinyPaws-03a1") != INVALID_FILE_ATTRIBUTES ||
                                           GetLastError() != ERROR_FILE_NOT_FOUND))
        return 9;
    HANDLE mutex = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\TinyPaws.DesktopPet.alpha1");
    if (mutex) {
        CloseHandle(mutex);
        puts("active instance - refused");
        return 3;
    }
    bool guest = !wcscmp(argv[1], L"guest");
    bool monitorOff = !wcscmp(argv[1], L"launch-suspended");
    bool startup = !wcscmp(argv[1], L"launch-only") || monitorOff;
    if (simulate && (startup || guest))
        return 8;
    std::wstring name = L"TinyPawsTest" + std::to_wstring(GetCurrentProcessId());
    HDESK desktop{};
    if (!guest && !startup) {
        desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        if (!desktop || !SetThreadDesktop(desktop)) {
            printf("desktop error %lu\n", GetLastError());
            return 4;
        }
    } else if (guest) {
        wchar_t username[64]{};
        DWORD count = 64;
        if (!GetUserNameW(username, &count) || _wcsicmp(username, L"WDAGUtilityAccount"))
            return 5;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    STARTUPINFOW si{sizeof si};
    if (!guest && !startup)
        si.lpDesktop = name.data();
    wchar_t binary[32768]{};
    GetFullPathNameW(L"TinyPaws.exe", 32768, binary, nullptr);
    started = sec();
    if (!CreateProcessW(binary, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        printf("start error %lu\n", GetLastError());
        return 6;
    }
    while (sec() - started < 10 && WaitForSingleObject(pi.hProcess, 3) == WAIT_TIMEOUT) {
        host = owned(controllerClass);
        pet = owned(petClass);
        if (host && pet && (simulate || monitorOff)) {
            Sleep(500);
            printf("before test: visible=%d submitted=%d tray=%d portable=%d\n", IsWindowVisible(pet),
                   metric(0), metric(3), metric(6));
            if (simulate && !IsWindowVisible(pet) && !resumeTestWindow(host, pi.dwProcessId))
                failed = true;
            break;
        }
        if (host && pet && IsWindowVisible(pet))
            break;
    }
    printf("desktop=%s elapsed_to_observation_ms=%.3f visible=%d cpus=%lu screen=%dx%d\n",
           guest     ? "guest"
           : startup ? "interactive-launch"
                     : "private",
           1000 * (sec() - started), IsWindowVisible(pet), GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),
           GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    if (monitorOff && host && pet) {
        int initial = metric(0), initialWakes = metric(1);
        Sleep(4000);
        verify(metric(6) == 1, "portable profile");
        verify(metric(3) == 1, "Shell accepted tray icon");
        verify(!IsWindowVisible(pet) && metric(0) == initial && metric(1) == initialWakes,
               "suspended while display off");
        verify(metric(4) == 0, "renderer");
    } else if (host && pet && IsWindowVisible(pet)) {
        printf("dpi=%d frames=%d tray=%d portable=%d\n", metric(10), metric(0), metric(3), metric(6));
        fflush(stdout);
        if (metric(6) != 1)
            failed = true;
        else if (!wcscmp(argv[1], L"soak") || !wcscmp(argv[1], L"matrix"))
            sample(!wcscmp(argv[1], L"soak"), simulate);
        else if (!wcscmp(argv[1], L"group"))
            groupTrial();
        else if (!wcscmp(argv[1], L"footprint"))
            footprint();
        else if (!wcscmp(argv[1], L"platforms"))
            platforms();
        else if (!wcscmp(argv[1], L"games"))
            games();
        else if (startup) {
            Sleep(3000);
            verify(metric(3) == 1, "Shell accepted tray icon");
            verify(metric(0) > 10, "walking updates");
        } else if (wcscmp(argv[1], L"smoke"))
            ui();
        verify(metric(4) == 0, "renderer");
    } else
        failed = true;
    if (host)
        PostMessageW(host, WM_CLOSE, 0, 0);
    DWORD exitCode = 259;
    WaitForSingleObject(pi.hProcess, 6000);
    GetExitCodeProcess(pi.hProcess, &exitCode);
    printf("exit=%lu\n", exitCode);
    verify(exitCode == 0, "process exit");
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return failed ? 1 : 0;
}
static bool savePanel(HWND w, const wchar_t* name) {
    if (w != owned(panelClass))
        return false;
    RECT r{};
    GetClientRect(w, &r);
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB};
    void* px{};
    HBITMAP b = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &px, nullptr, 0);
    if (!dc || !b)
        return false;
    auto old = SelectObject(dc, b);
    BOOL ok = PrintWindow(w, dc, PW_CLIENTONLY);
    GdiFlush();
    if (ok) {
        Gdiplus::Bitmap img(r.right, r.bottom, r.right * 4, PixelFormat32bppRGB, static_cast<BYTE*>(px));
        CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
        ok = img.Save(name, &png) == Gdiplus::Ok;
    }
    SelectObject(dc, old);
    DeleteObject(b);
    DeleteDC(dc);
    return ok;
}
static void ui() {
    using namespace Gdiplus;
    GdiplusStartupInput in;
    ULONG_PTR token{};
    if (GdiplusStartup(&token, &in, nullptr) != Ok) {
        failed = true;
        return;
    }
    auto bits = GetWindowLongW(pet, GWL_EXSTYLE);
    auto expected = WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOPMOST;
    verify((bits & expected) == expected && !(bits & WS_EX_APPWINDOW), "exstyle");
    verify(GetForegroundWindow() != pet, "no activation");
    RECT r{};
    GetWindowRect(pet, &r);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(pet, MONITOR_DEFAULTTONEAREST), &mi);
    printf("pet=%ld,%ld %ldx%ld floor=%ld work=%ld\n", r.left, r.top, r.right - r.left, r.bottom - r.top,
           r.bottom, mi.rcWork.bottom);
    verify(r.bottom == mi.rcWork.bottom || r.bottom == mi.rcWork.bottom - 2, "taskbar floor");
    auto testHit = []() {
        RECT p{};
        GetWindowRect(pet, &p);
        return WindowFromPoint(POINT{(p.left + p.right) / 2, (p.top + p.bottom) / 2}) == pet &&
               WindowFromPoint(POINT{p.left + 1, p.top + 1}) != pet;
    };
    action(SitNow);
    Sleep(100);
    verify(testHit(), "body/alpha");
    action(Pass);
    verify((GetWindowLongW(pet, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0, "passthrough flag");
    GetWindowRect(pet, &r);
    verify(WindowFromPoint({(r.left + r.right) / 2, (r.top + r.bottom) / 2}) != pet, "passthrough actual");
    action(Pass);
    verify(testHit(), "restored body hit");
    auto initial = metric(0);
    double pressAt = sec();
    ask(pet, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(30, 35));
    double pressTime = 1000 * (sec() - pressAt);
    printf("press_ms=%.3f\n", pressTime);
    verify(metric(0) > initial && pressTime < 50, "press sends layer immediately");
    ask(pet, WM_LBUTTONUP, 0, MAKELPARAM(30, 35));
    verify(metric(2) == Happy, "pet click");
    ask(pet, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(30, 35));
    verify(metric(2) == Play, "play");
    action(SitNow);
    ask(pet, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(30, 35));
    double dragged = sec();
    ask(pet, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(90, -165));
    double dragMs = 1000 * (sec() - dragged);
    RECT shifted{};
    GetWindowRect(pet, &shifted);
    printf("drag_ms=%.3f dx=%ld dy=%ld\n", dragMs, shifted.left - r.left, shifted.top - r.top);
    verify(dragMs < 50 && shifted.left - r.left == 60 && shifted.top - r.top == -200, "drag follows grip");
    verify(metric(12) == 0, "ordinary drag is not shake");
    verify(metric(2) == Carry, "carried");
    ask(pet, WM_LBUTTONUP, 0, 0);
    verify(metric(2) == Fall, "dropped");
    Sleep(900);
    GetWindowRect(pet, &r);
    verify(r.bottom == mi.rcWork.bottom || r.bottom == mi.rcWork.bottom - 2, "landed");
    verify(testHit(), "post drag hit");
    ask(pet, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(35, 36));
    for (int j : {90, -145, 145, -145, 145})
        ask(pet, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(35 + j, 36));
    verify(metric(12) == 1, "shake while held");
    ask(pet, WM_LBUTTONUP, 0, 0);
    verify(metric(13) == 1 && metric(2) == Fall, "dizzy pending after drop");
    Sleep(790);
    verify(metric(2) == Dizzy, "dizzy after landing");
    int marks = metric(0);
    Sleep(490);
    verify(metric(0) > marks + 4, "dizzy animation progresses");
    Sleep(1600);
    verify(metric(2) == Sit, "dizziness fades");
    for (int act : {FeedNow, SniffNow, GroomNow, LookNow, BatNow}) {
        action(act);
        int firstUpdate = metric(0);
        Sleep(270);
        verify(metric(0) > firstUpdate, "extra motion progresses");
    }
    action(SitNow);
    action(Visibility);
    verify(!IsWindowVisible(pet), "hide");
    action(Visibility);
    verify(IsWindowVisible(pet) && testHit(), "show/hit");
    ask(host, WM_WTSSESSION_CHANGE, 7);
    verify(!IsWindowVisible(pet), "lock message");
    ask(host, WM_WTSSESSION_CHANGE, 8);
    verify(IsWindowVisible(pet), "unlock message");
    ask(host, WM_POWERBROADCAST, PBT_APMSUSPEND);
    verify(!IsWindowVisible(pet), "suspend message");
    ask(host, WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC);
    verify(IsWindowVisible(pet), "resume message");
    action(SizeCycle);
    verify(metric(5) == 96 && testHit(), "resize/hit");
    action(SizeUp);
    verify(metric(5) == 97, "custom size");
    action(SizeDown);
    verify(metric(5) == 96, "custom decrease");
    action(SitNow);
    action(SettingsPage);
    Sleep(200);
    HWND w = owned(panelClass);
    verify(w && IsWindowVisible(w), "panel");
    if (w) {
        auto click = [&](int id) {
            ask(GetDlgItem(w, id), BM_CLICK, 0);
            Sleep(50);
        };
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                click(Theme);
                std::wstring name = metric(7) ? L"ar-" : L"en-";
                name += metric(8) ? L"dark" : L"light";
                verify(savePanel(w, (name + L".png").c_str()), "capture settings");
                click(Gallery);
                verify(metric(17) == 5 && metric(14) == 1 && windows() == 1, "gallery preview only");
                int initialFrame = metric(16);
                Sleep(435);
                verify(metric(16) != initialFrame, "portrait animation progresses");
                click(Pick3);
                verify(ask(GetDlgItem(w, Nickname), WM_SETTEXT, 0, LPARAM(metric(7) ? L"ثلج" : L"Snow")) ==
                           TRUE,
                       "name input");
                click(Pace);
                click(TogglePet);
                verify(savePanel(w, (name + L"-gallery.png").c_str()), "capture gallery");
                click(CancelPets);
                verify(metric(17) == 0 && metric(14) == 1 && !GetDlgItem(w, Nickname),
                       "cancel and free gallery");
                click(AboutPage);
                verify(IsWindowVisible(GetDlgItem(w, Back)), "about navigation");
                verify(savePanel(w, (name + L"-about.png").c_str()), "capture about");
                click(Back);
                GUITHREADINFO gi{sizeof gi};
                GetGUIThreadInfo(pi.dwThreadId, &gi);
                verify(gi.hwndFocus == GetDlgItem(w, AboutPage), "focus after back");
            }
            click(Theme);
            click(Language);
        }
        click(Gallery);
        click(Pick3);
        verify(ask(GetDlgItem(w, Nickname), WM_GETTEXTLENGTH, 0) == 0, "draft was discarded");
        click(CancelPets);
        click(Motion);
        click(Gallery);
        int still = metric(16);
        Sleep(700);
        verify(metric(16) == still, "reduce motion stops gallery");
        click(CancelPets);
        click(Motion);
        click(Gallery);
        action(Visibility);
        still = metric(16);
        Sleep(710);
        verify(metric(16) == still, "hidden stops gallery");
        action(Visibility);
        click(CancelPets);
        verify(metric(9) == 0, "preference write");
        click(ClosePanel);
    }
    verify(!owned(panelClass), "panel released");
    Sample a{}, z{};
    a.read();
    for (int i = 0; i < 25; i++) {
        action(SettingsPage);
        ask(owned(panelClass), WM_CLOSE, 0);
    }
    Sleep(250);
    z.read();
    printf("GDI %lu to %lu USER %lu to %lu handles %lu to %lu\n", a.gdi, z.gdi, a.user, z.user, a.handles,
           z.handles);
    verify(z.gdi <= a.gdi && z.user <= a.user, "panel cycles GDI/USER");
    GdiplusShutdown(token);
}
