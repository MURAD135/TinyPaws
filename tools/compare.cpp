#include <windows.h>
#include <psapi.h>
#include <gdiplus.h>
#include <array>
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <memory>
using namespace Gdiplus;
constexpr int n = 64;
long long now() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}
double cpu() {
    FILETIME a, b, c, d;
    GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d);
    auto s = [](FILETIME t) { return 4294967296. * t.dwHighDateTime + t.dwLowDateTime; };
    return (s(c) + s(d)) / 10000.;
}
int main(int argc, char** argv) {
    bool plus = argc > 1 && *argv[1] == 'B';
    GdiplusStartupInput input;
    ULONG_PTR token{};
    if (plus && GdiplusStartup(&token, &input, nullptr) != Ok)
        return 1;
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), n, -n, 1, 32, BI_RGB};
    void* pixels{};
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!bmp || !dc)
        return 2;
    auto old = SelectObject(dc, bmp);
    static unsigned frames[8][n * n];
    for (int i = 0; i < 8; i++)
        for (int p = 0; p < n * n; p++) {
            unsigned a = unsigned((p + i) % 256);
            frames[i][p] = a << 24 | a << 16 | (a / 2) << 8 | a / 4;
        }
    std::unique_ptr<Bitmap> target, src[8];
    std::unique_ptr<Graphics> g;
    if (plus) {
        target.reset(new Bitmap(n, n, n * 4, PixelFormat32bppPARGB, (BYTE*)pixels));
        g.reset(new Graphics(target.get()));
        g->SetCompositingMode(CompositingModeSourceCopy);
        for (int i = 0; i < 8; i++)
            src[i].reset(new Bitmap(n, n, n * 4, PixelFormat32bppPARGB, (BYTE*)frames[i]));
    }
    auto blit = [&](int i) {
        if (plus) {
            if (g->DrawImage(src[i % 8].get(), 0, 0, n, n) != Ok)
                exit(3);
        } else
            memcpy(pixels, frames[i % 8], sizeof frames[0]);
    };
    for (int i = 0; i < 2048; i++)
        blit(i);
    LARGE_INTEGER fq;
    QueryPerformanceFrequency(&fq);
    static double samples[1000];
    double c = cpu();
    auto start = now();
    for (double& v : samples) {
        auto t = now();
        for (int i = 0; i < 256; i++)
            blit(i);
        v = (now() - t) * 1e6 / fq.QuadPart / 256;
    }
    auto elapsed = (now() - start) * 1000. / fq.QuadPart;
    c = cpu() - c;
    PROCESS_MEMORY_COUNTERS_EX m{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&m, sizeof m))
        return 4;
    std::sort(std::begin(samples), std::end(samples));
    bool equal = !memcmp(pixels, frames[7], sizeof frames[0]);
    printf("%s,256000,%.3f,%.3f,%zu,%zu,%.4f,%.4f,%.4f,%.4f,%d\n", plus ? "GDIplus_SourceCopy" : "DIB_copy",
           elapsed, c, m.WorkingSetSize, m.PrivateUsage, samples[499], samples[949], samples[989],
           samples[999], equal);
    g.reset();
    target.reset();
    for (auto& s : src)
        s.reset();
    if (plus)
        GdiplusShutdown(token);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    return equal ? 0 : 5;
}
