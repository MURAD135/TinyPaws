#include "rig.hpp"
#include <memory>
namespace {
CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
void setup(Graphics& pen) {
    g = &pen;
    g->SetSmoothingMode(SmoothingModeAntiAlias);
    g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g->SetPixelOffsetMode(PixelOffsetModeHalf);
}
void icon() {
    FILE* fp = nullptr;
    fopen_s(&fp, "../art/paw.ico", "wb");
    if (!fp)
        exit(4);
    unsigned short header[] = {0, 1, 7};
    fwrite(header, 6, 1, fp);
    int pos = 6 + 7 * 16, index = 6;
    for (int n : {16, 20, 24, 32, 48, 64, 256}) {
        Bitmap b(n, n, PixelFormat32bppARGB);
        {
            Graphics pen(&b);
            setup(pen);
            g->ScaleTransform(n / 160.f, n / 160.f);
            head(80, 91, -4, 1.42f, 0, 0, 0, false, .6f);
        }
        IStream* stream = nullptr;
        if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)))
            exit(5);
        if (b.Save(stream, &png) != Ok)
            exit(6);
        STATSTG st{};
        stream->Stat(&st, STATFLAG_NONAME);
        DWORD len = st.cbSize.LowPart;
        HGLOBAL h{};
        GetHGlobalFromStream(stream, &h);
        BYTE dims[] = {(BYTE)n, (BYTE)n, 0, 0, 1, 0, 32, 0};
        fseek(fp, index, SEEK_SET);
        fwrite(dims, 8, 1, fp);
        fwrite(&len, 4, 1, fp);
        fwrite(&pos, 4, 1, fp);
        fseek(fp, pos, SEEK_SET);
        fwrite(GlobalLock(h), len, 1, fp);
        GlobalUnlock(h);
        stream->Release();
        pos += len;
        index += 16;
    }
    fclose(fp);
}
void generate() {
    Bitmap sheet(columns * side, rows * side, PixelFormat32bppARGB);
    Bitmap review(8 * side, 9 * side, PixelFormat32bppARGB);
    {
        Graphics atlas(&sheet), check(&review);
        setup(atlas);
        setup(check);
        check.Clear(color(0xfff6eb));
        SolidBrush dark(color(0x24333f));
        check.FillRectangle(&dark, 0, 320, 1280, 1120);
        int i = 0;
        for (int p = 0; p < Count; p++)
            for (int j = 0; j < frames[p]; j++) {
                Bitmap cell(480, 480, PixelFormat32bppPARGB);
                {
                    Graphics pen(&cell);
                    setup(pen);
                    pen.ScaleTransform(3, 3);
                    draw(p, j);
                }
                int k = first(p) + j;
                atlas.DrawImage(&cell, k % columns * side, k / columns * side, side, side);
                if ((p == Walk && j % 4 == 0) || (p != Walk && (j == 0 || j == frames[p] / 2))) {
                    check.DrawImage(&cell, i % 8 * side, i / 8 * side, side, side);
                    ++i;
                }
            }
    }
    std::unique_ptr<Bitmap> core(sheet.Clone(0, 0, columns * side, coreRows * side, PixelFormat32bppARGB));
    if (!core || core->GetLastStatus() != Ok || core->Save(L"../art/core.png", &png) != Ok)
        exit(8);
    if (sheet.Save(L"../art/tabby.png", &png) != Ok || review.Save(L"../art/poses.png", &png) != Ok)
        exit(7);
    int clipped = 0;
    for (int i = 0; i < first(Count); ++i)
        for (int d = 0; d < side; d++) {
            for (int k = 0; k < 4; k++) {
                Color c;
                if (sheet.GetPixel(i % columns * side + (k < 2 ? k * (side - 1) : d),
                                   i / columns * side + (k < 2 ? d : (k - 2) * (side - 1)), &c) != Ok)
                    exit(9);
                if (c.GetA() > 1) {
                    printf("clipped %d edge %d\n", i, k);
                    ++clipped;
                    d = side;
                    break;
                }
            }
        }
    if (clipped)
        exit(10);
    icon();
    printf("generated %d poses in %d individual frames\n", Count, first(Count));
}
} // namespace
int main() {
    GdiplusStartupInput in;
    ULONG_PTR token{};
    if (GdiplusStartup(&token, &in, nullptr) != Ok)
        return 1;
    generate();
    GdiplusShutdown(token);
}
