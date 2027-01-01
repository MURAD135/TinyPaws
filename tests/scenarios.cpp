// Targeted UI and restart checks. Only for a fresh, dedicated portable extraction.
#include <windows.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <cstdio>
#include <string>
#include <array>
#include <set>
#include "commands.hpp"
#include "storage.hpp"
#include "poses.hpp"
#include "simulation.hpp"
namespace {
using namespace paws;
using Microsoft::WRL::ComPtr;
bool ok = true;
bool simulate = false;
void check(bool value, const char* name) {
    printf("%s %s\n", value ? "PASS" : "FAIL", name);
    fflush(stdout);
    if (!value)
        ok = false;
}
std::wstring desktopName = L"TinyPawsScenario" + std::to_wstring(GetCurrentProcessId());
wchar_t exe[32768]{};
bool launch(PROCESS_INFORMATION& p) {
    STARTUPINFOW si{sizeof si};
    si.lpDesktop = desktopName.data();
    return CreateProcessW(exe, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &p) != FALSE;
}
HWND own(const wchar_t* cls, DWORD id) {
    auto w = FindWindowW(cls, nullptr);
    DWORD actual{};
    GetWindowThreadProcessId(w, &actual);
    return id == actual ? w : nullptr;
}
LRESULT send(HWND w, UINT message, WPARAM param, LPARAM other = 0) {
    DWORD_PTR reply{};
    if (!w || !SendMessageTimeoutW(w, message, param, other, SMTO_BLOCK | SMTO_ABORTIFHUNG, 3000, &reply)) {
        ok = false;
        return -1;
    }
    return LRESULT(reply);
}
struct TestSession {
    PROCESS_INFORMATION child{};
    HWND host{}, pet{};
    bool start() {
        if (!launch(child))
            return false;
        for (int i = 0; i < 300; i++) {
            if (WaitForSingleObject(child.hProcess, 10) != WAIT_TIMEOUT)
                return false;
            host = own(controllerClass, child.dwProcessId);
            pet = own(petClass, child.dwProcessId);
            if (host && pet && simulate) {
                Sleep(500);
                if (!resumeTestWindow(host, child.dwProcessId))
                    return false;
                return IsWindowVisible(pet) && get(6) == 1;
            }
            if (host && pet && IsWindowVisible(pet))
                return get(6) == 1;
        }
        return false;
    }
    int get(int which) { return int(send(host, stats, which)); }
    void act(int command) { send(host, WM_COMMAND, command); }
    HWND panel() { return own(panelClass, child.dwProcessId); }
    HWND focus() {
        GUITHREADINFO info{sizeof info};
        return GetGUIThreadInfo(child.dwThreadId, &info) ? info.hwndFocus : nullptr;
    }
    ~TestSession() {
        if (host)
            PostMessageW(host, WM_CLOSE, 0, 0);
        if (child.hProcess) {
            DWORD code = STILL_ACTIVE;
            WaitForSingleObject(child.hProcess, 5000);
            GetExitCodeProcess(child.hProcess, &code);
            check(code == 0, "child exit");
            CloseHandle(child.hProcess);
            CloseHandle(child.hThread);
        }
    }
};
void uia(HWND panel) {
    ComPtr<IUIAutomation> autoUI;
    HRESULT status =
        CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&autoUI));
    if (FAILED(status)) {
        printf("BLOCK UIA create %lx\n", status);
        return;
    }
    ComPtr<IUIAutomationElement> view;
    status = autoUI->ElementFromHandle(panel, &view);
    if (FAILED(status)) {
        printf("BLOCK UIA handle %lx\n", status);
        return;
    }
    ComPtr<IUIAutomationCondition> condition;
    VARIANT type{};
    type.vt = VT_I4;
    type.lVal = UIA_ButtonControlTypeId;
    status = autoUI->CreatePropertyCondition(UIA_ControlTypePropertyId, type, &condition);
    if (FAILED(status)) {
        printf("BLOCK UIA condition %lx\n", status);
        return;
    }
    ComPtr<IUIAutomationElementArray> buttons;
    status = view->FindAll(TreeScope_Descendants, condition.Get(), &buttons);
    if (FAILED(status)) {
        printf("BLOCK UIA enumeration %lx\n", status);
        return;
    }
    int count = 0, named = 0, focusable = 0;
    buttons->get_Length(&count);
    for (int i = 0; i < count; i++) {
        ComPtr<IUIAutomationElement> b;
        if (FAILED(buttons->GetElement(i, &b)))
            continue;
        BOOL offscreen = TRUE;
        if (FAILED(b->get_CurrentIsOffscreen(&offscreen)) || offscreen)
            continue;
        BSTR name = nullptr;
        if (SUCCEEDED(b->get_CurrentName(&name)) && name && SysStringLen(name))
            named++;
        SysFreeString(name);
        BOOL keyboard = FALSE;
        if (SUCCEEDED(b->get_CurrentIsKeyboardFocusable(&keyboard)) && keyboard)
            focusable++;
    }
    printf("UIA total=%d named_visible=%d focusable_visible=%d\n", count, named, focusable);
    check(named >= 15 && focusable >= 15, "UIA buttons");
}
void keyboard(TestSession& target) {
    HWND panel = target.panel();
    if (!panel) {
        check(false, "missing panel");
        return;
    }
    std::set<int> ids;
    for (int i = 0; i < 16; i++) {
        HWND focus = target.focus();
        if (!focus || !IsChild(panel, focus))
            break;
        ids.insert(GetDlgCtrlID(focus));
        PostMessageW(focus, WM_KEYDOWN, VK_TAB, 1);
        PostMessageW(focus, WM_KEYUP, VK_TAB, 0xC0000001);
        Sleep(55);
    }
    printf("Tab stop count %zu\n", ids.size());
    check(ids.size() == 15 && ids.count(FocusPage) && ids.count(Behavior), "tab navigation");
    uia(panel);
    if (HWND focus = target.focus())
        PostMessageW(focus, WM_KEYDOWN, VK_ESCAPE, 1);
    Sleep(150);
    check(!target.panel(), "escape closes panel");
    if (target.panel())
        send(target.panel(), WM_CLOSE, 0);
}
struct Counters {
    double busy, all, cpu;
    ULONGLONG tick;
    bool read(HANDLE process = nullptr) {
        auto seconds = [](FILETIME t) { return (4294967296. * t.dwHighDateTime + t.dwLowDateTime) / 1e7; };
        FILETIME idle{}, kernel{}, user{}, a{}, b{};
        if (!GetSystemTimes(&idle, &kernel, &user))
            return false;
        tick = GetTickCount64();
        all = seconds(kernel) + seconds(user);
        busy = all - seconds(idle);
        cpu = 0;
        if (process) {
            if (!GetProcessTimes(process, &a, &b, &kernel, &user))
                return false;
            cpu = seconds(kernel) + seconds(user);
        }
        return true;
    }
};
void background(TestSession* t) {
    Counters a{}, b{};
    HANDLE handle = t ? t->child.hProcess : nullptr;
    if (t)
        t->act(Nap);
    Sleep(1500);
    check(a.read(handle), "baseline start");
    Sleep(12000);
    check(b.read(handle), "baseline end");
    printf("system_busy_pct=%.5f active_pet=%d elapsed=%llu\n", 100 * (b.busy - a.busy) / (b.all - a.all),
           t != nullptr, b.tick - a.tick);
}
void fullscreen(TestSession& t) {
    HWND test = CreateWindowExW(0, L"STATIC", L"Private fullscreen fixture", WS_POPUP | WS_VISIBLE, 0, 0,
                                GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), nullptr,
                                nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!test) {
        printf("BLOCK fullscreen fixture\n");
        return;
    }
    SetForegroundWindow(test);
    Sleep(2300);
    if (GetForegroundWindow() == test) {
        check(!IsWindowVisible(t.pet), "synthetic fullscreen suppression");
        int before = t.get(0);
        Sleep(1000);
        check(t.get(0) == before, "no draw during fullscreen");
    } else
        printf("BLOCK synthetic fullscreen fixture did not own foreground\n");
    DestroyWindow(test);
    Sleep(2300);
    check(IsWindowVisible(t.pet), "return to work area");
}
void idle(TestSession& t) {
    double cpu = 0, elapsed = 0;
    int complete = 0;
    for (int i = 0; i < 5; i++) {
        t.act(JumpNow);
        Sleep(1580);
        Counters a{}, b{};
        if (t.get(2) != Idle || !a.read(t.child.hProcess))
            continue;
        Sleep(2100);
        if (!b.read(t.child.hProcess) || t.get(2) != Idle)
            continue;
        ++complete;
        cpu += b.cpu - a.cpu;
        elapsed += (b.tick - a.tick) / 1000.;
    }
    check(complete == 5 && elapsed >= 10, "five idle samples");
    if (elapsed > 0)
        printf("idle seconds=%.3f cpu_pct=%.6f n=%d\n", elapsed,
               100 * cpu / elapsed / GetActiveProcessorCount(ALL_PROCESSOR_GROUPS), complete);
}
void timed(TestSession& t) {
    for (int m : {Ultra, Normal, Smooth, Fast}) {
        t.act(m);
        t.act(WalkNow);
        Sleep(300);
        int base = t.get(0);
        Sleep(3000);
        int observed = t.get(0) - base;
        printf("walking mode=%d updates/3s=%d\n", m - Ultra, observed);
        check(observed > 20 && t.get(4) == 0, "mode progress");
    }
}
} // namespace
int wmain(int argc, wchar_t** argv) {
    simulate = argc == 2 && !wcscmp(argv[1], L"--simulate-display");
    using namespace paws;
    if (GetFileAttributesW(L"portable.mode") == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(L"TinyPaws-05a1") != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(L"TinyPaws.exe") == INVALID_FILE_ATTRIBUTES)
        return 2;
    HANDLE busy = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\TinyPaws.DesktopPet.alpha1");
    if (busy) {
        CloseHandle(busy);
        return 3;
    }
    HDESK d = CreateDesktopW(desktopName.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!d || !SetThreadDesktop(d))
        return 4;
    if (!GetFullPathNameW(L"TinyPaws.exe", 32768, exe, nullptr))
        return 5;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
        return 6;
    {
        background(nullptr);
        TestSession t;
        if (!t.start())
            return 7;
        background(&t);
        t.act(WakeUp);
        fullscreen(t);
        idle(t);
        check(t.get(5) == 64, "initial size");
        PROCESS_INFORMATION other{};
        if (!launch(other))
            return 8;
        DWORD code = STILL_ACTIVE;
        WaitForSingleObject(other.hProcess, 3500);
        GetExitCodeProcess(other.hProcess, &code);
        CloseHandle(other.hProcess);
        CloseHandle(other.hThread);
        Sleep(250);
        check(code == 0 && t.panel() != nullptr && IsWindowVisible(t.pet),
              "second launch opens existing settings");
        keyboard(t);
        t.act(Language);
        t.act(SettingsPage);
        Sleep(150);
        keyboard(t);
        timed(t);
        t.act(Gallery);
        auto w = t.panel();
        auto click = [&](int id) { send(GetDlgItem(w, id), BM_CLICK, 0); };
        check(w && t.get(17) == 5, "gallery ready");
        auto input = GetDlgItem(w, Nickname);
        check(send(input, WM_SETTEXT, 0, LPARAM(L"مشمش")) == TRUE, "Arabic name");
        click(Pace);
        click(Pick1);
        check(send(input, WM_SETTEXT, 0, LPARAM(L"Moon & Star")) == TRUE, "English name");
        click(Pace);
        click(Pace);
        click(Pace);
        click(TogglePet);
        click(SavePets);
        check(t.get(14) == 3 && t.get(17) == 0 && !t.get(9), "save both pets");
        click(Behavior);
        check(t.focus() == GetDlgItem(w, SocialOption), "behavior first tab");
        click(ExploreOption);
        click(ShakeOption);
        click(SocialOption);
        check(!t.get(29) && t.get(28) == 1 && t.get(31) == 1, "draft does not mutate settings");
        click(CancelBehavior);
        check(!t.get(29) && t.get(28) == 1 && !t.get(32) && !GetDlgItem(w, SocialOption) &&
                  t.focus() == GetDlgItem(w, Behavior),
              "behavior cancel");
        click(Behavior);
        std::set<int> options;
        for (int step = 0; step < 8; step++) {
            auto control = t.focus();
            if (!control || !IsChild(w, control))
                break;
            options.insert(GetDlgCtrlID(control));
            PostMessageW(control, WM_KEYDOWN, VK_TAB, 1);
            PostMessageW(control, WM_KEYUP, VK_TAB, 0xc0000001);
            Sleep(66);
        }
        check(options.size() == 7 && options.count(SaveBehavior) && options.count(SurfaceOption) &&
                  options.count(ExploreOption),
              "seven behavior tab stops");
        click(SocialOption);
        click(MomentumOption);
        click(ShakeOption);
        click(ExploreOption);
        click(SaveBehavior);
        check(t.get(28) == 0 && t.get(29) == 1 && t.get(30) == 0 && t.get(31) == 2 && t.get(32) == 1 &&
                  !t.get(9),
              "behavior applied with linked ledges");
        click(Behavior);
        click(SurfaceOption);
        click(SaveBehavior);
        check(t.get(29) == 0 && t.get(32) == 0 && !t.get(9), "turning edges off also disables exploration");
        click(FocusPage);
        auto edit = GetDlgItem(w, AppInput0);
        check(edit && t.focus() == edit, "focus first edit");
        check(send(edit, WM_SETTEXT, 0, LPARAM(L"bad/path.exe")) == TRUE, "invalid fixture");
        click(SaveFocus);
        check(edit == GetDlgItem(w, AppInput0) && t.focus() == edit, "path refused");
        check(send(edit, WM_SETTEXT, 0, LPARAM(L"Scenarios.exe")) == TRUE, "first name");
        auto second = GetDlgItem(w, AppInput0 + 1);
        check(send(second, WM_SETTEXT, 0, LPARAM(L"scenarios.EXE")) == TRUE, "duplicate fixture");
        click(SaveFocus);
        check(t.focus() == second && IsWindowVisible(second), "duplicate refused");
        check(send(second, WM_SETTEXT, 0, LPARAM(L"محرر.exe")) == TRUE, "Arabic app");
        click(AvoidPointer);
        click(SaveFocus);
        check(!GetDlgItem(w, AppInput0) && t.focus() == GetDlgItem(w, FocusPage) && !t.get(9),
              "focus save and release");
        click(FocusPage);
        std::set<int> stops;
        for (int step = 0; step < 8; step++) {
            HWND control = t.focus();
            if (!control || !IsChild(w, control))
                break;
            stops.insert(GetDlgCtrlID(control));
            PostMessageW(control, WM_KEYDOWN, VK_TAB, 1);
            PostMessageW(control, WM_KEYUP, VK_TAB, 0xc0000001);
            Sleep(60);
        }
        check(stops.size() == 7 && stops.count(SaveFocus) && stops.count(AppInput0 + 3),
              "focus seven tab stops");
        click(CancelFocus);
        HWND fixture = CreateWindowExW(0, L"STATIC", L"Focus fixture", WS_CAPTION | WS_VISIBLE, 15, 15, 330,
                                       140, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        check(fixture != nullptr, "private focus fixture");
        if (fixture) {
            Store actual{L"TinyPaws-05a1"};
            auto rules = actual.load().focus;
            check(!actual.blocked && rules.invalidSlot() == -1 && rules.hides(fixture, t.child.dwProcessId) &&
                      !rules.hides(t.pet, t.child.dwProcessId) && !rules.hides(nullptr, t.child.dwProcessId),
                  "saved rules match real fixture executable and spare pet");
            SetForegroundWindow(fixture);
            Sleep(450);
            if (GetForegroundWindow() == fixture) {
                check(!IsWindowVisible(t.pet), "exclude foreground app");
                int wakes = t.get(1), draws = t.get(0);
                Sleep(2150);
                check(t.get(1) == wakes && t.get(0) == draws, "excluded suspends timer and rendering");
                SetForegroundWindow(w);
                Sleep(450);
                if (GetForegroundWindow() == w)
                    check(IsWindowVisible(t.pet), "focus resume");
                else
                    puts("BLOCK private desktop focus resume");
            } else
                puts("BLOCK private desktop foreground unavailable for focus");
            DestroyWindow(fixture);
        }
        t.act(Solo);
        send(w, WM_CLOSE, 0);
        t.act(Pin);
        t.act(WalkNow);
        RECT r{}, s{};
        GetWindowRect(t.pet, &r);
        Sleep(500);
        GetWindowRect(t.pet, &s);
        check(r.left == s.left, "pin");
        t.act(Pin);
        t.act(Motion);
        t.act(PlayNow);
        Sleep(1300);
        check(t.get(2) != Jump, "reduce motion");
        t.act(Motion);
        t.act(Quiet);
        t.act(Quiet);
        t.act(SizeCycle);
        t.act(SizeUp);
        check(t.get(5) == 97 && t.get(9) == 0, "write 96 then 97");
    }
    {
        TestSession t;
        if (!t.start())
            return 9;
        check(t.get(5) == 97, "persisted through restart");
    }
    Store s{L"TinyPaws-05a1"};
    auto prefs = s.load();
    check(!wcscmp(prefs.profiles[0].name, L"مشمش") && !wcscmp(prefs.profiles[1].name, L"Moon & Star") &&
              prefs.profiles[0].pace == 1 && prefs.profiles[1].pace == 3,
          "independent names and pace after restart");
    check(prefs.focus.avoid == 1 && prefs.focus.matches(L"scenarios.exe") &&
              prefs.focus.matches(L"محرر.exe") && !prefs.focus.apps[2][0] && !prefs.focus.apps[3][0],
          "focus persists after restart");
    check(prefs.social == 0 && !prefs.explore && !prefs.ledges && !prefs.momentum && prefs.shake == 2,
          "behavior settings survive restart");
    if (s.current < 0 || prefs.size != 97 || s.blocked)
        return 10;
    // Damage only the newest slot just created in this empty test-owned profile.
    auto file = s.file(s.current);
    HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return 11;
    DWORD bytes{};
    const BYTE bad = 0;
    bool corrupt = WriteFile(f, &bad, 1, &bytes, nullptr) && bytes == 1 && FlushFileBuffers(f);
    CloseHandle(f);
    if (!corrupt)
        return 12;
    {
        TestSession t;
        if (!t.start())
            return 13;
        check(t.get(5) == 96, "recover previous 96 after corruption");
        t.act(SizeDown);
        check(t.get(5) == 95 && t.get(9) == 0, "save after recovery");
    }
    {
        TestSession t;
        if (!t.start())
            return 14;
        check(t.get(5) == 95, "new save survives restart");
    }
    CoUninitialize();
    return ok ? 0 : 1;
}
