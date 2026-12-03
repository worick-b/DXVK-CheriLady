#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ShawarmaUI {

struct Color {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;

    constexpr Color() noexcept = default;
    constexpr Color(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255) noexcept
        : r(red), g(green), b(blue), a(alpha) {}

    [[nodiscard]] static uint8_t SrgbToLinearByte(uint8_t c) noexcept {
        const float s = static_cast<float>(c) / 255.0f;
        const float lin = (s <= 0.04045f)
            ? (s / 12.92f)
            : std::pow((s + 0.055f) / 1.055f, 2.4f);
        return static_cast<uint8_t>(std::clamp(std::round(lin * 255.0f), 0.0f, 255.0f));
    }

    [[nodiscard]] constexpr uint32_t PackABGR() const noexcept {
        return (static_cast<uint32_t>(a) << 24) |
               (static_cast<uint32_t>(b) << 16) |
               (static_cast<uint32_t>(g) << 8)  |
               static_cast<uint32_t>(r);
    }

    [[nodiscard]] uint32_t PackLinearABGR() const noexcept {
        return (static_cast<uint32_t>(a) << 24) |
               (static_cast<uint32_t>(SrgbToLinearByte(b)) << 16) |
               (static_cast<uint32_t>(SrgbToLinearByte(g)) << 8)  |
               static_cast<uint32_t>(SrgbToLinearByte(r));
    }

    [[nodiscard]] static Color Lerp(Color a, Color b, float t) noexcept {
        t = std::clamp(t, 0.0f, 1.0f);
        return Color(
            static_cast<uint8_t>(std::round(a.r + (b.r - a.r) * t)),
            static_cast<uint8_t>(std::round(a.g + (b.g - a.g) * t)),
            static_cast<uint8_t>(std::round(a.b + (b.b - a.b) * t)),
            static_cast<uint8_t>(std::round(a.a + (b.a - a.a) * t))
        );
    }
};

struct alignas(16) UIInstance {
    float    posX      = 0.0f;
    float    posY      = 0.0f;
    float    sizeW     = 0.0f;
    float    sizeH     = 0.0f;
    float    uvMinX    = 0.0f;
    float    uvMinY    = 0.0f;
    float    uvMaxX    = 0.0f;
    float    uvMaxY    = 0.0f;
    uint32_t colTop    = 0xFFFFFFFF;
    uint32_t colBot    = 0xFFFFFFFF;
    uint32_t colBorder = 0x00000000;
    float    radius    = 0.0f;
    uint32_t mode      = 0;
    float    borderW   = 1.0f;
    float    pad0      = 0.0f;
    float    pad1      = 0.0f;
};
static_assert(sizeof(UIInstance) == 64, "UIInstance deve ter 64 bytes");

enum class Theme : uint8_t {
    TealGold = 0,
    NeonRed,
    CyberPurple,
    RoseGold,
    LightClean,
    Count
};

struct Style {
    Color panelBg       = Color(16, 22, 32, 225);
    Color popupBg       = Color(16, 22, 32, 245);
    Color tooltipBg     = Color(14, 19, 28, 245);
    Color border        = Color(248, 212, 108, 165);
    Color borderFocus   = Color(24, 218, 156, 255);
    Color text          = Color(246, 243, 244, 255);
    Color textDim       = Color(168, 156, 160, 255);
    Color frameBg       = Color(20, 28, 40, 185);
    Color frameHover    = Color(26, 38, 52, 225);
    Color checkMark     = Color(24, 218, 156, 255);
    Color sliderGrab    = Color(18, 152, 118, 255);
    Color button        = Color(18, 198, 148, 235);
    Color buttonGradEnd = Color(10, 122, 142, 245);
    Color buttonHover   = Color(22, 162, 128, 255);
    Color buttonActive  = Color(12, 145, 128, 255);
    Color toggleActive  = Color(16, 184, 144, 240);
    Color toggleHover   = Color(22, 162, 128, 255);
    Color accent        = Color(248, 212, 108, 255);

    int windowPadding   = 16;
    int framePaddingX   = 10;
    int itemSpacingX    = 10;
    int itemSpacingY    = 8;
    int rounding        = 8;
};

struct GlyphInfo {
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
    float w = 0.0f, h = 0.0f;
    float xOff = 0.0f, yOff = 0.0f;
    float advance = 0.0f;
};

class Context {
public:
    Style style;
    Theme currentTheme = Theme::TealGold;
    float dpiScale = 1.0f;
    bool  isSrgbSwapchain = false;

