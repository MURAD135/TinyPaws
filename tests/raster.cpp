// Standalone and offscreen. Never opens a display window or asks for hardware rendering.
#include <windows.h>
#include <psapi.h>
#include <d2d1.h>
#include <gdiplus.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include "render.hpp"
namespace {
using namespace paws;
enum Engine {
    Compact,
    Copy,
    Plus,
    Direct
};
double timeSec() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void expect(bool ok, const char* text) {
    if (!ok)
        throw text;
}
void result(HRESULT code, const char* text) {
    if (FAILED(code)) {
        printf("HRESULT=0x%08lx\n", static_cast<unsigned long>(code));
        throw text;
    }
}
struct Sample {
    PROCESS_MEMORY_COUNTERS_EX2 mem{sizeof mem};
    double cpuMs{};
    Sample() {
        const HANDLE self = GetCurrentProcess();
        FILETIME a{}, b{}, c{}, d{};
        expect(!!GetProcessMemoryInfo(self, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem), sizeof mem) &&
                   GetProcessTimes(self, &a, &b, &c, &d),
               "process sample");
        auto ticks = [](FILETIME t) { return t.dwHighDateTime * 4294967296. + t.dwLowDateTime; };
        cpuMs = (ticks(c) + ticks(d)) / 10000.;
    }
};
constexpr int count = frames[Walk] + frames[Run];
struct RunBench {
    Engine engine;
    int n;
    Tabby atlas;
    Surface out;
    std::vector<DWORD> prepared;
    std::array<std::unique_ptr<Gdiplus::Bitmap>, count> gdi;
    std::unique_ptr<Gdiplus::Bitmap> dst;
    std::unique_ptr<Gdiplus::Graphics> gfx;
    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1DCRenderTarget> target;
    std::array<ComPtr<ID2D1Bitmap>, count> images;
    RunBench(Engine chosen, int width) : engine(chosen), n(width) {}
    void init() {
        expect(atlas.load(n) && out.create(n), "embedded core");
        if (engine == Plus) {
            dst = std::make_unique<Gdiplus::Bitmap>(n, n, 4 * n, PixelFormat32bppPARGB,
                                                    reinterpret_cast<BYTE*>(out.pixels));
            expect(dst->GetLastStatus() == Gdiplus::Ok, "GDI+ destination");
            gfx.reset(Gdiplus::Graphics::FromImage(dst.get()));
            expect(gfx && gfx->SetCompositingMode(Gdiplus::CompositingModeSourceCopy) == Gdiplus::Ok,
                   "GDI+ source copy");
        }
        const auto pixelFormat = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        if (engine == Direct) {
            result(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf()),
                   "D2D factory");
            auto props =
                D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, pixelFormat, 96.f, 96.f);
            result(factory->CreateDCRenderTarget(&props, target.GetAddressOf()), "D2D software only");
            RECT bounds{0, 0, n, n};
            result(target->BindDC(out.dc, &bounds), "BindDC");
        }
        if (engine == Plus || engine == Copy)
            prepared.resize(size_t(n) * n * count);
        for (int idx = 0; idx < count; ++idx) {
            expect(atlas.prepare(idx), "prepare");
            atlas.draw(out, idx, idx >= frames[Walk]);
            if (engine == Direct) {
                auto props = D2D1::BitmapProperties(pixelFormat, 96.f, 96.f);
                result(target->CreateBitmap(D2D1::SizeU(n, n), out.pixels, 4 * n, &props,
                                            images[idx].GetAddressOf()),
                       "create D2D frame");
            } else if (engine != Compact) {
                auto data = prepared.data() + idx * n * n;
                memcpy(data, out.pixels, 4 * n * n);
                if (engine == Plus) {
                    gdi[idx] = std::make_unique<Gdiplus::Bitmap>(n, n, 4 * n, PixelFormat32bppPARGB,
                                                                 reinterpret_cast<BYTE*>(data));
                    expect(gdi[idx]->GetLastStatus() == Gdiplus::Ok, "GDI+ frame");
                }
            }
        }
    }
    void render(int idx) {
        switch (engine) {
        case Compact:
            expect(atlas.prepare(idx), "cached frame");
            atlas.draw(out, idx, idx >= frames[Walk]);
            break;
        case Copy:
            memcpy(out.pixels, prepared.data() + idx * n * n, 4 * n * n);
            break;
        case Plus:
            expect(gfx->DrawImage(gdi[idx].get(), Gdiplus::Rect(0, 0, n, n), 0, 0, n, n,
                                  Gdiplus::UnitPixel) == Gdiplus::Ok,
                   "GDI+ draw");
            gfx->Flush(Gdiplus::FlushIntentionSync);
            break;
        case Direct:
            target->BeginDraw();
            target->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
            target->DrawBitmap(images[idx].Get(), nullptr, 1.f,
                               D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
            result(target->EndDraw(), "end D2D");
            GdiFlush();
            break;
        }
    }
    void compare() {
        Surface reference;
        expect(reference.create(n), "reference");
        unsigned pixels = 0, alpha = 0;
        for (int frame = 0; frame < count; ++frame) {
            atlas.draw(reference, frame, frame >= frames[Walk]);
            render(frame);
            for (int i = 0; i < n * n; ++i) {
                auto diff = out.pixels[i] ^ reference.pixels[i];
                pixels += diff != 0;
                alpha += (diff >> 24) != 0;
            }
        }
        printf("frames=%d mismatchedPixels=%u mismatchedAlpha=%u\n", count, pixels, alpha);
        expect(!pixels && !alpha, "pixel identity");
    }
    void run() {
        constexpr int N = 52000;
        std::vector<double> samples(N);
        const double start = timeSec();
        init();
        const auto preparedMs = (timeSec() - start) * 1000;
        compare();
        for (int i = 0; i < 520; ++i)
            render(i % count);
        Sample before;
        double at = timeSec();
        unsigned sum = 0;
        for (int i = 0; i < N; ++i) {
            auto t = timeSec();
            render(i % count);
            samples[i] = (timeSec() - t) * 1e6;
            sum += out.pixels[(n / 2) * n + (i % (n / 2)) + n / 4];
        }
        const double wall = (timeSec() - at) * 1000;
        Sample after;
        std::sort(samples.begin(), samples.end());
        printf("engine=%d n=%d samples=%d checksum=%u prepare_ms=%.4f cpu_ms=%.4f wall_ms=%.4f "
               "ws=%zu pws=%zu private=%zu p50_us=%.4f p95_us=%.4f p99_us=%.4f max_us=%.4f\n",
               int(engine), n, N, sum, preparedMs, after.cpuMs - before.cpuMs, wall, after.mem.WorkingSetSize,
               after.mem.PrivateWorkingSetSize, after.mem.PrivateUsage, samples[N / 2 - 1],
               samples[N * 95 / 100 - 1], samples[N * 99 / 100 - 1], samples[N - 1]);
        expect(samples[N * 99 / 100 - 1] < 16666.7, "missed 16.67 ms microbenchmark gate");
    }
};
} // namespace
int main(int argc, char** argv) {
    if (argc != 3 || strlen(argv[1]) != 1 || *argv[1] < '0' || *argv[1] > '3' ||
        (strcmp(argv[2], "96") && strcmp(argv[2], "160")))
        return 2;
    const auto selected = Engine(*argv[1] - '0');
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return 3;
    ULONG_PTR token = 0;
    int status = 0;
    try {
        if (selected == Plus) {
            Gdiplus::GdiplusStartupInput gd;
            expect(Gdiplus::GdiplusStartup(&token, &gd, nullptr) == Gdiplus::Ok, "GDI+ startup");
        }
        RunBench test(selected, atoi(argv[2]));
        test.run();
    } catch (const char* problem) {
        printf("FAIL %s\n", problem);
        status = 1;
    }
    if (token)
        Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
    return status;
}
