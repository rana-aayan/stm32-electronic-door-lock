# STM32 Keypad-Controlled Electronic Door Lock

A bare-metal embedded electronic door lock built around an **STM32F103C8T6 ("Blue Pill")** microcontroller, featuring three-domain voltage isolation (3.3 V logic, 5 V relay coil, 12 V solenoid load), open-drain 3×4 matrix keypad scanning, non-blocking SysTick timing, and deterministic host-verified finite-state machine (FSM) logic.

Developed for **ELEC 334 (Microprocessors)** at Gebze Technical University.

---

## Project Roadmap

| Phase | Milestone | Scope & Deliverables | Status |
| :--- | :--- | :--- | :---: |
| **Phase 1 (HW1)** | Hardware Architecture & KiCad 10 Schematic | 3-domain isolated schematic, component calculations, FSM flowchart, and [hardware design report](docs/hardware-design-report.pdf) | **Complete** |
| **Phase 2 (HW2)** | Register-Level Embedded C Firmware & Verification | Bare-metal `RCC`/`GPIO`/`SysTick` driver, 20 ms debouncer, 3-state FSM (`firmware/ELEC334_HW2_DoorLock/`), [firmware design report](docs/firmware-design-report.pdf), [register walkthrough](docs/REGISTER_AND_FSM_WALKTHROUGH.md), and Path B `T1`–`T8` test suite | **Complete** |
| **Phase 3** | Physical Hardware Bring-Up & 3D-Printed Enclosure | Breadboard bring-up (`JQC3F-05VDC-C` 5 V relay module + 12 V solenoid), ST-Link V2 flashing, and 3D-printed PLA mini-door ([`mechanical/`](mechanical/README.md)) | **Planned / In Progress** |

---

## Hardware Architecture & Pin Assignment

- **Microcontroller:** STM32F103C8T6 (ARM Cortex-M3, 3.3 V logic, 8 MHz HSI default), programmed via ST-Link V2 over SWD.
- **Reserved Pins:** `PA13`/`PA14` (SWD) and `PA9`/`PA10` (USART1) are never modified in firmware and remain free for debugging and optional serial telemetry.
- **Three-Domain Voltage Isolation:**
  1. **3.3 V Domain:** STM32F103C8T6 logic, 3×4 matrix keypad, and status LEDs.
  2. **5 V Domain:** Relay coil driver stage (discrete MOSFET + Omron relay in Phase 1 schematic; integrated 1-channel relay module in Phase 3 breadboard).
  3. **12 V Domain:** 12 V DC solenoid cabinet lock, galvanically isolated from the MCU via the relay's Normally Open (NO) contacts.

### Pin Assignment Table

| STM32 Pin | Function | GPIO Mode | Idle State | Design Rationale |
| :--- | :--- | :--- | :--- | :--- |
| `PB12–PB15` | 3×4 Keypad Rows 1–4 | Output (Open-Drain, 2 MHz) | High-Z (`ODR=1`) | Prevents $V_{CC}$-to-GND shorts during simultaneous multi-key presses |
| `PB7–PB9` | 3×4 Keypad Cols 1–3 | Input (Internal Pull-Up) | High (`ODR=1`) | Active-low column scanning without external pull-up resistors |
| `PA5` | Green Status LED | Output (Push-Pull, 2 MHz) | Low (OFF) | Active HIGH during 5.0 s unlock window (`R1` = 330 Ω, ~3.3 mA) |
| `PA6` | Red Status LED | Output (Push-Pull, 2 MHz) | Low (OFF) | Active HIGH during 2.0 s error window (`R2` = 330 Ω, ~4.5 mA) |
| `PA7` | Relay Driver / Module `IN` | Output (Push-Pull, 2 MHz) | Low (Locked) | Preloaded LOW via `GPIOA_BRR` before enabling output; verify polarity on Phase 3 bench |
| `PA13–PA14` | SWDIO / SWCLK | Reserved (SWD) | — | Kept free for ST-Link V2 programming and live debugging |
| `PA9–PA10` | USART1 TX / RX | Reserved (UART) | — | Kept free for optional serial diagnostics |

### Phase 1 Schematic vs. Phase 3 Breadboard Build

| Aspect | Phase 1 (KiCad 10 Schematic) | Phase 3 (Breadboard Prototype) |
| :--- | :--- | :--- |
| **Relay Driver Stage** | Discrete **IRLML2502** logic-level N-channel MOSFET (`Q1`) + `100 Ω` gate resistor (`R3`) + `10 kΩ` gate pull-down (`R4`) | **1-channel 5 V relay PCB module (`JQC3F-05VDC-C`)** (integrates relay, transistor/optocoupler driver, and coil diode on-board) |
| **Relay & Coil Diode** | Omron **G5Q-1** (5 V, ~40 mA coil) + external `1N4148`/`1N4007` coil flyback diode (`D3`) | Integrated on the `JQC3F-05VDC-C` PCB module |
| **12 V Solenoid Diode (`D4`)** | External **`1N4007`** reverse-parallel flyback diode across solenoid (`L1`) | **Still required externally** across the 12 V solenoid lock (`L1`) to suppress inductive contact arcing |
| **`PA7` Trigger Polarity** | Active-HIGH (Idle LOW keeps MOSFET OFF on reset) | **Verify Active-HIGH vs. Active-LOW on the bench** before connecting 12 V power, and adjust `PA7` idle/active logic in `Src/keypad_gpio.c` if the module is Active-LOW |