    struct [[nodiscard]] PanelScope {
        Context& ctx;
        bool active = true;
        PanelScope(Context& c, std::string_view title, Color col, int customW) : ctx(c) {
            ctx.BeginPanel(title, col, customW);
        }
        ~PanelScope() { if (active) ctx.EndPanel(); }
        PanelScope(const PanelScope&) = delete;
        PanelScope& operator=(const PanelScope&) = delete;
        explicit operator bool() const noexcept { return active; }
    };

    [[nodiscard]] PanelScope Panel(std::string_view titleUtf8 = "", Color titleColor = Color(0, 0, 0, 0), int customWidth = -1) {
        return PanelScope(*this, titleUtf8, titleColor, customWidth);
    }

    Context() {
        instances.reserve(512);
        interactiveRects.reserve(64);
        panelStack.reserve(4);
        overlayDraws.reserve(16);
    }

    void ApplyTheme(Theme theme) noexcept {
        currentTheme = theme;
        style = Style{};
        if (theme == Theme::NeonRed) {
            style.panelBg       = Color(24, 16, 22, 225);
            style.popupBg       = Color(24, 20, 28, 245);
            style.border        = Color(230, 25, 65, 140);
            style.borderFocus   = Color(255, 50, 90, 255);
            style.frameBg       = Color(36, 18, 24, 185);
            style.frameHover    = Color(62, 20, 34, 225);
            style.sliderGrab    = Color(255, 40, 85, 255);
            style.button        = Color(225, 32, 68, 235);
            style.buttonGradEnd = Color(165, 16, 42, 245);
            style.buttonHover   = Color(245, 45, 82, 250);
            style.buttonActive  = Color(185, 20, 50, 255);
            style.toggleActive  = Color(225, 32, 68, 240);
            style.toggleHover   = Color(250, 48, 88, 255);
            style.accent        = Color(255, 105, 130, 255);
        } else if (theme == Theme::CyberPurple) {
            style.panelBg       = Color(24, 27, 36, 225);
            style.border        = Color(140, 110, 190, 120);
            style.borderFocus   = Color(186, 104, 200, 255);
            style.sliderGrab    = Color(186, 104, 200, 255);
            style.button        = Color(142, 44, 205, 235);
            style.buttonGradEnd = Color(92, 22, 148, 245);
            style.toggleActive  = Color(123, 31, 162, 240);
            style.accent        = Color(206, 147, 216, 255);
        } else if (theme == Theme::RoseGold) {
            style.panelBg       = Color(30, 22, 26, 230);
            style.border        = Color(232, 168, 152, 165);
            style.borderFocus   = Color(244, 184, 168, 255);
            style.sliderGrab    = Color(224, 148, 136, 255);
            style.button        = Color(208, 132, 122, 235);
            style.buttonGradEnd = Color(168, 98, 96, 245);
            style.toggleActive  = Color(216, 138, 128, 240);
            style.accent        = Color(246, 192, 176, 255);
        } else if (theme == Theme::LightClean) {
            style.panelBg       = Color(236, 241, 248, 242);
            style.popupBg       = Color(242, 246, 252, 250);
            style.border        = Color(130, 150, 178, 200);
            style.borderFocus   = Color(24, 96, 205, 255);
            style.text          = Color(18, 24, 36, 255);
            style.textDim       = Color(72, 84, 102, 255);
            style.frameBg       = Color(196, 208, 226, 225);
            style.frameHover    = Color(178, 194, 218, 240);
            style.sliderGrab    = Color(64, 142, 245, 255);
            style.button        = Color(135, 182, 246, 245);
            style.buttonGradEnd = Color(105, 160, 238, 250);
            style.buttonHover   = Color(155, 196, 250, 255);
            style.toggleActive  = Color(82, 154, 248, 245);
            style.accent        = Color(20, 82, 186, 255);
        }
    }

    void CycleTheme() noexcept {
        int next = (static_cast<int>(currentTheme) + 1) % static_cast<int>(Theme::Count);
        ApplyTheme(static_cast<Theme>(next));
    }

    void BeginHUDFrame(int width, int height) {
        clientW = width;
        clientH = height;
        instances.clear();
        interactiveRects.clear();
        overlayDraws.clear();
        panelStack.clear();
        pendingTooltipText.clear();

        const auto now = std::chrono::steady_clock::now();
        if (!hasLastFrameTime) {
            deltaTime = 0.016f;
            hasLastFrameTime = true;
        } else {
            const float elapsed = std::chrono::duration<float>(now - lastFrameTime).count();
            deltaTime = std::clamp(elapsed, 0.001f, 0.06f);
        }
        lastFrameTime = now;
        widgetCounter = 0;

        int pad = S(style.windowPadding);
        regionLeft = pad;
        regionRight = clientW - pad;
        cursorX = regionLeft;
        cursorY = pad;
    }

