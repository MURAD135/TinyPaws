// Verify documented display messages between two instances of this test on a private desktop.
// The receiver only accepts data that Windows delivered in its own stack or mapped address range.
#include <windows.h>
#include <string>
#include <cstdio>
static LRESULT CALLBACK receiver(HWND w, UINT m, WPARAM a, LPARAM l) {
    if (m == WM_CLOSE) {
        PostQuitMessage(0);
        return 0;
    }
    if (m == WM_POWERBROADCAST && a == PBT_POWERSETTINGCHANGE && l) {
        MEMORY_BASIC_INFORMATION info{};
        if (!VirtualQuery(reinterpret_cast<void*>(l), &info, sizeof info) || info.State != MEM_COMMIT ||
            (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
            return -1;
        auto p = reinterpret_cast<const POWERBROADCAST_SETTING*>(l);
        if (p->PowerSetting == GUID_CONSOLE_DISPLAY_STATE && p->DataLength == 4)
            return 100 + p->Data[0];
        return -2;
    }
    return DefWindowProcW(w, m, a, l);
}
int wmain(int argc, wchar_t**) {
    if (argc == 2) {
        WNDCLASSW c{};
        c.lpszClassName = L"TinyPawsFixture";
        c.hInstance = GetModuleHandleW(nullptr);
        c.lpfnWndProc = receiver;
        if (!RegisterClassW(&c))
            return 5;
        auto w =
            CreateWindowW(c.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr);
        if (!w)
            return 6;
        MSG msg{};
        auto end = GetTickCount64() + 8000;
        while (GetTickCount64() < end) {
            MsgWaitForMultipleObjectsEx(0, nullptr, 250, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT)
                    return 0;
                DispatchMessageW(&msg);
            }
        }
        return 7;
    }
    std::wstring name = L"TPsignal" + std::to_wstring(GetCurrentProcessId());
    HDESK d = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!d || !SetThreadDesktop(d))
        return 2;
    STARTUPINFOW si{sizeof si};
    si.lpDesktop = name.data();
    PROCESS_INFORMATION child{};
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    wchar_t cmd[] = L"signal.exe receiver";
    if (!CreateProcessW(path, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &child))
        return 3;
    HWND target{};
    DWORD id{};
    for (int i = 0; i < 200; i++) {
        target = FindWindowW(L"TinyPawsFixture", nullptr);
        if (target) {
            GetWindowThreadProcessId(target, &id);
            if (id == child.dwProcessId)
                break;
        }
        Sleep(10);
    }
    if (!target || id != child.dwProcessId)
        return 4;
    bool good = true;
    for (DWORD state : {0u, 1u, 2u}) {
        struct Event {
            GUID guid;
            DWORD length, value;
        } event{GUID_CONSOLE_DISPLAY_STATE, 4, state};
        DWORD_PTR response{};
        auto ok = SendMessageTimeoutW(target, WM_POWERBROADCAST, PBT_POWERSETTINGCHANGE,
                                      reinterpret_cast<LPARAM>(&event), SMTO_ABORTIFHUNG, 1500, &response);
        printf("display=%lu reply=%lld delivered=%d\n", state, (long long)response, !!ok);
        if (!ok || response != 100 + state) {
            good = false;
            break;
        }
    }
    PostMessageW(target, WM_CLOSE, 0, 0);
    WaitForSingleObject(child.hProcess, 3000);
    DWORD code = 0;
    GetExitCodeProcess(child.hProcess, &code);
    CloseHandle(child.hProcess);
    CloseHandle(child.hThread);
    return good && !code ? 0 : 1;
}
