#### `~Cheri Cheri Lady`

| Worick B. — DXVK Cheri Lady |
| :--- |
| Custom **[DXVK-Sarek](https://github.com/pythonlover02/DXVK-Sarek)** edition built for maximum performance and visual clarity on classic GPUs and translation layers — with zero external injectors. |

## ✨ Features

| Feature | What it does |
| :--- | :--- |
| **Native SPIR-V Shaders** | Built-in **Defog**, **YCbCr Skin Protection**, **Luminance Contrast**, **Text-Safe FXAA + CAS**, **Cel-Shading**, and **Debanding**. |
| **KiraThorneUI_VK** | Lightweight in-game overlay (~15 MB VRAM) with custom themes and multi-language support. |
| **FPS Limiter** | Ultra-low-latency frame pacing (QPC + Waitable Timers) with a separate background FPS cap. |
| **Async OSD Monitor** | Tracks FPS, frametime, CPU, GPU, RAM, and VRAM on a background thread with zero render overhead. |
| **PNG Screenshots** | Captures clean frames (including active shaders) directly into `Screenshots/`. |
| **Auto Borderless** | Intercepts exclusive fullscreen switches to prevent freezes and enable instant `Alt+Tab` in older games. |
| **Disclaimer** | `A personal project, don't expect a dev master blaster (12" Version)`. |

## 📦 Release Packages

| Package | Architecture | Best For |
| :--- | :--- | :--- |
| **`...-AVX.zip`** | `x64: AVX / x86: SSE4.2` | **Modern PCs & Laptops** (Intel 2nd Gen Core+ / AMD FX+) |
| **`...-SSE4.2.zip`** | `x64 & x86: SSE4.2` | **CPUs without AVX** (Celeron/Pentium N-series, Atom, 1st Gen Core) |
| **`...-Legacy-SSE2.zip`** | `x64 & x86: SSE2` | **Android (Winlator / Box64)** and pre-2008 legacy CPUs |

## ⌨️ Controls

| Input | Action |
| :--- | :--- |
| **`HOME`** or **`INSERT`** | Toggle **KiraThorneUI_VK** menu |
| **`DELETE`** | Toggle **FPS Limiter** *(customizable)* |
| **`F9`** | Toggle **OSD Monitor** *(customizable)* |
| **`PRINT SCREEN`** | Save **PNG Screenshot** *(customizable)* |

## 🛠️ Installation

| Step | Action |
| :--- | :--- |
| **Download** | Grab the matching `.zip` from **[Releases](../../releases)** and check if your game is `x64` or `x86`. |
| **Copy DLLs** | Extract the required DLLs into the game's `.exe` folder (see table below). |
| **Launch** | Run the game normally — **`WorickBSuite.ini`** will be created automatically in the game folder. |

| Game API | Required DLLs |
| :--- | :--- |
| **DirectDraw** (`x86`) | `ddraw.dll` + `d3d9.dll` |
| **DirectX 8** (`x86`) | `d3d8.dll` + `d3d9.dll` |
| **DirectX 9** | `d3d9.dll` |
| **DirectX 10 / 11** | `d3d11.dll` + `dxgi.dll` *(+ `d3d10core.dll` if needed)* |

## ⚖️ Credits & License

| Component | Details |
| :--- | :--- |
| **Base & License** | Fork of **[DXVK-Sarek](https://github.com/pythonlover02/DXVK-Sarek)** (*pythonlover02*) and **[DXVK](https://github.com/doitsujin/dxvk)** (*Philip Rebohle*), licensed under **zlib**. |
