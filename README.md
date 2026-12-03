# STM32 Keypad-Controlled Electronic Door Lock

An embedded electronic door lock built around an **STM32F103C8T6 ("Blue Pill")** microcontroller, featuring three-domain voltage isolation (3.3V logic, 5V relay coil, 12V solenoid load), open-drain 3×4 matrix keypad scanning, and hardware-safe power-up defaults.

Developed for **ELEC 334 (Microprocessors)** at Gebze Technical University.

## Project Status

- [x] **Phase 1 (Hardware Design):** System architecture, KiCad 10 schematic, component calculations, state machine flowchart, and [hardware design report](docs/hardware-design-report.pdf).
- [ ] **Phase 2 (Firmware & Prototype):** STM32CubeIDE firmware, breadboard prototype, and miniature physical door demonstration.

---

## Hardware Architecture

- **Microcontroller:** STM32F103C8T6 (3.3V logic), programmed via ST-Link V2 over SWD.
- **Reserved Debug/Comms Pins:** `PA13`/`PA14` (SWD) and `PA9`/`PA10` (USART1) are kept completely free for debugging and optional serial diagnostics.
- **Three-Domain Voltage Isolation:**
  1. **3.3V Domain:** STM32 logic, 3×4 keypad matrix, and status LEDs.
  2. **5V Domain:** Omron G5Q-1 relay coil driven by a logic-level N-channel MOSFET in the Phase 1 KiCad 10 schematic; replaced by a **1-channel 5V relay PCB module (`JQC3F-05VDC-C`)** for the Phase 2 breadboard prototype.
  3. **12V Domain:** 12V DC solenoid cabinet lock, galvanically isolated from the control circuitry via the relay's Normally Open (NO) mechanical contacts.

### Pin Assignment

| STM32 Pin | Function | Mode | Idle State | Design Rationale |
| :--- | :--- | :--- | :--- | :--- |
| `PB12–PB15` | 3×4 Keypad Rows 1–4 | Output (Open-Drain) | High-Z / High | Prevents $V_{CC}$-to-GND shorts during simultaneous multi-key presses |
| `PB7–PB9` | 3×4 Keypad Cols 1–3 | Input (Pull-Up) | High | Active-low column scanning without external pull-up resistors |
| `PA5` | Green Status LED | Output (Push-Pull) | Low (OFF) | Visual indicator for unlocked state |
| `PA6` | Red Status LED | Output (Push-Pull) | Low (OFF) | Visual indicator for invalid passcode |
| `PA7` | Relay Driver / Module IN | Output (Push-Pull) | Locked (Idle Low in Phase 1; verify Phase 2 polarity) | Phase 1: drives MOSFET gate with 10 kΩ pull-down; Phase 2: drives `JQC3F-05VDC-C` `IN` (verify Active-HIGH vs. Active-LOW) |
| `PA13–PA14` | SWDIO / SWCLK | Reserved (SWD) | — | Kept free for ST-Link V2 programming and live debugging |
| `PA9–PA10` | USART1 TX / RX | Reserved (UART) | — | Kept free for optional serial telemetry |

### Key Circuit Calculations & Protection

- **Status LEDs (`R1`, `R2` = 330 Ω):** Sized for ~3–5 mA at 3.3V to stay well within STM32 GPIO sink/source limits (~4.5 mA for Red at $V_f = 1.8\text{ V}$, ~3.3 mA for Green at $V_f = 2.2\text{ V}$).
- **Relay Driver (`Q1` — Phase 1 Schematic):** Logic-level N-channel MOSFET (**IRLML2502** in the KiCad 10 schematic, guaranteed $R_{DS(\text{on})}$ at $V_{GS} \le 2.5\text{ V}$) with a **100 Ω** series gate resistor (`R3`) to limit inrush current and a **10 kΩ** gate pull-down (`R4`) to prevent floating-gate activation during MCU reset.
- **Inductive Flyback Protection:** In the Phase 1 schematic, a **1N4148 / 1N4007** flyback diode (`D3`) clamps the 5V Omron G5Q-1 relay coil (~40 mA nominal), and a suppression diode (`D4`, `1N4007`) clamps the 12V DC solenoid lock (`L1`).

### Phase 2 (HW2 Breadboard) Notes & Polarity Verification

- **1-Channel 5V Relay PCB Module (`JQC3F-05VDC-C`):** For the breadboard prototype, the discrete Omron G5Q-1 relay, external `IRLML2502` MOSFET (`Q1`), `100 Ω` / `10 kΩ` gate resistors (`R3`/`R4`), and relay coil flyback diode (`D3`) are omitted because the module integrates the relay, driver stage, and coil flyback diode on-board.
- **Mandatory External Solenoid Diode (`D4`):** Keep the external **`1N4007` flyback suppression diode** connected in reverse-parallel across the 12V DC solenoid lock (`L1`) on the breadboard to protect the relay contacts from inductive arcing.
- **Bench Polarity Check (`PA7`):** Verify whether the `JQC3F-05VDC-C` module's `IN` trigger is **Active-HIGH** or **Active-LOW** on the bench before flashing unlock firmware, and configure `PA7`'s idle/reset GPIO state and unlock logic accordingly so the solenoid remains safely locked on power-up and MCU reset.

