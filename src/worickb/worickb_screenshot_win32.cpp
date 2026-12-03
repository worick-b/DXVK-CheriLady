#include "worickb_screenshot.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace WorickB {

namespace {

template <typename T>
struct ComReleaser {
    T* ptr = nullptr;
    ~ComReleaser() noexcept { if (ptr != nullptr) ptr->Release(); }
    ComReleaser() = default;
    ComReleaser(const ComReleaser&) = delete;
    ComReleaser& operator=(const ComReleaser&) = delete;
};

bool CopyBgraToClipboard(const std::vector<uint8_t>& topDownBgra, int width, int height) noexcept {
    const size_t stride = static_cast<size_t>(width) * 4;
    const size_t imgBytes = stride * static_cast<size_t>(height);

    BITMAPINFOHEADER bih{};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = width;
    bih.biHeight = -height; // Top-down DIB (evita inverter linhas na CPU)
    bih.biPlanes = 1;
    bih.biBitCount = 32;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = static_cast<DWORD>(imgBytes);

    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + imgBytes);
    if (hMem == nullptr) return false;

    void* dst = GlobalLock(hMem);
    if (dst == nullptr) {
        GlobalFree(hMem);
        return false;
    }

    std::memcpy(dst, &bih, sizeof(BITMAPINFOHEADER));
    std::memcpy(static_cast<uint8_t*>(dst) + sizeof(BITMAPINFOHEADER), topDownBgra.data(), imgBytes);
    GlobalUnlock(hMem);

    if (!OpenClipboard(nullptr)) {
        GlobalFree(hMem);
        return false;
    }
    EmptyClipboard();
    if (SetClipboardData(CF_DIB, hMem) == nullptr) {
        CloseClipboard();
        GlobalFree(hMem);
        return false;
    }
    CloseClipboard();
    return true;
}

bool EncodePngToFile(const std::wstring& filePath, std::vector<uint8_t>& topDownBgra, int width, int height) noexcept {
    const HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool didInit = SUCCEEDED(hrCo);

    bool success = false;
    {
        ComReleaser<IWICImagingFactory> factory;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&factory.ptr)))) {
            if (didInit) CoUninitialize();
            return false;
        }

        ComReleaser<IWICStream> stream;
        if (FAILED(factory.ptr->CreateStream(&stream.ptr)) ||
            FAILED(stream.ptr->InitializeFromFilename(filePath.c_str(), GENERIC_WRITE))) {
            if (didInit) CoUninitialize();
            return false;
        }

        ComReleaser<IWICBitmapEncoder> encoder;
        if (FAILED(factory.ptr->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder.ptr)) ||
            FAILED(encoder.ptr->Initialize(stream.ptr, WICBitmapEncoderNoCache))) {
            if (didInit) CoUninitialize();
            return false;
        }

        ComReleaser<IWICBitmapFrameEncode> frame;
        ComReleaser<IPropertyBag2> props;
        if (FAILED(encoder.ptr->CreateNewFrame(&frame.ptr, &props.ptr)) ||
            FAILED(frame.ptr->Initialize(props.ptr)) ||
            FAILED(frame.ptr->SetSize(static_cast<UINT>(width), static_cast<UINT>(height)))) {
            if (didInit) CoUninitialize();
            return false;
        }

        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
        if (FAILED(frame.ptr->SetPixelFormat(&fmt))) {
            if (didInit) CoUninitialize();
            return false;
        }

        const UINT stride = static_cast<UINT>(width) * 4;
        const UINT bufSize = stride * static_cast<UINT>(height);
        if (SUCCEEDED(frame.ptr->WritePixels(static_cast<UINT>(height), stride, bufSize, topDownBgra.data())) &&
            SUCCEEDED(frame.ptr->Commit()) &&
            SUCCEEDED(encoder.ptr->Commit())) {
            success = true;
        }
    }

    if (didInit) CoUninitialize();
    return success;
}

} // namespace

bool ScreenshotSaver::SavePngFrame(const uint8_t* rawPixels, int width, int height,
                                   size_t rowPitchBytes, bool swapRedBlue,
                                   bool copyToClipboard, bool saveToDisk) {
    if (rawPixels == nullptr || width <= 0 || height <= 0) return false;

    const size_t dstStride = static_cast<size_t>(width) * 4;
    std::vector<uint8_t> bgra(dstStride * static_cast<size_t>(height));

    for (int y = 0; y < height; ++y) {
        const uint8_t* srcRow = rawPixels + static_cast<size_t>(y) * rowPitchBytes;
        uint8_t* dstRow = bgra.data() + static_cast<size_t>(y) * dstStride;

        for (int x = 0; x < width; ++x) {
            const size_t off = static_cast<size_t>(x) * 4;
            *(dstRow + off + 0) = *(srcRow + off + (swapRedBlue ? 2 : 0)); // B
            *(dstRow + off + 1) = *(srcRow + off + 1);                     // G
            *(dstRow + off + 2) = *(srcRow + off + (swapRedBlue ? 0 : 2)); // R
            *(dstRow + off + 3) = 255;                                     // A opaco
        }
    }

    bool ok = false;
    if (copyToClipboard) {
        ok |= CopyBgraToClipboard(bgra, width, height);
    }
    if (saveToDisk) {
        std::error_code ec;
        const auto dir = std::filesystem::current_path(ec) / "Screenshots";
        std::filesystem::create_directories(dir, ec);

        const auto now = std::chrono::system_clock::now().time_since_epoch();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
        const auto filePath = dir / ("WorickB_" + std::to_string(ms) + ".png");
        ok |= EncodePngToFile(filePath.wstring(), bgra, width, height);
    }
    return ok;
}

} // namespace WorickB