    [[nodiscard]] const std::vector<UIInstance>& EndHUDFrame() {
        while (!panelStack.empty()) EndPanel();
        for (auto& fn : overlayDraws) fn();
        overlayDraws.clear();

        if (!pendingTooltipText.empty()) {
            DrawTooltipInternal(pendingTooltipPos.x, pendingTooltipPos.y, pendingTooltipText);
            pendingTooltipText.clear();
        }

        mouseClicked = false;
        rightMouseClicked = false;
        keyPressed.fill(false);
        return instances;
    }

    bool HandleExternalMessage(UINT msg, WPARAM wParam, LPARAM lParam) noexcept {
        switch (msg) {
            case WM_MOUSEMOVE:
                mousePos = {
                    static_cast<LONG>(static_cast<int16_t>(LOWORD(lParam))),
                    static_cast<LONG>(static_cast<int16_t>(HIWORD(lParam)))
                };
                return IsAnyItemHovered() || activeDragId != 0 || openComboId != 0;
            case WM_LBUTTONDOWN:
                mouseDown = true;
                mouseClicked = true;
                return IsAnyItemHovered() || activeDragId != 0 || openComboId != 0;
            case WM_LBUTTONUP: {
                bool wasDragging = (activeDragId != 0);
                mouseDown = false;
                activeDragId = 0;
                return IsAnyItemHovered() || wasDragging || openComboId != 0;
            }
            case WM_RBUTTONDOWN:
                rightMouseClicked = true;
                return IsAnyItemHovered();
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
                if (wParam < keyDown.size()) {
                    if (!keyDown.at(wParam)) keyPressed.at(wParam) = true;
                    keyDown.at(wParam) = true;
                }
                if (openComboId != 0 && wParam == VK_ESCAPE) {
                    openComboId = 0;
                    return true;
                }
                return false;
            case WM_KEYUP:
            case WM_SYSKEYUP:
                if (wParam < keyDown.size()) keyDown.at(wParam) = false;
                return false;
            case WM_KILLFOCUS:
                mouseDown = false;
                activeDragId = 0;
                openComboId = 0;
                keyDown.fill(false);
                keyPressed.fill(false);
                return false;
            default:
                return false;
        }
    }

    [[nodiscard]] bool IsAnyItemHovered() const noexcept {
        for (const auto& r : interactiveRects) {
            if (mousePos.x >= r.left && mousePos.x <= r.right && mousePos.y >= r.top && mousePos.y <= r.bottom)
                return true;
        }
        return false;
    }

    [[nodiscard]] bool IsKeyPressed(unsigned int vkCode) const noexcept {
        return (vkCode < keyPressed.size()) ? keyPressed.at(vkCode) : false;
    }

    [[nodiscard]] bool IsKeyDown(unsigned int vkCode) const noexcept {
        return (vkCode < keyDown.size()) ? keyDown.at(vkCode) : false;
    }

    [[nodiscard]] int GetAvailWidth() const noexcept { return std::max(0, regionRight - cursorX); }
    [[nodiscard]] int GetClientWidth() const noexcept { return clientW; }
    [[nodiscard]] int GetClientHeight() const noexcept { return clientH; }

    void DrawSoftwareCursor() {
        if (mousePos.x < 0 || mousePos.y < 0) return;
        int x = mousePos.x, y = mousePos.y;
        EmitRect(x, y, 12, 12, 6, style.borderFocus, style.accent, Color(10, 14, 20, 255));
        EmitRect(x + 3, y + 3, 6, 6, 3, Color(255, 255, 255, 255), Color(255, 255, 255, 255), Color(0, 0, 0, 0));
    }

    Context& SetCursorPos(int x, int y) noexcept { cursorX = x; cursorY = y; return *this; }
    Context& SameLine(int offsetX = 0) noexcept {
        cursorX = (offsetX > 0) ? (regionLeft + S(offsetX)) : (lastItemRight + S(style.itemSpacingX));
        cursorY = lastItemTop;
        return *this;
    }
    Context& Spacing(int pixels = -1) noexcept { cursorY += (pixels < 0) ? S(style.itemSpacingY) : S(pixels); return *this; }
    Context& Tooltip(std::string_view textUtf8) {
        if (!textUtf8.empty() && IsMouseInRect(lastItemLeft, lastItemTop, lastItemRight - lastItemLeft, lastItemBottom - lastItemTop)) {
            pendingTooltipText = std::string(textUtf8);
            pendingTooltipPos = { mousePos.x + S(12), mousePos.y - S(26) };
        }
        return *this;
    }

