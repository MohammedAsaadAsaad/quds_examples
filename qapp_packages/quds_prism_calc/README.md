# Quds Prism Calc v2.0 (`quds_prism_calc.qapp`)

A radiant **Light-Mode** multi-screen scientific & graphing calculator packaged as a self-contained `.qapp` running identically on **Quds Player (Android/Mobile)** and **Desktop (Linux/Windows/macOS)**.

## Highlights
- **Official `pub.dev` Engine (`quds_formula_parser: ^0.1.0`)**: Declared directly under `"dependencies"` in `quds_app.json` and auto-bundled by `quds app pack` into `packages/quds_formula_parser/lib/**/*.quds` — zero host or language specialization required.
- **Interactive 2D Multi-Function Graphing (`ui.canvas`)**: Plot up to **6 simultaneous `y = f(x)` functions** on the same graph with 60fps drag pan, pinch & scroll-wheel zoom, double-tap zoom, crosshair trace readout, visibility toggles, custom formula input, and live domain resampling.
- **Interactive 3D Multi-Surface Graphing (`ui.viewport3d`)**: Plot up to **4 intersecting `z = f(x, y)` surfaces** simultaneously with 60fps 360° drag orbit, pinch/scroll zoom, Painter's-algorithm depth sorting, Lambert shading, colormaps, wireframe toggle, and auto-orbit.
- **Full Scientific Calculator + Unit Converter + History + Settings**: `sin/cos/tan/asin/acos/atan`, `√`, `x²`, `xʸ`, `ln`, `log`, `eˣ`, `1/x`, `|x|`, `n!`, `%`, `π`, `e`, `DEG/RAD`, memory registers (`MC/MR/M+/M-`), 5 unit categories, and persistent storage (`quds:storage`).
