// Read-only, uses the same display state notification as the application.
#include <windows.h>
#include <cstdio>
#include <string>
static int state = -1;
LRESULT CALLBACK listen(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_POWERBROADCAST && wp == PBT_POWERSETTINGCHANGE && lp) {
        auto p = reinterpret_cast<POWERBROADCAST_SETTING*>(lp);
        if (p->PowerSetting == GUID_CONSOLE_DISPLAY_STATE && p->DataLength == 4)
            state = p->Data[0];
        return TRUE;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
int main() {
    auto name = L"TinyPawsPower" + std::to_wstring(GetCurrentProcessId());
    auto desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop || !SetThreadDesktop(desktop))
        return 1;
    WNDCLASSW c{};
    c.lpfnWndProc = listen;
    c.lpszClassName = L"PowerSample";
    c.hInstance = GetModuleHandleW(nullptr);
    if (!RegisterClassW(&c))
        return 2;
    auto w =
        CreateWindowW(c.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr);
    auto token =
        RegisterPowerSettingNotification(w, &GUID_CONSOLE_DISPLAY_STATE, DEVICE_NOTIFY_WINDOW_HANDLE);
    if (!token)
        return 3;
    auto end = GetTickCount64() + 3500;
    while (state < 0 && GetTickCount64() < end) {
        MsgWaitForMultipleObjectsEx(0, nullptr, 300, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    SYSTEM_POWER_STATUS s{};
    printf("console_display=%d AC=%d\n", state, GetSystemPowerStatus(&s) ? (int)s.ACLineStatus : -1);
    UnregisterPowerSettingNotification(token);
    DestroyWindow(w);
    return state < 0 ? 4 : 0;
}
