# Quds Studio — Cross-Platform Native GUI Example

A native desktop GUI application written in **Quds** that compiles directly to **Linux (X11)**, **Windows (Win32 GDI)**, and **macOS (Cocoa)** with **zero third-party GUI SDK**.

## Architecture

- `src/canvas.quds` — 100% pure-Quds 2D software renderer, bitmap font engine, and immediate-mode UI widgets (buttons, swatches, rounded cards, gradients).
- `src/main.quds` — Interactive "Quds Studio" application (counter controls, brush sizes, 8-color palette, freehand drawing canvas, BMP snapshot export).
- `native/quds_gui.h` & `native/quds_gui.c` — Tiny (~300-line) OS window & framebuffer bridge using only standard OS APIs (`user32`+`gdi32` on Windows, `Xlib` on Linux, `Cocoa` on macOS, plus headless offscreen BMP fallback).

## Building & Running

### 1. Linux (X11)

```bash
cd examples/gui_app
../../build/quds build --runtime-dir ../../runtime
./quds_studio
```

> In a headless environment (no `$DISPLAY`), set `QUDS_GUI_HEADLESS=1` (or just run `./quds_studio`): it renders a full frame and saves `quds_studio_preview.bmp`.

### 2. Windows (Native Win32 — Zero External SDK!)

Emit portable C11 once with Quds, then compile with **MSVC**, **Clang**, or **MinGW-w64**:

```bash
# Step 1: Generate portable C11 from Quds (can be done on Linux, macOS, or Windows)
../../build/quds emit-c src/main.quds -o quds_studio.gen.c
```

Then compile into a native `.exe`:

- **With MinGW-w64 (cross-compile from Linux OR native on Windows):**
  ```bash
  x86_64-w64-mingw32-gcc -std=c11 -O3 -I../../runtime -Inative \
      quds_studio.gen.c ../../runtime/quds_rt.c native/quds_gui.c \
      -lgdi32 -luser32 -mwindows -o quds_studio.exe
  ```

- **With MSVC (`cl.exe` on Windows):**
  ```cmd
  cl /std:c11 /O2 /I..\..\runtime /Inative quds_studio.gen.c ..\..\runtime\quds_rt.c native\quds_gui.c user32.lib gdi32.lib /Fe:quds_studio.exe
  ```

### 3. macOS (Cocoa)

```bash
../../build/quds emit-c src/main.quds -o quds_studio.gen.c
clang -std=c11 -O3 -I../../runtime -Inative \
    quds_studio.gen.c ../../runtime/quds_rt.c native/quds_gui.c \
    -framework Cocoa -o quds_studio
```
