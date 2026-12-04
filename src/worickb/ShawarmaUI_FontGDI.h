#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "ShawarmaUI_VK.h"

namespace ShawarmaUI {

class FontAtlasBuilderGDI {
public:
    [[nodiscard]] static std::vector<uint8_t> BuildR8(Context& ui, int& outW, int& outH) {
        outW = 512;
        outH = 512;
        std::vector<uint8_t> pixels(static_cast<size_t>(outW * outH), 0);
        std::unordered_map<uint32_t, GlyphInfo> map;

        auto dcDel = [](HDC h) noexcept { if (h) DeleteDC(h); };
        auto objDel = [](HGDIOBJ h) noexcept { if (h) DeleteObject(h); };
        std::unique_ptr<std::remove_pointer_t<HDC>, decltype(dcDel)> dc(CreateCompatibleDC(nullptr), dcDel);
        if (!dc) return pixels;

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = outW;
        bmi.bmiHeader.biHeight = -outH;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;

        void* bits = nullptr;
        std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(objDel)> bm(
            CreateDIBSection(dc.get(), &bmi, DIB_RGB_COLORS, &bits, nullptr, 0), objDel);
        if (!bm || !bits) return pixels;

        const int fontPx = -static_cast<int>(std::round(13.5f * ui.dpiScale));
        HGDIOBJ oldBm = SelectObject(dc.get(), bm.get());
        std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(objDel)> font(
            CreateFontW(fontPx, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                        DEFAULT_PITCH | FF_SWISS, L"Segoe UI"), objDel);
        HGDIOBJ oldFont = SelectObject(dc.get(), font.get());
        SetBkMode(dc.get(), TRANSPARENT);
        SetTextColor(dc.get(), RGB(255, 255, 255));

        TEXTMETRICW tm{};
        GetTextMetricsW(dc.get(), &tm);
        const int glyphH = static_cast<int>(tm.tmHeight);

        int penX = 3, penY = 3;
        for (uint32_t cp = 32; cp <= 255; ++cp) {
            ABC abc{};
            if (!GetCharABCWidthsW(dc.get(), cp, cp, &abc)) {
                SIZE sz{};
                wchar_t ch = static_cast<wchar_t>(cp);
                GetTextExtentPoint32W(dc.get(), &ch, 1, &sz);
                abc.abcA = 0;
                abc.abcB = static_cast<UINT>(sz.cx);
                abc.abcC = 0;
            }

            const int pad = 2;
            const int boxW = static_cast<int>(abc.abcB) + pad * 2;
            if (penX + boxW + 3 >= outW) {
                penX = 3;
                penY += glyphH + 4;
            }

            wchar_t ch = static_cast<wchar_t>(cp);
            TextOutW(dc.get(), penX + pad - abc.abcA, penY, &ch, 1);

            GlyphInfo g{};
            g.u0 = static_cast<float>(penX) / outW;
            g.v0 = static_cast<float>(penY) / outH;
            g.u1 = static_cast<float>(penX + boxW) / outW;
            g.v1 = static_cast<float>(penY + glyphH) / outH;
            g.w = static_cast<float>(boxW);
            g.h = static_cast<float>(glyphH);
            g.xOff = static_cast<float>(abc.abcA - pad);
            g.advance = static_cast<float>(abc.abcA + static_cast<int>(abc.abcB) + abc.abcC);
            map.insert_or_assign(cp, g);

            penX += boxW + 3;
        }

        const auto* src = static_cast<const uint32_t*>(bits);
        for (size_t i = 0; i < pixels.size(); ++i) {
            const float a = static_cast<float>(*(src + i) & 0xFF) / 255.0f;
            const float boosted = std::pow(a, 0.85f);
            pixels.at(i) = static_cast<uint8_t>(std::clamp(std::round(boosted * 255.0f), 0.0f, 255.0f));
        }

        SelectObject(dc.get(), oldFont);
        SelectObject(dc.get(), oldBm);
        ui.SetGlyphMap(std::move(map));
        return pixels;
    }
};

} // namespace ShawarmaUI