    Context& Separator() {
        int y = cursorY + S(3), l = regionLeft, r = regionRight;
        Color c = style.border;
        QueueOrDraw([=, this]() { EmitRect(l, y, r - l, 1, 0, c, c, Color(0, 0, 0, 0)); });
        cursorY += S(10);
        return *this;
    }

    void BeginPanel(std::string_view titleUtf8 = "", Color titleColor = Color(0, 0, 0, 0), int customWidth = -1) {
        PanelState ps{};
        ps.startY = cursorY; ps.left = cursorX;
        ps.right = (customWidth > 0) ? (cursorX + S(customWidth)) : regionRight;
        ps.savedRegionLeft = regionLeft; ps.savedRegionRight = regionRight;
        ps.title = std::string(StripIdSuffix(titleUtf8));
        ps.titleColor = (titleColor.a > 0) ? titleColor : style.accent;
        panelStack.push_back(std::move(ps));

        int pad = S(12);
        regionLeft = panelStack.back().left + pad;
        regionRight = panelStack.back().right - pad;
        cursorX = regionLeft;
        cursorY += pad;
        if (!panelStack.back().title.empty()) cursorY += S(24);
    }

    void EndPanel() {
        if (panelStack.empty()) return;
        PanelState ps = std::move(panelStack.back());
        panelStack.pop_back();

        int pad = S(12);
        int panelBottom = cursorY + pad - S(style.itemSpacingY);
        int w = ps.right - ps.left, h = panelBottom - ps.startY, rad = S(style.rounding);
        Color bg = style.panelBg, bdr = style.border;

        auto drawSelf = [this, ps = std::move(ps), pad, w, h, rad, bg, bdr]() mutable {
            EmitRect(ps.left, ps.startY, w, h, rad, bg, bg, bdr);
            if (!ps.title.empty()) {
                EmitText(ps.left + pad, ps.startY + S(8), ps.title, ps.titleColor);
                EmitRect(ps.left + pad, ps.startY + S(28), std::max(0, w - pad * 2), 1, 0, bdr, bdr, Color(0, 0, 0, 0));
            }
            for (auto& fn : ps.deferredDraws) fn();
        };

        if (!panelStack.empty()) panelStack.back().deferredDraws.emplace_back(std::move(drawSelf));
        else drawSelf();

        regionLeft = ps.savedRegionLeft; regionRight = ps.savedRegionRight;
        cursorX = regionLeft; cursorY = panelBottom + S(style.itemSpacingY);
    }

    Context& Text(std::string_view textUtf8) { return TextColored(style.text, textUtf8); }

    Context& TextColored(Color color, std::string_view textUtf8) {
        std::string disp(StripIdSuffix(textUtf8));
        int h = S(20), w = std::min(CalcTextWidth(disp) + S(4), GetAvailWidth()), x = cursorX, y = cursorY;
        QueueOrDraw([this, x, y, disp = std::move(disp), color]() { EmitText(x, y + S(2), disp, color); });
        AdvanceCursor(w, h);
        return *this;
    }

    bool ToggleSwitch(std::string_view labelUtf8, bool& value) {
        int id = ++widgetCounter;
        std::string disp(StripIdSuffix(labelUtf8));
        int swW = S(38), swH = S(20), h = S(24);
        int totalW = std::min(swW + (disp.empty() ? 0 : (CalcTextWidth(disp) + S(12))), GetAvailWidth());
        int x = cursorX, y = cursorY;

        bool hovered = RegisterInteractive(x, y, totalW, h);
        bool clicked = hovered && mouseClicked;
        if (clicked) value = !value;

        float hoverT = Animate(id * 2, hovered ? 1.0f : 0.0f, 15.0f);
        float switchT = Animate(id * 2 + 1, value ? 1.0f : 0.0f, 18.0f);
        Color trackCol = Color::Lerp(Color::Lerp(style.frameBg, style.frameHover, hoverT),
                                     Color::Lerp(style.toggleActive, style.toggleHover, hoverT), switchT);
        Color knobCol = Color::Lerp(style.textDim, style.text, switchT);
        Color txtCol = style.text;

        QueueOrDraw([this, x, y, h, swW, swH, switchT, trackCol, knobCol, txtCol, disp = std::move(disp)]() {
            int swY = y + (h - swH) / 2;
            EmitRect(x, swY, swW, swH, swH / 2, trackCol, trackCol, trackCol);
            int pad = S(3), knobSz = swH - pad * 2;
            int knobX = x + pad + static_cast<int>(std::round((swW - knobSz - pad * 2) * switchT));
            EmitRect(knobX, swY + pad, knobSz, knobSz, knobSz / 2, knobCol, knobCol, knobCol);
            if (!disp.empty()) EmitText(x + swW + S(8), y + S(4), disp, txtCol);
        });

        AdvanceCursor(totalW, h);
        return clicked;
    }

