#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace WorickB {

struct SuiteConfig {
    int   lang               = 1;     // 0 = EN, 1 = PT-BR
    int   theme              = 0;     // 0 = CrimsonGold, 1 = CyberPurple, 2 = VelvetRose, 3 = LightClean
    bool  limiterEnabled     = true;
    float fpsLimit           = 40.0f;
    float fpsLimitBg         = 10.0f;
    unsigned int hotkeyVk    = 0x2E;  // VK_DELETE
    bool  showOsd            = true;
    bool  compactMode        = false;
    float bgAlpha            = 0.0f;
    float posX               = -1.0f;
    float posY               = 16.0f;
    unsigned int screenshotKeyVk = 0x2C; // VK_SNAPSHOT (Print Screen / SysRq)

    static std::filesystem::path GetConfigPath() {
        std::error_code ec;
        auto base = std::filesystem::current_path(ec);
        return (ec ? std::filesystem::path(".") : base) / "WorickBSuite.ini";
    }

    void Save() const {
        std::ofstream out(GetConfigPath(), std::ios::trunc);
        if (!out.is_open()) return;
        out << "# WorickBSuite Config\n"
            << "Language="        << lang << '\n'
            << "Theme="           << theme << '\n'
            << "LimiterEnabled="  << (limiterEnabled ? 1 : 0) << '\n'
            << "FpsLimit="        << fpsLimit << '\n'
            << "FpsLimitBg="      << fpsLimitBg << '\n'
            << "HotkeyVk="        << hotkeyVk << '\n'
            << "ShowOsd="         << (showOsd ? 1 : 0) << '\n'
            << "CompactMode="     << (compactMode ? 1 : 0) << '\n'
            << "BgAlpha="         << bgAlpha << '\n'
            << "PosX="            << posX << '\n'
            << "PosY="            << posY << '\n'
            << "ScreenshotKeyVk=" << screenshotKeyVk << '\n';
    }

    void Load() {
        std::ifstream in(GetConfigPath());
        if (!in.is_open()) return;
        std::string line;
        while (std::getline(in, line)) {
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string_view key(line.data(), eq);
            const std::string val = line.substr(eq + 1);
            if (val.empty()) continue;

            if (key == "Language")             lang = std::clamp(std::stoi(val), 0, 1);
            else if (key == "Theme")           theme = std::clamp(std::stoi(val), 0, 3);
            else if (key == "LimiterEnabled")  limiterEnabled = (std::stoi(val) != 0);
            else if (key == "FpsLimit")        fpsLimit = std::clamp(std::stof(val), 10.0f, 360.0f);
            else if (key == "FpsLimitBg")      fpsLimitBg = std::clamp(std::stof(val), 10.0f, 360.0f);
            else if (key == "HotkeyVk")        hotkeyVk = static_cast<unsigned int>(std::stoul(val));
            else if (key == "ShowOsd")         showOsd = (std::stoi(val) != 0);
            else if (key == "CompactMode")     compactMode = (std::stoi(val) != 0);
            else if (key == "BgAlpha")         bgAlpha = std::clamp(std::stof(val), 0.0f, 0.9f);
            else if (key == "PosX")            posX = std::stof(val);
            else if (key == "PosY")            posY = std::max(0.0f, std::stof(val));
            else if (key == "ScreenshotKeyVk") screenshotKeyVk = static_cast<unsigned int>(std::stoul(val));
        }
    }
};

} // namespace WorickB

