# Quds Prism Calc (`quds_prism_calc.qapp`)

A radiant **Light-Mode** multi-screen scientific calculator packaged as a signed, ultra-compact `.qapp` running identically on **Quds Player (Android/Mobile)** and **Desktop (Linux/Windows/macOS)**.

## Highlights
- **Radiant Light Theme**: Clean alabaster/white surfaces (`theme: "light"`, `bg: "#F4F7FC"`), sapphire primary accents (`#2563EB`), emerald scientific functions, and crisp dark typography.
- **Full Scientific Engine (`quds:math`)**: Recursive-descent parser supporting `+ - × ÷ ^ ( )`, `sin/cos/tan/asin/acos/atan`, `√`, `x²`, `xʸ`, `ln`, `log`, `eˣ`, `1/x`, `|x|`, `n!`, `%`, `π`, `e`, `DEG/RAD`, and Memory (`MC/MR/M+/M-`).
- **4 Responsive Screens + Smooth Transitions (`ui.transition`)**:
  1. **Calculator** (Mobile toggleable scientific keypad / Desktop side-by-side keypad + live tape)
  2. **Unit Converter** (Length, Mass, Temperature, Data, Speed)
  3. **History Tape** (Tap to recall)
  4. **Settings** (Arabic RTL ↔ English LTR, DEG/RAD, Precision `2/4/6/8`, and live Flutter & developer-defined Custom screen transitions)
- **Persistent Storage (`quds:storage`)**: Language, angle unit, precision, memory register, transition style, and calculation history persist automatically in `<workDir>/storage.json`.
