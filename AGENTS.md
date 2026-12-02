# AGENTS.md — STM32 Keypad-Controlled Electronic Door Lock

## Project Overview & Repo Map
- **Course / Goal:** ELEC 334 (Microprocessors) — STM32F103C8T6 ("Blue Pill") electronic door lock with 3-domain voltage isolation (3.3V logic, 5V relay coil, 12V DC solenoid).
- **Tools:** KiCad 10 (schematics/ECAD), STM32CubeIDE (C / HAL or LL firmware), ST-Link V2 (SWD), Windows PowerShell.
- **Directory Structure:**
  - `hardware/kicad/` — KiCad 10 project and schematic files
  - `firmware/` — STM32CubeIDE project (Phase 2)
  - `docs/` — Hardware design report PDF (`hardware-design-report.pdf`) and `docs/images/` (exported schematics, flowcharts, demo media)

## Hardware Pinout & Safety Rules (Do Not Violate)
- **Reserved Pins:** Keep `PA13`/`PA14` (SWD) and `PA9`/`PA10` (USART1) completely free.
- **Keypad Matrix (3×4):**
  - `PB12–PB15`: Rows 1–4 — **Output, Open-Drain**, Idle High-Z/High (prevents shorts on simultaneous key presses). Never configure rows as Push-Pull.
  - `PB7–PB9`: Cols 1–3 — **Input, Pull-Up**, Idle High (active-low scanning).
- **Outputs:**
  - `PA5`: Green Status LED — Output, Push-Pull, Idle Low.
  - `PA6`: Red Status LED — Output, Push-Pull, Idle Low.
  - `PA7`: Relay Control — Output, Push-Pull.
    - **Phase 1 (KiCad 10 Schematic):** Discrete `IRLML2502` MOSFET gate (`Idle Low` keeps the Omron G5Q-1 coil OFF and solenoid locked on reset/power-up).
    - **Phase 2 (HW2 Breadboard):** Drives the `IN` pin of the **1-channel 5V relay PCB module (`JQC3F-05VDC-C`)** (external `1N4007` flyback diode still required across the 12V solenoid). **Verify whether the module trigger is Active-HIGH or Active-LOW on the bench before driving `PA7`**, and configure `PA7`'s idle/reset level and unlock logic accordingly so the solenoid stays safely locked on power-up/reset.
- **Cross-Checking:** Whenever modifying firmware pin configs or `.ioc` files, cross-check against the KiCad 10 `.kicad_sch` file (for Phase 1 pins) and the Phase 2 `JQC3F-05VDC-C` relay module trigger polarity, and flag any pin or polarity mismatch immediately.

## Functional State Machine (Phase 2 Firmware Spec)
1. **Init:** Green LED OFF, Red LED OFF, Relay OFF (locked), clear 4-digit buffer → `Idle`.
2. **Debounce:** On keypress, wait 20 ms software debounce, then read key.
3. **`*` Key:** Clear input buffer → `Idle`.
4. **`#` Key:** Validate buffer:
   - **Length == 4 AND matches passcode:** Green LED ON + Relay ON → wait 5s (ignore all inputs) → turn OFF → clear buffer → `Idle`.
   - **Mismatch OR length < 4:** Red LED ON → wait 2s (ignore all inputs) → turn OFF → clear buffer → `Idle`.
5. **Digits `0–9`:** Append if length < 4; otherwise ignore → `Idle`.

## Autonomous Workflow & Environment
- **Act directly:** Edit files directly, run builds/tests, fix errors on your own, and give a concise summary of changes—never give code snippets to copy-paste manually.
- **Environment:** Windows PowerShell. Use PowerShell-safe quoting; avoid complex `gh api graphql` strings and prefer standard `gh repo`, `gh issue`, and `gh pr` commands.
- **Privacy:** Never commit files containing student IDs in filenames, reports, or metadata.

## Git & GitHub Rules
- Never force-push or push directly to `main` once Phase 2 feature branches begin.
- Always stop and show `git status` and a brief summary before committing, pushing, or changing repository visibility.
