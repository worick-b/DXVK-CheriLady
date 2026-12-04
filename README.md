# WorickB DXVK_Cheri-Lady for Windows
~Cheri Cheri Lady

A custom, ultra-lightweight edition of **DXVK-Sarek** (Vulkan 1.1/1.2) featuring native graphical post-processing, a custom **ShawarmaUI_VK** interface, a high-precision FPS limiter, an OSD performance monitor, and automatic conversion to **Borderless Fullscreen**.

Designed to extract maximum performance and visual quality on classic graphics cards (such as the **AMD Radeon RX 560D / Polaris** series) and quad-core processors, without relying on external injectors like ReShade or RivaTuner.

---

## Key Features

* **Native Post-Processing Shaders (SPIR-V):**
* **Defog & Color Restoration:** Removes gray haze while preserving pure whites. 
* **Multi-ethnic Skin Tone Protection (YCbCr):** Maintains natural skin tones without oversaturation. 
* **Luminance-based Contrast Curve:** Enhances depth without losing detail in shadows. 
* **FXAA with Text Protection + Contrast Adaptive Sharpening (CAS):** Smooths 3D aliasing without blurring HUD text/fonts. 
* **Cel-Shading & Debanding:** Adds subtle outlines and eliminates color banding (gradient artifacts).
* **ShawarmaUI_VK:** A graphical interface written entirely in C++17 using Vulkan (utilizing SDF and native font atlases). It features minimal VRAM usage (~15 MB) and supports custom themes and multiple languages ​​(PT-BR / EN).
* **Integrated FPS Limiter:** Precise control via QPC + Waitable Timer, with separate profiles for background windows.
* **Asynchronous OSD Monitor:** Tracks FPS, frametime, CPU, GPU, RAM, and VRAM usage on a dedicated thread (with zero impact on rendering performance). * **Automatic Borderless Fullscreen:** Prevents exclusive video mode switching in Win32, eliminating "Not Responding" freezes and allowing for instant Alt+Tab in older games.

---

## Default Shortcuts

| Key | Action |
| :--- | :--- |
| **`HOME`** or **`INSERT`** | Open / Close the **ShawarmaUI_VK** menu |
| **`DELETE`** | Enable / Disable the **FPS Limiter** |
| **`F9`** | Show / Hide the on-screen **OSD Monitor** |

---

## How to Install in a Game

1. Download the **`WorickB-DXVK_Cheri-Lady`** package from the **Releases** section.
2. Determine whether the game executable is **64-bit (`x64`)** or **32-bit (`x86`)**.
3. Copy the corresponding DLL files into the **same folder as the game's `.exe` file**:
* **DirectX 9 games:** `d3d9.dll`
* **DirectX 10 / 11 games:** `d3d11.dll`, `dxgi.dll` (and `d3d10core.dll` if necessary)
4. Launch the game as usual. Settings are automatically saved to the `WorickBLimiter.cfg` and `WorickBSuite.cfg` files within the game folder.

---

## Credits and License

This project is a modified version based on **[DXVK-Sarek](https://github.com/pythonlover02/DXVK-Sarek)** (by *pythonlover02*) and **[DXVK](https://github.com/doitsujin/dxvk)** (by *Philip Rebohle*), distributed under the terms of the **zlib license** (see the [`LICENSE`](LICENSE) file).