### KiCad 10 Schematic

![KiCad 10 Schematic](docs/images/Schematic.png)

---

## Functional State Machine

```mermaid
stateDiagram-v2
    [*] --> Init
    Init --> Idle: LEDs OFF, Relay OFF\nClear 4-digit buffer

    Idle --> Debounce: Keypress detected
    Debounce --> CheckKey: Wait 20 ms & read key

    CheckKey --> ClearBuffer: '*' pressed
    ClearBuffer --> Idle: Clear buffer

    CheckKey --> AppendDigit: Digit '0'-'9' pressed
    AppendDigit --> Idle: If len < 4, append\nElse ignore

    CheckKey --> Validate: '#' pressed
    Validate --> Unlock: len == 4 AND match
    Validate --> Reject: len < 4 OR mismatch

    Unlock --> Idle: Green LED ON, Relay ON\nWait 5s (ignore inputs)\nTurn OFF & clear buffer
    Reject --> Idle: Red LED ON\nWait 2s (ignore inputs)\nTurn OFF & clear buffer
```

<details>
<summary>Original Design Flowchart (PNG)</summary>

![Lock State Machine Flowchart](docs/images/Flowchart.png)

</details>

---

## Bill of Materials (BOM)

### Phase 1 (KiCad 10 Schematic — Discrete Driver)

| Ref | Component | Value / Part Number | Qty | Notes |
| :--- | :--- | :--- | :---: | :--- |
| `U1` | Microcontroller Board | STM32F103C8T6 ("Blue Pill") | 1 | 3.3V logic, SWD programming |
| `K1` | Matrix Keypad | 3×4 Membrane / Tactile Keypad | 1 | 4 Open-Drain rows, 3 Pull-Up cols |
| `Q1` | N-Channel MOSFET | IRLML2502 | 1 | Logic-level relay coil driver (KiCad 10 schematic) |
| `RLY1` | Electromechanical Relay | Omron G5Q-1 (5V Coil) | 1 | Isolates 5V control from 12V load |
| `L1` | Door Lock Actuator | 12V DC Solenoid Cabinet Lock | 1 | Connected to relay NO contacts |
| `D1` | Green Status LED | 5 mm Green LED | 1 | Driven by `PA5` |
| `D2` | Red Status LED | 5 mm Red LED | 1 | Driven by `PA6` |
| `D3`, `D4` | Flyback Diodes | 1N4148 / 1N4007 | 2 | Relay coil (`D3`) & solenoid (`D4`) suppression |
| `R1`, `R2` | LED Current-Limiting Resistors | 330 Ω, 1/4W | 2 | Limits LED current to 3.3–4.5 mA |
| `R3` | Gate Inrush Resistor | 100 Ω, 1/4W | 1 | Series gate resistor on `PA7` |
| `R4` | Gate Pull-Down Resistor | 10 kΩ, 1/4W | 1 | Guarantees relay OFF during reset |
| — | Programmer | ST-Link V2 | 1 | Connects to `PA13` / `PA14` (SWD) |

### Phase 2 (HW2 Breadboard Prototype Delta)

Compared to the Phase 1 schematic above, the breadboard build substitutes the discrete relay driver stage with an integrated module:

- **Added:** 1× **1-channel 5V relay PCB module (`JQC3F-05VDC-C`)** (replaces discrete `RLY1`, `Q1`, `R3`, `R4`, and `D3`).
- **Removed:** External MOSFET (`Q1`), `100 Ω` gate resistor (`R3`), `10 kΩ` pull-down (`R4`), and relay coil diode (`D3`) — all integrated on the relay module.
- **Kept:** `U1`, `K1`, `L1`, `D1`/`D2`, `R1`/`R2` (`330 Ω`), ST-Link V2, and the **external `1N4007` flyback diode (`D4`)** across the 12V solenoid load.

---

## Repository Structure

```text
stm32-electronic-door-lock/
├── hardware/
│   └── kicad/
│       ├── stm32-electronic-door-lock.kicad_pro
│       └── stm32-electronic-door-lock.kicad_sch
├── firmware/           # STM32CubeIDE project (Phase 2)
├── docs/
│   ├── images/
│   │   ├── Flowchart.png
│   │   └── Schematic.png
│   └── hardware-design-report.pdf
├── .gitignore
├── AGENTS.md
├── LICENSE
└── README.md
```

---

## License

This project is licensed under the MIT License — see [LICENSE](LICENSE) for details.