    bool Button(std::string_view labelUtf8, int customW = 0, int customH = 0) {
        int id = ++widgetCounter;
        std::string disp(StripIdSuffix(labelUtf8));
        int availW = GetAvailWidth();
        int w = (customW == -1) ? availW : ((customW > 0) ? std::min(S(customW), availW) : std::min(CalcTextWidth(disp) + S(style.framePaddingX * 2), availW));
        int h = (customH > 0) ? S(customH) : S(28);
        int x = cursorX, y = cursorY;

        bool hovered = RegisterInteractive(x, y, w, h);
        bool pressed = hovered && mouseDown;
        bool clicked = hovered && mouseClicked;

        float hoverT = Animate(id * 2, (hovered || pressed) ? 1.0f : 0.0f, 15.0f);
        Color topCol = Color::Lerp(style.button, style.buttonHover, hoverT);
        Color botCol = Color::Lerp(style.buttonGradEnd, style.buttonHover, hoverT);
        Color txtCol = style.text;

        QueueOrDraw([this, x, y, w, h, topCol, botCol, txtCol, disp = std::move(disp)]() {
            EmitRect(x, y, w, h, S(style.rounding), topCol, botCol, Color(255, 255, 255, 55));
            int tx = x + std::max(0, (w - CalcTextWidth(disp)) / 2);
            EmitText(tx, y + (h - S(16)) / 2, disp, txtCol);
        });

        AdvanceCursor(w, h);
        return clicked;
    }

    bool TabBar(int& currentTab, const std::vector<std::string>& labels, int customHeight = 30) {
        if (labels.empty()) return false;
        int count = static_cast<int>(labels.size());
        int totalW = GetAvailWidth(), h = S(customHeight), x = cursorX, y = cursorY, spacing = S(4);
        int tabW = std::max(S(30), (totalW - spacing * (count - 1)) / count);
        bool changed = false;

        for (int i = 0; i < count; ++i) {
            int id = ++widgetCounter;
            std::string disp(StripIdSuffix(labels.at(static_cast<size_t>(i))));
            int tx = x + i * (tabW + spacing);
            int curW = (i == count - 1) ? std::max(tabW, (x + totalW) - tx) : tabW;
            bool isSelected = (currentTab == i);

            bool hovered = RegisterInteractive(tx, y, curW, h);
            if (hovered && mouseClicked && currentTab != i) { currentTab = i; changed = true; }

            float hoverT = Animate(id * 2, hovered ? 1.0f : 0.0f, 16.0f);
            float activeT = Animate(id * 2 + 1, isSelected ? 1.0f : 0.0f, 18.0f);
            Color topCol = Color::Lerp(Color::Lerp(style.frameBg, style.frameHover, hoverT),
                                       Color::Lerp(style.toggleActive, style.toggleHover, hoverT), activeT);
            Color botCol = isSelected ? style.buttonGradEnd : topCol;
            Color bdrCol = isSelected ? style.borderFocus : style.border;
            Color txtCol = isSelected ? style.text : Color::Lerp(style.textDim, style.text, hoverT);

            QueueOrDraw([this, tx, y, curW, h, topCol, botCol, bdrCol, txtCol, disp = std::move(disp)]() {
                EmitRect(tx, y, curW, h, S(style.rounding), topCol, botCol, bdrCol);
                int textX = tx + std::max(0, (curW - CalcTextWidth(disp)) / 2);
                EmitText(textX, y + (h - S(16)) / 2, disp, txtCol);
            });
        }

        AdvanceCursor(totalW, h);
        return changed;
    }

