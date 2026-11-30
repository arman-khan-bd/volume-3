# Volume 3 — Mouse Wheel Volume Control for Windows (Ultra-Light C++20)

[![Website](https://img.shields.io/badge/Website-Live%20Preview%20%26%20Download-38BDF8?style=flat-square&logo=githubpages&logoColor=white)](https://arman-khan-bd.github.io/volume-3/)
[![Release](https://img.shields.io/github/v/release/arman-khan-bd/volume-3?color=10B981&style=flat-square)](https://github.com/arman-khan-bd/volume-3/releases/latest)
[![CI](https://github.com/arman-khan-bd/volume-3/actions/workflows/ci.yml/badge.svg)](https://github.com/arman-khan-bd/volume-3/actions/workflows/ci.yml)
[![Build & Release C++ EXE](https://github.com/arman-khan-bd/volume-3/actions/workflows/release.yml/badge.svg)](https://github.com/arman-khan-bd/volume-3/actions/workflows/release.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-818CF8.svg?style=flat-square)](LICENSE)

**Control Windows 10 & Windows 11 volume effortlessly by scrolling your mouse wheel over the taskbar or any screen edge.**

**Volume 3** is a free, open-source, ultra-lightweight **native C++20 Win32** volume utility (`~2–4 MB RAM`, zero Electron/WebView2 bloat, tiny native `.exe`) inspired by Volume². Hover over the **Windows Taskbar**, **Top**, **Left**, or **Right** screen edge and spin your mouse wheel to change **Master Speakers**, **Microphone**, **Specific App**, or **App Under Cursor** sound with **24 customizable GDI+ On-Screen Display (OSD) popups**, while clicks pass cleanly through.

🌐 **Official Website, Live Interactive OSD Preview & Downloads**: **https://arman-khan-bd.github.io/volume-3/**

---

## Direct Windows Download (v0.3.1)

| Package | Best For | Link |
| :--- | :--- | :--- |
| **Windows Installer (`.exe`)** | One-click user install (`%LOCALAPPDATA%`, no UAC prompt) | [Download `Volume.3_0.3.1_x64-setup.exe`](https://github.com/arman-khan-bd/volume-3/releases/download/v0.3.1/Volume.3_0.3.1_x64-setup.exe) |
| **Portable Executable (`.exe`)** | Run anywhere with zero installation | [Download `Volume-3-portable-x64.exe`](https://github.com/arman-khan-bd/volume-3/releases/download/v0.3.1/Volume-3-portable-x64.exe) |
| **Portable ZIP Archive** | Bundled portable binary + docs | [Download `Volume.3_0.3.1_x64_portable.zip`](https://github.com/arman-khan-bd/volume-3/releases/download/v0.3.1/Volume.3_0.3.1_x64_portable.zip) |
| **All Releases & Checksums** | Previous versions & `SHA256SUMS.txt` | [View GitHub Releases](https://github.com/arman-khan-bd/volume-3/releases) |

---

## Why Choose Volume 3?

- **Ultra-Light Native C++20 Win32 Engine**: Runs in **~2–4 MB RAM** with zero Chromium / WebView2 processes — ideal for gaming, streaming, and low-end PCs.
- **24 Built-in Anti-Aliased GDI+ OSD Popup Themes**: Includes `Web3 Cyber Orb`, `Aurora Mesh Glass`, `Spectrum Equalizer`, `Dynamic Island Pill`, `Cyberpunk Terminal`, `Dot Matrix Mono`, `Plasma Wave HUD`, `Cyber Radar Dial`, `Synthwave Sunset`, `Floating Mini Arc`, `Holo Prism Bar`, `Matrix Rain HUD`, `Frosted Light Glass`, `Stealth Carbon Blade`, `8-Bit Pixel Meter`, `Volume2 Classic Bar`, `Volume2 Vertical Tower`, `Windows 11 Flyout`, `Windows 10 Metro`, and more.
- **Single-Page Scrollable OSD Gallery**: Preview all **24 OSD themes** live on one scrollable page with interactive volume slider, mute switch, and accent swatches.
- **Web3 Dark Native UI with Left-Side Navigation**: Sleek obsidian dark interface with `Quick Setup`, `Scroll Areas`, `Volume Popup`, `OSD Gallery`, `Audio Mixer`, and `Advanced`.
- **Flexible Screen-Edge Scroll Areas**: Snap to **Bottom Taskbar**, **Top**, **Left**, or **Right** screen edge, adjust exact **Width** & **Height (px)**, and toggle click-through **Area Highlight** overlays (`Ctrl+Alt+V`).
- **WASAPI Per-App & Hardware Audio Mixer**: Control **Master Output**, **Microphone Input**, **Specific App**, or **App Under Cursor** with middle-click mute and scroll direction invert.
- **Safety Limits & Gaming Protection**:
  - **Fullscreen Guard**: Automatically pauses scrolling/OSD during fullscreen games and videos.
  - **Night Quiet Mode**: Caps maximum volume between configurable quiet hours (e.g. `22:00`–`07:00`).
  - **Soft-Start Jump Cap & Fast Scroll Acceleration**: Prevents sudden volume spikes while allowing rapid sweeps.
  - **Heartbeat Watchdog & Emergency Panic Stop (`Ctrl+Alt+Shift+Esc`)**: Instantly disengages mouse hooks if needed.

---

## Global Hotkeys

| Shortcut | Action |
| :--- | :--- |
| **`Ctrl + Alt + V`** | Toggle click-through Scroll Area Highlight on screen |
| **`Ctrl + Alt + Shift + Esc`** | Emergency Stop / Resume low-level mouse hooks |
| **Middle Click in Scroll Area** | Mute / Unmute assigned audio target (when enabled) |

---

## Build From Source (Windows C++20)

### MinGW-w64 (`g++` + `mingw32-make`)
```powershell
mingw32-make -C cpp clean test all
```
Produces `cpp/build/test_core.exe` and standalone `cpp/build/volume-3.exe`.

### CMake + MSVC / Ninja
```powershell
cmake -B cpp/build -S cpp -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build cpp/build
ctest --test-dir cpp/build --output-on-failure --verbose
```

---

## Configuration

Settings persist cleanly in `%APPDATA%\Volume 3\volume3.ini` (zero heavy database or JSON runtime needed). Autostart uses `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` with `--minimized` so Volume 3 boots silently to the system tray.

---

## Contributing & License

Pull requests are welcome! Ensure `mingw32-make -C cpp clean test all` or `ctest --test-dir cpp/build` passes cleanly with zero warnings before submitting a PR. Licensed under the [MIT License](LICENSE).
