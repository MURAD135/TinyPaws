// Offline size/time experiment using MSVC and Windows SDK only.
#include <windows.h>
#include <compressapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <vector>
#include <array>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <algorithm>
using Microsoft::WRL::ComPtr;
using Byte = unsigned char;
using Buffer = std::vector<Byte>;
using namespace std::chrono;
static double now() {
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}
#define NEED(t)                                                                                              \
    do {                                                                                                     \
        if (!(t)) {                                                                                          \
            printf("FAIL codec line %d\n", __LINE__);                                                        \
            exit(1);                                                                                         \
        }                                                                                                    \
    } while (0)
int main() {
    NEED(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
    ComPtr<IWICImagingFactory> f;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> rgba;
    NEED(SUCCEEDED(
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))));
    NEED(SUCCEEDED(f->CreateDecoderFromFilename(L"../art/tabby.png", nullptr, GENERIC_READ,
                                                WICDecodeMetadataCacheOnDemand, &decoder)));
    NEED(SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(f->CreateFormatConverter(&rgba)));
    NEED(SUCCEEDED(rgba->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                    nullptr, 0, WICBitmapPaletteTypeCustom)));
    UINT w{}, h{};
    NEED(SUCCEEDED(frame->GetSize(&w, &h)) && w == 1600 && h % 160 == 0 && h >= 3840 && h <= 6400);
    Buffer pixels(w * h * 4);
    auto t = now();
    NEED(SUCCEEDED(rgba->CopyPixels(nullptr, w * 4, UINT(pixels.size()), pixels.data())));
    printf("WIC/PBGRA full decode %.3f ms, %zu bytes\n", now() - t, pixels.size());
    auto n = w * 160 * 4;
    Buffer out(n * 2), back(n);
    for (DWORD algorithm :
         {COMPRESS_ALGORITHM_XPRESS_HUFF, COMPRESS_ALGORITHM_LZMS, COMPRESS_ALGORITHM_MSZIP}) {
        COMPRESSOR_HANDLE writer{};
        DECOMPRESSOR_HANDLE reader{};
        NEED(CreateCompressor(algorithm, nullptr, &writer) &&
             CreateDecompressor(algorithm, nullptr, &reader));
        size_t total = 0;
        double decode = 0;
        for (size_t i = 0; i < pixels.size(); i += n) {
            size_t count = 0, expanded = 0;
            NEED(Compress(writer, pixels.data() + i, n, out.data(), out.size(), &count));
            total += count;
            auto start = now();
            NEED(Decompress(reader, out.data(), count, back.data(), back.size(), &expanded));
            decode += now() - start;
            NEED(expanded == n && !memcmp(pixels.data() + i, back.data(), expanded));
        }
        printf("cabinet algorithm=%lu, total bytes=%zu, decode %.3f ms. Round-trip exact\n", algorithm, total,
               decode);
        CloseDecompressor(reader);
        CloseCompressor(writer);
    }
    // Compare PNG row predictors on premultiplied channels using the system WIC encoder.
    for (auto filter :
         {WICPngFilterNone, WICPngFilterSub, WICPngFilterUp, WICPngFilterPaeth, WICPngFilterAdaptive}) {
        ComPtr<IStream> stream;
        ComPtr<IWICBitmapEncoder> enc;
        ComPtr<IWICBitmapFrameEncode> fr;
        ComPtr<IPropertyBag2> prop;
        NEED(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)));
        NEED(SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
             SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)));
        NEED(SUCCEEDED(enc->CreateNewFrame(&fr, &prop)));
        PROPBAG2 key{};
        key.pstrName = const_cast<wchar_t*>(L"FilterOption");
        VARIANT val{};
        val.vt = VT_UI1;
        val.bVal = static_cast<BYTE>(filter);
        NEED(SUCCEEDED(prop->Write(1, &key, &val)));
        NEED(SUCCEEDED(fr->Initialize(prop.Get())) && SUCCEEDED(fr->SetSize(w, h)));
        auto format = GUID_WICPixelFormat32bppBGRA;
        NEED(SUCCEEDED(fr->SetPixelFormat(&format)) && IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA));
        NEED(SUCCEEDED(fr->WritePixels(h, w * 4, UINT(pixels.size()), pixels.data())) &&
             SUCCEEDED(fr->Commit()) && SUCCEEDED(enc->Commit()));
        STATSTG st{};
        NEED(SUCCEEDED(stream->Stat(&st, STATFLAG_NONAME)));
        printf("PNG predictor=%u PBGRA stored directly size=%llu\n", static_cast<unsigned>(filter),
               st.cbSize.QuadPart);
    }
    return 0;
}
