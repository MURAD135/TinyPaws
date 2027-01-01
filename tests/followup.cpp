// Independent sampler for retained panel resources and detailed movement intervals.
// Runs only in a fresh portable test folder, on a new private desktop. No injected input.
#include <windows.h>
#include <psapi.h>
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include "commands.hpp"
#include "poses.hpp"
#include "simulation.hpp"

namespace {
using namespace paws;
using std::chrono::duration;
using std::chrono::steady_clock;
double now() { return duration<double>(steady_clock::now().time_since_epoch()).count(); }
double seconds(FILETIME f) {
    return (double(f.dwHighDateTime) * 4294967296. + f.dwLowDateTime) / 1e7;
}
void require(bool success, const char* reason) {
    if (!success)
        throw reason;
}
struct Session {
    PROCESS_INFORMATION process{};
    HDESK original{}, desktop{};
    HWND host{}, pet{};
    int displaySignals{};
    bool allowDisplay{};
    HWND find(const wchar_t* name) const {
        HWND view = FindWindowW(name, nullptr);
        DWORD pid{};
        return view && GetWindowThreadProcessId(view, &pid) && pid == process.dwProcessId ? view : nullptr;
    }
    int message(HWND window, UINT code, WPARAM key, LPARAM arg = 0) const {
        DWORD_PTR result{};
        DWORD pid{};
        require(window && GetWindowThreadProcessId(window, &pid) && pid == process.dwProcessId,
                "message outside owned process");
        require(SendMessageTimeoutW(window, code, key, arg, SMTO_ABORTIFHUNG | SMTO_BLOCK, 4000, &result),
                "message timeout");
        return int(result);
    }
    int metric(int key, int index = 0) const { return message(host, stats, key, index); }
    void action(int cmd) const { message(host, WM_COMMAND, cmd); }
    void visible() {
        if (!IsWindowVisible(pet) && allowDisplay && displaySignals < 3) {
            require(resumeTestWindow(host, process.dwProcessId), "private display notification");
            ++displaySignals;
            Sleep(150);
        }
        require(IsWindowVisible(pet), "not visible");
    }
    void open(bool simulated) {
        allowDisplay = simulated;
        require(GetFileAttributesW(L"TinyPaws-05a1") == INVALID_FILE_ATTRIBUTES &&
                    GetLastError() == ERROR_FILE_NOT_FOUND &&
                    GetFileAttributesW(L"portable.mode") != INVALID_FILE_ATTRIBUTES,
                "new portable directory needed");
        HANDLE mutex = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\TinyPaws.DesktopPet.alpha1");
        if (mutex) {
            CloseHandle(mutex);
            throw "existing instance";
        }
        require(GetLastError() == ERROR_FILE_NOT_FOUND, "could not confirm instance isolation");
        std::wstring name = L"TinyPawsTestFollowup" + std::to_wstring(GetCurrentProcessId());
        original = GetThreadDesktop(GetCurrentThreadId());
        desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        require(original && desktop && SetThreadDesktop(desktop), "private desktop");
        STARTUPINFOW si{sizeof si};
        si.lpDesktop = name.data();
        wchar_t path[32768]{};
        auto len = GetFullPathNameW(L"TinyPaws.exe", 32768, path, nullptr);
        require(len && len < 32768 && CreateProcessW(path, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                                                    &si, &process), "create child");
        const double until = now() + 6.;
        do {
            Sleep(20);
            host = find(controllerClass);
            pet = find(petClass);
        } while ((!host || !pet) && now() < until && WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT);
        require(host && pet, "owned windows");
        Sleep(600);
        visible();
        require(metric(6) == 1 && metric(5) == 64 && metric(14) == 1, "portable defaults");
        printf("private desktop logical=%lu DPI=%d\n", GetActiveProcessorCount(ALL_PROCESSOR_GROUPS), metric(10));
    }
    bool close() {
        bool ok = true;
        if (process.hProcess) {
            if (HWND own = find(controllerClass))
                PostMessageW(own, WM_CLOSE, 0, 0);
            DWORD status{};
            ok = WaitForSingleObject(process.hProcess, 6000) == WAIT_OBJECT_0 &&
                 GetExitCodeProcess(process.hProcess, &status) && status == 0;
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            process = {};
        }
        if (desktop && original) {
            if (!SetThreadDesktop(original) || !CloseDesktop(desktop))
                ok = false;
            desktop = nullptr;
        }
        printf("displaySignals=%d\n", displaySignals);
        return ok;
    }
};
struct Data {
    PROCESS_MEMORY_COUNTERS_EX2 mem{sizeof mem};
    IO_COUNTERS io{};
    DWORD handles{}, gdi{}, user{};
    int draws{}, signals{}, pose{};
    double t{}, cpu{}, all{}, idle{};
    explicit Data(const Session& s) {
        const auto h = s.process.hProcess;
        FILETIME a{}, b{}, c{}, d{}, z{}, k{}, u{};
        require(GetProcessTimes(h, &a, &b, &c, &d) && GetSystemTimes(&z, &k, &u) &&
                    GetProcessHandleCount(h, &handles) && GetProcessIoCounters(h, &io) &&
                    GetProcessMemoryInfo(h, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem), sizeof mem),
                "external sample");
        t = now();
        cpu = seconds(c) + seconds(d);
        all = seconds(k) + seconds(u);
        idle = seconds(z);
        gdi = GetGuiResources(h, GR_GDIOBJECTS);
        user = GetGuiResources(h, GR_USEROBJECTS);
        draws = s.metric(0);
        signals = s.metric(1);
        pose = s.metric(2);
        require(draws > 0 && gdi > 0 && user > 0 && mem.PrivateWorkingSetSize > 0 && s.metric(4) == 0,
                "valid resources and renderer");
    }
    void log(FILE* csv, const char* state, int rounds) const {
        fprintf(csv, "%s,%d,%zu,%zu,%zu,%lu,%lu,%lu,%d,%d,%llu\n", state, rounds, mem.WorkingSetSize,
                mem.PrivateWorkingSetSize, mem.PrivateUsage, handles, gdi, user, draws, signals, io.WriteTransferCount);
        fflush(csv);
        require(mem.PrivateWorkingSetSize <= 20 * 1024 * 1024, "private working set gate");
    }
};
struct CSV {
    FILE* f{};
    explicit CSV(const char* name) {
        require(fopen_s(&f, name, "wx") == 0 && f, "new CSV required");
    }
    ~CSV() { if (f) fclose(f); }
};
// Collect neighbouring whole-machine intervals. A variation in background work is not a game FPS measurement.
void withoutPets(const char* name) {
    CSV csv(name);
    fprintf(csv.f, "bin,seconds,system_pct\n");
    auto alone = [] {
        HANDLE existing = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\TinyPaws.DesktopPet.alpha1");
        if (existing) {
            CloseHandle(existing);
            throw "another TinyPaws process started";
        }
        require(GetLastError() == ERROR_FILE_NOT_FOUND, "baseline isolation unavailable");
    };
    auto snapshot = [] {
        FILETIME idle{}, kernel{}, active{};
        require(!!GetSystemTimes(&idle, &kernel, &active), "host sample");
        return std::array<double, 3>{now(), seconds(idle), seconds(kernel) + seconds(active)};
    };
    alone();
    auto prior = snapshot();
    for (int k = 0; k < 15; ++k) {
        Sleep(2000);
        auto current = snapshot();
        alone();
        require(current[2] > prior[2] && current[0] > prior[0], "invalid baseline interval");
        fprintf(csv.f, "%d,%.6f,%.5f\n", k, current[0] - prior[0],
                100 * (1. - (current[1] - prior[1]) / (current[2] - prior[2])));
        prior = current;
    }
    printf("PASS no-app observations %s\n", name);
}
void retention(Session& s, bool modern) {
    CSV csv("retention.csv");
    auto f = csv.f;
    fprintf(f, "phase,cycles,ws_B,pws_B,private_B,handles,gdi,user,draws,signals,writes_B\n");
    // Keep the body in one pose for fair comparison of the resources retained after closing.
    s.action(Nap);
    Sleep(300);
    s.action(Pause);
    Sleep(300);
    Data(s).log(f, "before", 0);
    auto cycle = [&](int page, bool inspect) {
        s.action(SettingsPage);
        HWND w = s.find(panelClass);
        require(w && IsWindowVisible(w), "open settings");
        if (page) {
            s.message(GetDlgItem(w, page), BM_CLICK, 0);
            if (page == Gallery)
                require(s.metric(17) == 5 && GetDlgItem(w, Nickname), "five cached previews");
            if (page == Behavior)
                require(IsWindowVisible(GetDlgItem(w, ShakeOption)), "behavior controls");
            if (page == FocusPage)
                require(IsWindowVisible(GetDlgItem(w, AppInput0)), "focus controls");
            if (page == AboutPage)
                require(IsWindowVisible(GetDlgItem(w, Back)), "about controls");
        }
        Sleep(inspect ? 420 : 25);
        if (inspect)
            Data(s).log(f, "open", 0);
        s.message(w, WM_CLOSE, 0);
        require(!s.find(panelClass) && s.metric(17) == 0, "release settings and previews");
    };
    cycle(0, true);
    Sleep(500);
    Data(s).log(f, "first_close", 0);
    const int pages[] = {0, FocusPage, Gallery, AboutPage, modern ? Behavior : 0};
    for (int k = 0; k < 40; ++k)
        cycle(pages[k % 5], false);
    Sleep(2500);
    const Data base(s);
    base.log(f, "warm", 0);
    for (int k = 1; k <= 200; ++k) {
        cycle(pages[(k - 1) % 5], false);
        if (k % 20 == 0) {
            s.visible();
            Sleep(400);
            Data(s).log(f, "closed", k);
        }
    }
    Sleep(5000);
    const Data last(s);
    last.log(f, "settled", 200);
    printf("panels=241 warmup=40 measured=200 handles=%lu/%lu gdi=%lu/%lu user=%lu/%lu pws=%zu/%zu\n",
           base.handles, last.handles, base.gdi, last.gdi, base.user, last.user, base.mem.PrivateWorkingSetSize,
           last.mem.PrivateWorkingSetSize);
    require(last.gdi <= base.gdi && last.user <= base.user, "GUI counts after warm-up");
    require(last.io.WriteTransferCount == base.io.WriteTransferCount, "closing without saving must not write");
    s.action(Pause);
    s.action(WalkNow);
    Sleep(1500);
    s.visible();
    const Data resumed(s);
    resumed.log(f, "resumed", 200);
    require(resumed.draws > last.draws + 12, "walking recovers after panel cycles");
    puts("PASS release 200 additional panels and resume");
}
void movement(Session& s) {
    CSV csv("movement.csv");
    fprintf(csv.f,"pose,bin,seconds,system_pct,cpu_pct,poseStart,poseEnd,updates,signals,pws_B,writes_B,longest_ms,over80ms\n");
    CSV raw("intervals.csv");
    fprintf(raw.f,"pose,bin,ordinal,interval_us\n");
    for (auto gait : {Walk, Run}) {
        int cmd = gait == Walk ? WalkNow : RunNow;
        const char* tag = gait == Walk ? "walk" : "run";
        s.action(cmd);
        Sleep(1300);
        s.visible();
        Data last(s);
        const Data initial = last;
        std::vector<int> intervals;
        double next = now() + (gait == Walk ? 2.5 : 1.2);
        for (int bin = 0; bin < 30; ++bin) {
            // Bins are at least two seconds. No polling for frames between the fixed observations.
            double until = last.t + 2.;
            for (;;) {
                const double at = now();
                if (at >= until)
                    break;
                if (at >= next) {
                    s.action(cmd);
                    next = at + (gait == Walk ? 2.5 : 1.2);
                    continue;
                }
                Sleep(DWORD(std::ceil(1000 * (std::min(until, next) - at))));
            }
            s.visible();
            Data current(s);
            auto n = current.draws - last.draws;
            require(n > 0 && n < 500 && current.all > last.all && current.t > last.t, "continuous observations");
            int worst = 0, stalls = 0;
            for (int index = last.draws; index < current.draws; ++index) {
                if (index == initial.draws)
                    continue;
                int us = s.metric(11, index % 512);
                require(us > 0, "positive interval");
                intervals.push_back(us);
                fprintf(raw.f, "%s,%d,%d,%d\n", tag, bin, index - initial.draws, us);
                worst = std::max(worst, us);
                stalls += us > 80000;
            }
            const double elapsed = current.t - last.t;
            fprintf(csv.f, "%s,%d,%.6f,%.5f,%.7f,%d,%d,%d,%d,%zu,%llu,%.3f,%d\n", tag, bin, elapsed,
                    100 * (1. - (current.idle - last.idle)/(current.all - last.all)),
                    100 * (current.cpu - last.cpu)/elapsed/GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),
                    last.pose, current.pose, n, current.signals - last.signals, current.mem.PrivateWorkingSetSize,
                    current.io.WriteTransferCount-last.io.WriteTransferCount, worst / 1000., stalls);
            fflush(csv.f);
            fflush(raw.f);
            last = current;
        }
        std::sort(intervals.begin(), intervals.end());
        auto pct = [&](double q) { return intervals[size_t(std::ceil(q * intervals.size())) - 1] * .001; };
        const double duration = last.t - initial.t;
        double cpu = 100 * (last.cpu - initial.cpu) / duration / GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
        printf("command=%s seconds=%.4f frames=%zu CPU=%.6f p50=%.3f p95=%.3f p99=%.3f max=%.3f\n",
               tag, duration, intervals.size() + 1, cpu, pct(.5), pct(.95), pct(.99), pct(1));
        require(duration >= 60 && intervals.size()+1 >= 12 * duration, "sustained movement");
        require(last.io.WriteTransferCount == initial.io.WriteTransferCount, "no movement writes");
        if (gait == Walk)
            require(cpu < .3, "walking CPU");
    }
    puts("PASS two sustained command streams");
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4 || wcscmp(argv[3], L"--simulate-display") ||
        (wcscmp(argv[2], L"modern") && wcscmp(argv[2], L"prior")) ||
        (wcscmp(argv[1], L"panels") && wcscmp(argv[1], L"motion")))
        return 2;
    int status = 0;
    Session test;
    try {
        if (!wcscmp(argv[1], L"motion"))
            withoutPets("before.csv");
        test.open(true);
        if (!wcscmp(argv[1], L"panels"))
            retention(test, !wcscmp(argv[2], L"modern"));
        else
            movement(test);
    } catch (const char* why) {
        printf("FAIL %s\n", why);
        status = 1;
    }
    if (!test.close()) {
        puts("FAIL orderly exit");
        status = 1;
    } else
        puts("PASS orderly exit");
    if (!status && !wcscmp(argv[1], L"motion")) {
        try {
            withoutPets("after.csv");
        } catch (const char* why) {
            printf("FAIL %s\n", why);
            status = 1;
        }
    }
    return status;
}