    bool SliderFloat(float& value, float minVal, float maxVal, int customWidth = -1, int customHeight = 24, std::string_view overlayUtf8 = "") {
        int id = ++widgetCounter;
        int availW = GetAvailWidth();
        int w = (customWidth < 0) ? availW : std::min(S(customWidth), availW);
        int h = S(customHeight), x = cursorX, y = cursorY;

        bool hovered = RegisterInteractive(x, y, w, h);
        if (hovered && mouseClicked) activeDragId = id;
        if (!mouseDown && activeDragId == id) activeDragId = 0;

        bool dragging = (activeDragId == id), changed = false;
        if (dragging && w > 0 && maxVal > minVal) {
            float t = std::clamp(static_cast<float>(mousePos.x - x) / static_cast<float>(w), 0.0f, 1.0f);
            float newVal = minVal + t * (maxVal - minVal);
            if (std::abs(newVal - value) > 0.0001f) { value = newVal; changed = true; }
        }

        float norm = (maxVal > minVal) ? std::clamp((value - minVal) / (maxVal - minVal), 0.0f, 1.0f) : 0.0f;
        float hoverT = Animate(id * 2, (hovered || dragging) ? 1.0f : 0.0f, 16.0f);
        Color trackCol = Color::Lerp(style.frameBg, style.frameHover, hoverT);
        Color fillCol = style.sliderGrab, knobCol = Color::Lerp(fillCol, style.text, 0.55f);
        std::string overlayCopy(overlayUtf8);

        QueueOrDraw([this, x, y, w, h, norm, trackCol, fillCol, knobCol, overlayCopy = std::move(overlayCopy)]() {
            int trackH = std::max(S(14), h), trackY = y + (h - trackH) / 2, radius = trackH / 2;
            EmitRect(x, trackY, w, trackH, radius, trackCol, trackCol, style.border);
            int pad = S(3), grabSz = std::max(S(8), trackH - pad * 2);
            int grabX = std::clamp(x + static_cast<int>(std::round(w * norm)) - grabSz / 2, x + pad, x + std::max(pad, w - grabSz - pad));
            int fillW = (norm <= 0.001f) ? 0 : std::min(w, (grabX - x) + grabSz + pad);
            if (fillW > 0) EmitRect(x, trackY, fillW, trackH, radius, fillCol, fillCol, fillCol);
            EmitRect(grabX, trackY + (trackH - grabSz) / 2, grabSz, grabSz, grabSz / 2, knobCol, knobCol, fillCol);
            if (!overlayCopy.empty()) {
                int tx = x + std::max(0, (w - CalcTextWidth(overlayCopy)) / 2);
                EmitText(tx, y + (h - S(16)) / 2, overlayCopy, style.text);
            }
        });

        AdvanceCursor(w, h);
        return changed;
    }

