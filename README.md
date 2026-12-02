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
  2. **5V Domain:** Omron G5Q-1 relay coil driven by a logic-level N-channel MOSFET.
  3. **12V Domain:** 12V DC solenoid cabinet lock, galvanically isolated from the control circuitry via the relay's Normally Open (NO) mechanical contacts.

### Pin Assignment

| STM32 Pin | Function | Mode | Idle State | Design Rationale |
| :--- | :--- | :--- | :--- | :--- |
| `PB12–PB15` | 3×4 Keypad Rows 1–4 | Output (Open-Drain) | High-Z / High | Prevents $V_{CC}$-to-GND shorts during simultaneous multi-key presses |
| `PB7–PB9` | 3×4 Keypad Cols 1–3 | Input (Pull-Up) | High | Active-low column scanning without external pull-up resistors |
| `PA5` | Green Status LED | Output (Push-Pull) | Low (OFF) | Visual indicator for unlocked state |
| `PA6` | Red Status LED | Output (Push-Pull) | Low (OFF) | Visual indicator for invalid passcode |
| `PA7` | Relay MOSFET Gate | Output (Push-Pull) | Low (OFF) | Paired with 10 kΩ pull-down to keep lock safely disengaged on reset |
| `PA13–PA14` | SWDIO / SWCLK | Reserved (SWD) | — | Kept free for ST-Link V2 programming and live debugging |
| `PA9–PA10` | USART1 TX / RX | Reserved (UART) | — | Kept free for optional serial telemetry |

### Key Circuit Calculations & Protection

- **Status LEDs (`R1`, `R2` = 330 Ω):** Sized for ~3–5 mA at 3.3V to stay well within STM32 GPIO sink/source limits (~4.5 mA for Red at $V_f = 1.8\text{ V}$, ~3.3 mA for Green at $V_f = 2.2\text{ V}$).
- **Relay Driver (`Q1`):** Logic-level N-channel MOSFET (**IRLML2502** in the KiCad 10 schematic, guaranteed $R_{DS(\text{on})}$ at $V_{GS} \le 2.5\text{ V}$; **2N7000** or **IRLZ44N** for breadboard prototyping) with a **100 Ω** series gate resistor (`R3`) to limit inrush current and a **10 kΩ** gate pull-down (`R4`) to prevent floating-gate activation during MCU reset.
- **Inductive Flyback Protection:** **1N4148 / 1N4007** flyback diode (`D3`) across the 5V Omron G5Q-1 relay coil (~40 mA nominal) and a suppression diode (`D4`) across the 12V DC solenoid lock (`L1`) to clamp inductive voltage spikes.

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

| Ref | Component | Value / Part Number | Qty | Notes |
| :--- | :--- | :--- | :---: | :--- |
| `U1` | Microcontroller Board | STM32F103C8T6 ("Blue Pill") | 1 | 3.3V logic, SWD programming |
| `K1` | Matrix Keypad | 3×4 Membrane / Tactile Keypad | 1 | 4 Open-Drain rows, 3 Pull-Up cols |
| `Q1` | N-Channel MOSFET | IRLML2502 (or 2N7000 / IRLZ44N) | 1 | Logic-level relay coil driver |
| `RLY1` | Electromechanical Relay | Omron G5Q-1 (5V Coil) | 1 | Isolates 5V control from 12V load |
| `L1` | Door Lock Actuator | 12V DC Solenoid Cabinet Lock | 1 | Connected to relay NO contacts |
| `D1` | Green Status LED | 5 mm Green LED | 1 | Driven by `PA5` |
| `D2` | Red Status LED | 5 mm Red LED | 1 | Driven by `PA6` |
| `D3`, `D4` | Flyback Diodes | 1N4148 / 1N4007 | 2 | Relay coil & solenoid suppression |
| `R1`, `R2` | LED Current-Limiting Resistors | 330 Ω, 1/4W | 2 | Limits LED current to 3.3–4.5 mA |
| `R3` | Gate Inrush Resistor | 100 Ω, 1/4W | 1 | Series gate resistor on `PA7` |
| `R4` | Gate Pull-Down Resistor | 10 kΩ, 1/4W | 1 | Guarantees relay OFF during reset |
| — | Programmer | ST-Link V2 | 1 | Connects to `PA13` / `PA14` (SWD) |

---

## Repository Structure

```text
stm32-electronic-door-lock/
├── hardware/
│   └── kicad/
│       ├── homework1.kicad_pro
│       └── homework1.kicad_sch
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