<details>
<summary>View Phase 1 KiCad 10 Schematic & Bill of Materials (BOM)</summary>

![KiCad 10 Schematic](docs/images/Schematic.png)

| Ref | Component | Value / Part Number | Qty | Notes |
| :--- | :--- | :--- | :---: | :--- |
| `U1` | Microcontroller Board | STM32F103C8T6 ("Blue Pill") | 1 | 3.3 V logic, SWD programming |
| `K1` | Matrix Keypad | 3×4 Membrane / Tactile Keypad | 1 | 4 Open-Drain rows, 3 Pull-Up cols |
| `Q1` | N-Channel MOSFET | IRLML2502 | 1 | Phase 1 schematic only (replaced by relay module in Phase 3) |
| `RLY1` | Electromechanical Relay | Omron G5Q-1 (5 V Coil) | 1 | Phase 1 schematic only (replaced by `JQC3F-05VDC-C` in Phase 3) |
| `L1` | Door Lock Actuator | 12 V DC Solenoid Cabinet Lock | 1 | Connected to relay NO contacts |
| `D1`, `D2` | Status LEDs | 5 mm Green & Red LEDs | 2 | Driven by `PA5` / `PA6` |
| `D3`, `D4` | Flyback Diodes | 1N4148 / 1N4007 | 2 | `D3` coil (Phase 1); **`D4` (`1N4007`) mandatory across 12 V solenoid in all phases** |
| `R1`, `R2` | LED Resistors | 330 Ω, 1/4 W | 2 | Limits LED current to 3.3–4.5 mA |
| `R3`, `R4` | MOSFET Gate Resistors | 100 Ω / 10 kΩ, 1/4 W | 2 | Phase 1 schematic only |
| — | Programmer | ST-Link V2 | 1 | Connects to `PA13` / `PA14` (SWD) |

</details>

---

## Firmware Architecture & Finite-State Machine (Phase 2)

The firmware in [`firmware/ELEC334_HW2_DoorLock/`](firmware/ELEC334_HW2_DoorLock/) is written in register-level Embedded C (no HAL bloat) and cleanly separates hardware registers from portable application logic:

- **`Src/keypad_gpio.c`:** Direct `RCC_APB2ENR`, `CRL`/`CRH`, `IDR`, `BSRR`, and `BRR` register control for glitch-free output initialization and open-drain matrix scanning.
- **`Src/main.c`:** Cortex-M3 SysTick configured for an exact 1 ms interrupt (`SYST_RVR = 7999` at 8 MHz HSI); `SysTick_Handler()` increments `g_ms_ticks` with zero blocking delays.
- **`Src/door_lock.c`:** Portable C11 module implementing a 20 ms stability debouncer, single-event-per-press latch, 4-digit passcode buffer (`"0548"`, preserving leading zeros), and 3-state FSM (`STATE_IDLE`, `STATE_UNLOCKED`, `STATE_ERROR`).

For bit-by-bit hex register derivations and the full FSM transition table, see [`docs/REGISTER_AND_FSM_WALKTHROUGH.md`](docs/REGISTER_AND_FSM_WALKTHROUGH.md).

```mermaid
stateDiagram-v2
    [*] --> STATE_IDLE: Init (G=0, R=0, Relay=0, buf=0)

    STATE_IDLE --> STATE_IDLE: '0'-'9' (append if len<4)\n'*' (clear buffer)
    STATE_IDLE --> STATE_UNLOCKED: '#' & len==4 & match("0548")\nGreen=ON, Relay=ON
    STATE_IDLE --> STATE_ERROR: '#' & (len<4 || mismatch)\nRed=ON, Relay=OFF

    STATE_UNLOCKED --> STATE_UNLOCKED: t < 5000 ms (ignore all keys)
    STATE_UNLOCKED --> STATE_IDLE: t >= 5000 ms (outputs OFF & clear buf)

    STATE_ERROR --> STATE_ERROR: t < 2000 ms (ignore all keys)
    STATE_ERROR --> STATE_IDLE: t >= 2000 ms (outputs OFF & clear buf)
```

---

## Build & Verification

### 1. Run the Path B Host Test Suite (`T1`–`T8`)

