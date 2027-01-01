// Generate only project-owned package imagery and AppKit sprite strips. No desktop capture.
#include "../art/rig.hpp"
#include "actions.hpp"
#include <string>
#include <array>
#include <filesystem>
#include <fstream>
bool rasterCompanions(int id, int n, int band, DWORD* pixels);
bool rasterToy(int id, int n, DWORD* pixels);
namespace {
using std::filesystem::path;
const path apple = L"../macos/Resources";
const path assets = L"../store/Assets";
const CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
void ensure(bool ok, const char* tag) {
    if (!ok) {
        printf("FAIL export %s\n", tag);
        std::exit(2);
    }
}
void output(Bitmap& b, const path& name) {
    ensure(b.Save(name.c_str(), &png) == Ok, "save");
    Bitmap verify(name.c_str());
    ensure(verify.GetLastStatus() == Ok && verify.GetWidth() == b.GetWidth() &&
               verify.GetHeight() == b.GetHeight(),
           "decode");
}
void brand(const path& dest, int size, bool mac) {
    const int scale = size < 300 ? 4 : 2;
    int high = size * scale;
    Bitmap work(high, high, PixelFormat32bppARGB);
    {
        Graphics pen(&work);
        g = &pen;
        g->SetSmoothingMode(SmoothingModeAntiAlias);
        g->SetPixelOffsetMode(PixelOffsetModeHalf);
        g->ScaleTransform(high / 160.f, high / 160.f);
        if (mac) {
            GraphicsPath outline;
            outline.AddArc(10, 10, 66, 66, 180, 90);
            outline.AddArc(84, 10, 66, 66, 270, 90);
            outline.AddArc(84, 84, 66, 66, 0, 90);
            outline.AddArc(10, 84, 66, 66, 90, 90);
            outline.CloseFigure();
            LinearGradientBrush bg(Point(35, 10), Point(50, 151), color(0xfff6de), color(0xffca8d));
            g->FillPath(&bg, &outline);
            head(80, 94, -4, 1.08f, 0, 0, .4f, false, .42f);
        } else
            head(80, 93, -4, 1.35f, 0, 0, .4f, false, .42f);
        g = nullptr;
    }
    Bitmap finalIcon(size, size, PixelFormat32bppARGB);
    {
        Graphics draw(&finalIcon);
        draw.SetPixelOffsetMode(PixelOffsetModeHalf);
        draw.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        ensure(draw.DrawImage(&work, 0, 0, size, size) == Ok, "logo raster");
    }
    output(finalIcon, dest);
}
void sprites() {
    int count = 0;
    for (int k = 0; k < SpeciesCount; k++) {
        const int n = (k == Ginger) ? 128 : k == Midnight ? 112 : 96;
        std::vector<DWORD> bytes(n * n * columns);
        for (int row = 0; row < rows; row++) {
            ensure(rasterCompanions(k, n, row, bytes.data()), "pet strip");
            Bitmap b(n * columns, n, n * columns * 4, PixelFormat32bppPARGB,
                     reinterpret_cast<BYTE*>(bytes.data()));
            output(b, apple / ("p" + std::to_string(k) + "-" + std::to_string(row) + ".png"));
            for (int col = 0; col < columns && row * columns + col < first(Count); col++) {
                int solid = 0;
                for (int y = 0; y < n; y++)
                    for (int x = 0; x < n; x++) {
                        auto alpha = bytes[(y * columns + col) * n + x] >> 24;
                        solid += alpha > 240;
                        if (x == 0 || x == n - 1 || y == 0 || y == n - 1)
                            ensure(alpha < 49, "pet boundary");
                    }
                ensure(solid > n * n / 10, "pet contents");
                ++count;
            }
        }
    }
    for (int i = 0; i < 5; i++) {
        constexpr int n = 72;
        std::vector<DWORD> pixels(n * n * 12);
        ensure(rasterToy(ToyBall + i, n, pixels.data()), "toy strip");
        Bitmap b(n * 12, n, n * 12 * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(pixels.data()));
        output(b, apple / ("toy" + std::to_string(i) + ".png"));
    }
    ensure(count == SpeciesCount * first(Count), "frame total");
    printf("PASS %d companion frames, %d strips, 60 toy frames\n", count, rows * SpeciesCount);
}
} // namespace
int main() {
    std::filesystem::create_directories(apple);
    std::filesystem::create_directories(assets);
    std::filesystem::create_directories(L"../store/Listing");
    std::filesystem::create_directories(L"../macos/Icon.iconset");
    GdiplusStartupInput init;
    ULONG_PTR token{};
    ensure(GdiplusStartup(&token, &init, nullptr) == Ok, "graphics");
    for (auto [label, units] : {std::pair{"StoreLogo", 50}, std::pair{"Square44x44Logo", 44},
                                std::pair{"Square150x150Logo", 150}}) {
        for (int scale : {100, 125, 150, 200, 400}) {
            auto file = std::string(label) + ".scale-" + std::to_string(scale) + ".png";
            brand(assets / file, MulDiv(units, scale, 100), false);
        }
    }
    brand(L"../store/Listing/AppTile.png", 300, false);
    brand(apple / L"Menu.png", 64, false);
    for (int units : {16, 32, 128, 256, 512}) {
        std::string base = "icon_" + std::to_string(units) + "x" + std::to_string(units);
        brand(path(L"../macos/Icon.iconset") / (base + ".png"), units, true);
        brand(path(L"../macos/Icon.iconset") / (base + "@2x.png"), units * 2, true);
    }
    puts("PASS Store, menu and iconset generated and decoded");
    sprites();
    GdiplusShutdown(token);
}