    bool Combo(std::string_view idStr, int& currentIndex, const std::vector<std::string>& items, int customWidth = -1) {
        int id = static_cast<int>(std::hash<std::string_view>{}(idStr) & 0x7FFFFFFF);
        int availW = GetAvailWidth();
        int w = (customWidth < 0) ? availW : std::min(S(customWidth), availW);
        int h = S(28), x = cursorX, y = cursorY;

        bool isOpen = (openComboId == id);
        bool hovered = RegisterInteractive(x, y, w, h, isOpen);
        if (hovered && mouseClicked) { openComboId = isOpen ? 0 : id; isOpen = (openComboId == id); mouseClicked = false; }

        float hoverT = Animate(id * 2, (hovered || isOpen) ? 1.0f : 0.0f, 16.0f);
        Color bgCol = Color::Lerp(style.frameBg, style.frameHover, hoverT);
        Color bdrCol = isOpen ? style.borderFocus : style.border;
        std::string preview = (!items.empty() && currentIndex >= 0 && currentIndex < static_cast<int>(items.size()))
                              ? std::string(StripIdSuffix(items.at(static_cast<size_t>(currentIndex)))) : "Select";

        QueueOrDraw([this, x, y, w, h, bgCol, bdrCol, preview = std::move(preview)]() {
            EmitRect(x, y, w, h, S(style.rounding), bgCol, bgCol, bdrCol);
            EmitText(x + S(10), y + (h - S(16)) / 2, preview, style.text);
        });

        bool changed = false;
        if (isOpen && !items.empty()) {
            int itemH = S(26), dropH = static_cast<int>(items.size()) * itemH + S(6), dropY = y + h + S(3);
            interactiveRects.push_back({ x, dropY, x + w, dropY + dropH });
            int hovOpt = -1;
            for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                int optY = dropY + S(3) + i * itemH;
                if (IsMouseInRect(x + S(3), optY, w - S(6), itemH)) {
                    hovOpt = i;
                    if (mouseClicked) { if (currentIndex != i) { currentIndex = i; changed = true; } openComboId = 0; mouseClicked = false; }
                }
            }
            if (mouseClicked && !IsMouseInRect(x, dropY, w, dropH) && !hovered) openComboId = 0;

            std::vector<std::string> itemsCopy = items;
            int selIdx = currentIndex;
            overlayDraws.push_back([this, x, dropY, w, dropH, itemH, hovOpt, selIdx, itemsCopy = std::move(itemsCopy)]() {
                EmitRect(x, dropY, w, dropH, S(style.rounding), style.popupBg, style.popupBg, style.borderFocus);
                for (int i = 0; i < static_cast<int>(itemsCopy.size()); ++i) {
                    int optY = dropY + S(3) + i * itemH;
                    if (i == hovOpt) EmitRect(x + S(3), optY, w - S(6), itemH, S(4), style.buttonHover, style.buttonHover, Color(0, 0, 0, 0));
                    else if (i == selIdx) EmitRect(x + S(3), optY, w - S(6), itemH, S(4), style.frameHover, style.frameHover, Color(0, 0, 0, 0));
                    EmitText(x + S(10), optY + (itemH - S(16)) / 2, StripIdSuffix(itemsCopy.at(static_cast<size_t>(i))), style.text);
                }
            });
        }
        AdvanceCursor(w, h);
        return changed;
    }

    [[nodiscard]] std::vector<uint8_t> BuildFontAtlasR8(int& outW, int& outH) {
        outW = 512; outH = 512;
        std::vector<uint8_t> pixels(static_cast<size_t>(outW * outH), 0);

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

        HGDIOBJ oldBm = SelectObject(dc.get(), bm.get());
        std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(objDel)> font(
            CreateFontW(S(16), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                        DEFAULT_PITCH | FF_SWISS, L"Segoe UI"), objDel);
        HGDIOBJ oldFont = SelectObject(dc.get(), font.get());
        SetBkColor(dc.get(), RGB(0, 0, 0));
        SetTextColor(dc.get(), RGB(255, 255, 255));

        int penX = 2, penY = 2, rowH = 0;
        for (uint32_t cp = 32; cp <= 255; ++cp) {
            wchar_t ch = static_cast<wchar_t>(cp);
            SIZE sz{};
            GetTextExtentPoint32W(dc.get(), &ch, 1, &sz);
            if (penX + sz.cx + 2 >= outW) { penX = 2; penY += rowH + 2; rowH = 0; }
            TextOutW(dc.get(), penX, penY, &ch, 1);
            GlyphInfo g{};
            g.u0 = static_cast<float>(penX) / outW; g.v0 = static_cast<float>(penY) / outH;
            g.u1 = static_cast<float>(penX + sz.cx) / outW; g.v1 = static_cast<float>(penY + sz.cy) / outH;
            g.w = static_cast<float>(sz.cx); g.h = static_cast<float>(sz.cy); g.advance = g.w;
            glyphs.insert_or_assign(cp, g);
            penX += sz.cx + 2; rowH = std::max(rowH, static_cast<int>(sz.cy));
        }

        const auto* src = static_cast<const uint32_t*>(bits);
        for (size_t i = 0; i < pixels.size(); ++i) {
            pixels.at(i) = static_cast<uint8_t>(*(src + i) & 0xFF);
        }

        SelectObject(dc.get(), oldFont);
        SelectObject(dc.get(), oldBm);
        return pixels;
    }