Compile and run the deterministic 1 ms-tick test harness directly against the target `Src/door_lock.c` state machine using host GCC:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror \
    -Ifirmware/ELEC334_HW2_DoorLock/Inc \
    firmware/ELEC334_HW2_DoorLock/Src/door_lock.c \
    firmware/ELEC334_HW2_DoorLock/tests/test_harness.c \
    -o test_harness

./test_harness
```

*(On Windows PowerShell, compile to `-o test_harness.exe` and execute `.\test_harness.exe`.)*

### 2. Build for STM32F103C8T6 in STM32CubeIDE

1. Open **STM32CubeIDE** → **File → Import → General → Existing Projects into Workspace**.
2. Select `firmware/ELEC334_HW2_DoorLock/` and click **Finish**.
3. Run **Project → Build Project** (`Ctrl+B`) using the `Debug` configuration (`arm-none-eabi-gcc`).
4. Expected output: **0 errors, 0 warnings** (`text = 1924 B`, `data = 0 B`, `bss = 1600 B`, `dec = 3524 B`).

### STM32CubeIDE Build Verification

![STM32CubeIDE Build Verification](verification/stm32cubeide_build.png)

### Acceptance Test Summary (`T1`–`T8`)

Full timestamped trace log: [`verification/test_trace.txt`](verification/test_trace.txt) (also archived at [`firmware/ELEC334_HW2_DoorLock/tests/test_trace.txt`](firmware/ELEC334_HW2_DoorLock/tests/test_trace.txt)).

| Test | Scenario / Stimulus | Observed Behavior | Result |
| :---: | :--- | :--- | :---: |
| **T1** | Power-up / reset (`door_lock_init`) | `STATE_IDLE`, `G=0`, `R=0`, `RELAY=0`, `buf=0` | **PASS** |
| **T2** | Correct 4-digit code (`0548` + `#`) | `STATE_UNLOCKED` (`G=1`, `RELAY=1`) for exact `5000 ms` (`225 ms` → `5224 ms`), then OFF & cleared at `5225 ms` | **PASS** |
| **T3** | Wrong 4-digit code (`1234` + `#`) | `STATE_ERROR` (`R=1`, `RELAY=0`) for exact `2000 ms` (`225 ms` → `2224 ms`), then OFF & cleared at `2225 ms` | **PASS** |
| **T4** | Incomplete code (`05` + `#`) | Rejected with `2000 ms` `STATE_ERROR` (`R=1`, `RELAY=0`), then cleared | **PASS** |
| **T5** | Excess digits (`054899` + `#`) | 5th & 6th digits ignored (`buf` stayed `4`); first 4 digits (`0548`) unlocked | **PASS** |
| **T6** | Clear key recovery (`991` `*` `0548` `#`) | `*` cleared buffer from `3` → `0`; subsequent `0548` + `#` unlocked | **PASS** |
| **T7** | Contact bounce (`5`/`15`/`19 ms`) & `120 ms` hold | All `< 20 ms` pulses & `10 ms` release bounce rejected; `120 ms` hold emitted exactly 1 `'0'` | **PASS** |
| **T8** | Keys pressed during unlock (`5 s`) & error (`2 s`) | `9*#0` during unlock and `05*#` during error completely ignored; timers & outputs unaffected | **PASS** |

---

## Repository Structure

```text
stm32-electronic-door-lock/
├── docs/
│   ├── images/
│   │   ├── Flowchart.png
│   │   └── Schematic.png
│   ├── hardware-design-report.pdf          # Phase 1 (HW1) hardware design report
│   ├── firmware-design-report.pdf          # Phase 2 (HW2) firmware design & verification report
│   └── REGISTER_AND_FSM_WALKTHROUGH.md     # Bit-level register & FSM study guide
├── firmware/
│   └── ELEC334_HW2_DoorLock/               # STM32CubeIDE project (Phase 2 / HW2)
│       ├── Inc/                            # door_lock.h, keypad_gpio.h
│       ├── Src/                            # main.c, keypad_gpio.c, door_lock.c, syscalls.c, sysmem.c
│       ├── Startup/                        # startup_stm32f103c8tx.s
│       ├── tests/                          # test_harness.c, test_trace.txt
│       ├── .project / .cproject
│       └── STM32F103C8TX_FLASH.ld
├── hardware/
│   └── kicad/                              # Phase 1 KiCad 10 project & schematic
│       ├── stm32-electronic-door-lock.kicad_pro
│       └── stm32-electronic-door-lock.kicad_sch
├── mechanical/
│   └── README.md                           # Phase 3 3D-printed PLA mini-door roadmap
├── verification/
│   ├── stm32cubeide_build.png              # STM32CubeIDE 0-error / 0-warning build proof
│   └── test_trace.txt                      # Full Path B T1–T8 verification trace
├── .gitignore
├── LICENSE
└── README.md
```

---

## License

This project is licensed under the MIT License — see [LICENSE](LICENSE) for details.
