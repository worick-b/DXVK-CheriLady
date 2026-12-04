## `~Cheri Cheri Lady`

**Worick B. — DXVK_Cheri-Lady** is a custom, ultra-lightweight edition of **[DXVK-Sarek](https://github.com/pythonlover02/DXVK-Sarek)** `(Vulkan 1.1/1.2 translation of DX3-11)` featuring native graphical post-processing, a built-in **ShawarmaUI_VK** overlay, a high-precision FPS limiter, an asynchronous OSD performance monitor, native PNG screenshots, and automatic **Borderless Fullscreen** conversion.

Designed to extract maximum performance and visual clarity on older/classic GPUs and translation layers without relying on external injectors such as ReShade or RivaTuner.

---

## Key Features

* **Native Post-Processing Shaders (SPIR-V):**
  * **Defog & Color Restoration:** Removes washed-out gray haze while preserving pure whites.
  * **Multi-Ethnic Skin Tone Protection (YCbCr):** Keeps skin tones natural without oversaturation.
  * **Luminance-Based Contrast Curve:** Enhances image depth without crushing shadow details.
  * **FXAA with Text Protection + Contrast Adaptive Sharpening (CAS):** Smooths 3D aliasing without blurring HUD elements or fonts.
  * **Cel-Shading & Debanding:** Adds subtle outlines and eliminates color banding artifacts.
* **ShawarmaUI_VK:** A lightweight graphical interface written entirely in C++17 using native Vulkan rendering (SDF shapes and native font atlases), consuming minimal VRAM (~15 MB) with custom themes (**Crimson Gold**, **Cyber Purple**, **Velvet Rose**, **Light Clean**) and multi-language support (**PT-BR / EN**).
* **Integrated FPS Limiter:** Ultra-low-latency frame pacing powered by QPC + Waitable Timers, including a separate FPS cap when the game window is in the background.
* **Asynchronous OSD Monitor:** Tracks FPS, frametime, CPU, GPU, RAM, and VRAM usage on a dedicated background thread with zero rendering overhead.
* **Native PNG Screenshot:** Captures clean frames directly from the Vulkan swapchain (including post-processing effects) and saves them to the `Screenshots/` folder with a customizable hotkey.
* **Automatic Borderless Fullscreen:** Intercepts Win32 exclusive fullscreen mode switches, preventing *"Not Responding"* freezes and enabling instant `Alt+Tab` in classic titles.

---

## Which Release Should I Download?

Choose the package from the **[Releases](../../releases)** page that matches your hardware or environment:

| Release Package | Target Architecture | Recommended For |
| :--- | :--- | :--- |
| **`...-AVX.zip`** | `x64` (AVX) + `x86` (SSE4.2) | **Modern PCs & Laptops** (Up from Intel Core 2nd Gen / AMD Opteron & FX) |
| **`...-SSE4.2.zip`** | `x64` (SSE4.2) + `x86` (SSE4.2) | **Intel Laptops without AVX** (Celeron / Pentium N-series, Atom, 1st Gen Core) |
| **`...-Legacy-SSE2.zip`** | `x64` (SSE2) + `x86` (SSE2) | **Android (Winlator / Box64)** and legacy pre-2008 CPUs |

---

## Default Shortcuts

| Key | Action |
| :--- | :--- |
| **`HOME`** or **`INSERT`** | Open / Close the **ShawarmaUI_VK** menu |
| **`DELETE`** | Toggle the **FPS Limiter** On / Off *(customizable)* |
| **`F9`** | Show / Hide the on-screen **OSD Monitor** |
| **`PRINT SCREEN`** | Capture a **PNG Screenshot** to `Screenshots/` *(customizable)* |

---

## How to Install in a Game

1. Download the appropriate `.zip` package from the **[Releases](../../releases)** section.
2. Check whether the game executable is **64-bit (`x64`)** or **32-bit (`x86`)**.
3. Extract the required DLL files into the **same folder as the game's `.exe` file**:
   * **DirectDraw games (`x86` only):** `ddraw.dll` **+** `d3d9.dll`
   * **DirectX 8 games (`x86` only):** `d3d8.dll` **+** `d3d9.dll`
   * **DirectX 9 games:** `d3d9.dll`
   * **DirectX 10 / 11 games:** `d3d11.dll` **+** `dxgi.dll` *(and `d3d10core.dll` if needed)*
4. Launch the game normally. A single unified configuration file (**`WorickBSuite.ini`**) will be generated automatically inside the game directory.

---

## Credits and License

This project is a modified fork based on **[DXVK-Sarek](https://github.com/pythonlover02/DXVK-Sarek)** (by *pythonlover02*) and **[DXVK](https://github.com/doitsujin/dxvk)** (by *Philip Rebohle*), distributed under the terms of the **zlib license**.