private:
    std::vector<UIInstance> instances;
    std::vector<RECT> interactiveRects;
    std::unordered_map<uint32_t, GlyphInfo> glyphs;
    std::unordered_map<int, float> animValues;

    struct PanelState {
        int startY = 0, left = 0, right = 0, savedRegionLeft = 0, savedRegionRight = 0;
        std::string title; Color titleColor;
        std::vector<std::function<void()>> deferredDraws;
    };
    std::vector<PanelState> panelStack;
    std::vector<std::function<void()>> overlayDraws;

    int clientW = 0, clientH = 0, cursorX = 0, cursorY = 0, regionLeft = 0, regionRight = 0;
    int lastItemTop = 0, lastItemBottom = 0, lastItemLeft = 0, lastItemRight = 0;
    int widgetCounter = 0, activeDragId = 0, openComboId = 0;
    std::chrono::steady_clock::time_point lastFrameTime{};
    bool hasLastFrameTime = false;
    float deltaTime = 0.016f;
    POINT mousePos = { -1, -1 };
    bool mouseDown = false, mouseClicked = false, rightMouseClicked = false;
    std::array<bool, 256> keyDown{}; std::array<bool, 256> keyPressed{};
    std::string pendingTooltipText; POINT pendingTooltipPos = { 0, 0 };

    [[nodiscard]] uint32_t PackColor(Color c) const noexcept {
        return isSrgbSwapchain ? c.PackLinearABGR() : c.PackABGR();
    }
    [[nodiscard]] int S(int v) const noexcept { return static_cast<int>(std::round(v * dpiScale)); }
    [[nodiscard]] static constexpr std::string_view StripIdSuffix(std::string_view label) noexcept {
        size_t pos = label.find("##");
        return (pos == std::string_view::npos) ? label : label.substr(0, pos);
    }
    [[nodiscard]] bool IsMouseInRect(int x, int y, int w, int h) const noexcept {
        return (mousePos.x >= x && mousePos.x <= x + w && mousePos.y >= y && mousePos.y <= y + h);
    }
    bool RegisterInteractive(int x, int y, int w, int h, bool allowWhenComboOpen = false) {
        if (openComboId != 0 && !allowWhenComboOpen) return false;
        interactiveRects.push_back({ x, y, x + w, y + h });
        return IsMouseInRect(x, y, w, h);
    }
    float Animate(int id, float target, float speed) {
        auto it = animValues.find(id);
        float cur = (it != animValues.end()) ? it->second : 0.0f;
        float diff = target - cur;
        cur = (std::abs(diff) < 0.005f) ? target : (cur + diff * std::min(1.0f, deltaTime * speed));
        animValues.insert_or_assign(id, cur);
        return cur;
    }
    void AdvanceCursor(int itemW, int itemH) noexcept {
        lastItemLeft = cursorX; lastItemTop = cursorY; lastItemRight = cursorX + itemW; lastItemBottom = cursorY + itemH;
        cursorX = regionLeft; cursorY += itemH + S(style.itemSpacingY);
    }
    template<typename Fn> void QueueOrDraw(Fn&& fn) {
        if (!panelStack.empty()) panelStack.back().deferredDraws.emplace_back(std::forward<Fn>(fn));
        else fn();
    }
    void EmitRect(int x, int y, int w, int h, int radius, Color topCol, Color botCol, Color borderCol) {
        if (w <= 0 || h <= 0) return;
        UIInstance inst{ static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h),
                         0.0f, 0.0f, 0.0f, 0.0f, PackColor(topCol), PackColor(botCol), PackColor(borderCol),
                         static_cast<float>(radius), 0, 1.0f, 0.0f, 0.0f };
        instances.push_back(inst);
    }
    int CalcTextWidth(std::string_view utf8) const {
        float w = 0.0f;
        for (size_t i = 0; i < utf8.size(); ++i) {
            uint32_t cp = static_cast<unsigned char>(utf8.at(i));
            if ((cp & 0xE0) == 0xC0 && i + 1 < utf8.size()) cp = ((cp & 0x1F) << 6) | (static_cast<unsigned char>(utf8.at(++i)) & 0x3F);
            auto it = glyphs.find(cp);
            if (it != glyphs.end()) w += it->second.advance;
        }
        return static_cast<int>(std::ceil(w));
    }
    void EmitText(int x, int y, std::string_view utf8, Color col) {
        float penX = static_cast<float>(x);
        uint32_t packed = PackColor(col);
        bool isLightText = (static_cast<int>(col.r) + col.g + col.b) > 380;
        uint32_t shadow = PackColor(Color(8, 10, 14, static_cast<uint8_t>(col.a * 0.85f)));
        for (size_t i = 0; i < utf8.size(); ++i) {
            uint32_t cp = static_cast<unsigned char>(utf8.at(i));
            if ((cp & 0xE0) == 0xC0 && i + 1 < utf8.size()) cp = ((cp & 0x1F) << 6) | (static_cast<unsigned char>(utf8.at(++i)) & 0x3F);
            auto it = glyphs.find(cp);
            if (it == glyphs.end()) continue;
            const GlyphInfo& g = it->second;
            if (g.w > 0.0f && g.h > 0.0f) {
                if (isLightText) {
                    UIInstance sh{ penX + 1.0f, static_cast<float>(y) + 1.0f, g.w, g.h, g.u0, g.v0, g.u1, g.v1, shadow, shadow, 0, 0.0f, 1, 0.0f, 0.0f, 0.0f };
                    instances.push_back(sh);
                }
                UIInstance inst{ penX, static_cast<float>(y), g.w, g.h, g.u0, g.v0, g.u1, g.v1, packed, packed, 0, 0.0f, 1, 0.0f, 0.0f, 0.0f };
                instances.push_back(inst);
            }
            penX += g.advance;
        }
    }
    void DrawTooltipInternal(int x, int y, std::string_view textUtf8) {
        int padX = S(8), textW = CalcTextWidth(textUtf8), boxW = textW + padX * 2, boxH = S(22);
        x = std::clamp(x, S(4), std::max(S(4), clientW - boxW - S(4)));
        if (y < S(4)) y = mousePos.y + S(18);
        EmitRect(x, y, boxW, boxH, S(4), style.tooltipBg, style.tooltipBg, style.border);
        EmitText(x + padX, y + S(3), textUtf8, style.text);
    }
};

} // namespace ShawarmaUI
