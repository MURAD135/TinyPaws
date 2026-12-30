// Measure first successful layer submission separately from a physically lit screen.
// Targets a known TinyPaws executable. No settings changes, input simulation, or screen access.
#include <windows.h>
#include <chrono>
#include <string>
#include <cstdio>
#include "commands.hpp"
using namespace paws;
static double millis() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2)
        return 1;
    bool primary = !wcscmp(argv[1], L"standalone");
    bool portable = GetFileAttributesW(L"portable.mode") != INVALID_FILE_ATTRIBUTES;
    if (primary == portable)
        return 2;
    HANDLE mutex = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\TinyPaws.DesktopPet.alpha1");
    if (mutex) {
        CloseHandle(mutex);
        return 3;
    }
    std::wstring name = L"TinyPawsTiming" + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW si{sizeof si};
    if (!primary) {
        HDESK desk = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        if (!desk || !SetThreadDesktop(desk))
            return 4;
        si.lpDesktop = name.data();
    }
    wchar_t path[MAX_PATH]{};
    if (!GetFullPathNameW(L"TinyPaws.exe", MAX_PATH, path, nullptr))
        return 5;
    PROCESS_INFORMATION pi{};
    double start = millis();
    if (!CreateProcessW(path, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        return 6;
    auto find = [&](LPCWSTR cls) {
        auto w = FindWindowW(cls, nullptr);
        DWORD id{};
        if (w)
            GetWindowThreadProcessId(w, &id);
        return id == pi.dwProcessId ? w : nullptr;
    };
    HWND host{}, pet{};
    auto metric = [&](int idx) {
        DWORD_PTR reply{};
        return host && SendMessageTimeoutW(host, stats, idx, 0, SMTO_BLOCK | SMTO_ABORTIFHUNG, 1000, &reply)
                   ? int(reply)
                   : -1;
    };
    double first = -1, created = -1, visible = -1;
    while (millis() - start < 2000 && WaitForSingleObject(pi.hProcess, 2) == WAIT_TIMEOUT) {
        if (!host)
            host = find(controllerClass);
        if (!pet)
            pet = find(petClass);
        if (host && pet) {
            if (created < 0)
                created = millis() - start;
            if (first < 0 && metric(0) > 0)
                first = millis() - start;
            if (visible < 0 && IsWindowVisible(pet))
                visible = millis() - start;
            if (first >= 0 && millis() - start > 100)
                break;
        }
    }
    Sleep(1200);
    int tray = metric(3), savedProfile = metric(6), draws = metric(0), errors = metric(4);
    printf("kind=%s window_ms=%.3f submission_ms=%.3f visibleStyle_ms=%.3f visibleEnd=%d frames=%d errors=%d "
           "tray=%d portable=%d\n",
           primary ? "standalone" : "private", created, first, visible, IsWindowVisible(pet), draws, errors,
           tray, savedProfile);
    if (host)
        PostMessageW(host, WM_CLOSE, 0, 0);
    WaitForSingleObject(pi.hProcess, 5000);
    DWORD code = STILL_ACTIVE;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    printf("exit=%lu\n", code);
    if (code || created < 0 || savedProfile != int(portable) || errors || (primary && tray != 1))
        return 7;
    return !primary && (first < 0 || first >= 500) ? 8 : 0;
}
