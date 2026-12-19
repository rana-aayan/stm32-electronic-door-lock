# Register-Level & FSM Firmware Walkthrough

A concise engineering study guide to the bare-metal STM32F103C8T6 firmware in [`firmware/ELEC334_HW2_DoorLock/`](../firmware/ELEC334_HW2_DoorLock/). Use this reference alongside RM0008 (STM32F103 Reference Manual) and the ARMv7-M Architecture Reference Manual to trace every register write and state transition line by line.

---

## 1. Firmware Module Architecture

| File | Responsibility | Target Portability |
| :--- | :--- | :--- |
| [`Inc/keypad_gpio.h`](../firmware/ELEC334_HW2_DoorLock/Inc/keypad_gpio.h) / [`Src/keypad_gpio.c`](../firmware/ELEC334_HW2_DoorLock/Src/keypad_gpio.c) | Bare-metal RCC & GPIOA/GPIOB register init, active-low 3×4 open-drain matrix scan, atomic output driver | STM32F103C8T6 only |
| [`Src/main.c`](../firmware/ELEC334_HW2_DoorLock/Src/main.c) | Cortex-M3 SysTick 1 ms timebase (`SysTick_Handler`) and non-blocking super-loop | STM32F103C8T6 only |
| [`Inc/door_lock.h`](../firmware/ELEC334_HW2_DoorLock/Inc/door_lock.h) / [`Src/door_lock.c`](../firmware/ELEC334_HW2_DoorLock/Src/door_lock.c) | 20 ms stability debouncer, single-event latch, 4-digit passcode buffer (`"0548"`), 3-state FSM | Portable C11 (compiles identically on ARM GCC & host GCC) |
| [`tests/test_harness.c`](../firmware/ELEC334_HW2_DoorLock/tests/test_harness.c) | Deterministic 1 ms-tick Path B verification harness (`T1`–`T8`) linking directly against `Src/door_lock.c` | Host GCC (`-std=c11 -Wall -Wextra -Wpedantic -Werror`) |

---

## 2. STM32F103 Register Map (`Src/keypad_gpio.c`)

### Peripheral Base Addresses (RM0008 Section 3.3)

| Peripheral | Base Address | Bus |
| :--- | :--- | :--- |
| `RCC` | `0x4002_1000` | AHB |
| `GPIOA` | `0x4001_0800` | APB2 |
| `GPIOB` | `0x4001_0C00` | APB2 |

---

### 2.1 `RCC_APB2ENR` — APB2 Peripheral Clock Enable (`0x4002_1018`)

```c
RCC_APB2ENR |= (RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN);
(void)RCC_APB2ENR;
```

| Bit(s) | Field | Mask | Hex Value | Effect |
| :---: | :--- | :--- | :--- | :--- |
| `2` | `IOPAEN` | `1UL << 2` | `0x0000_0004` | Enables clock to `GPIOA` (`PA5–PA7`) |
| `3` | `IOPBEN` | `1UL << 3` | `0x0000_0008` | Enables clock to `GPIOB` (`PB7–PB9`, `PB12–PB15`) |
| **Combined** | `IOPAEN \| IOPBEN` | `(1UL<<2)\|(1UL<<3)` | **`0x0000_000C`** | Read-modify-write sets bits 2 & 3 without disturbing other APB2 clocks |

> **Why `(void)RCC_APB2ENR;`?** On Cortex-M3, a peripheral clock enable write can sit in the bus bridge write buffer for 1–2 cycles. Performing a dummy read of `RCC_APB2ENR` forces the write to complete before the next instruction accesses `GPIOA`/`GPIOB` registers.

---

### 2.2 STM32F1 GPIO `CRL` / `CRH` 4-Bit Encoding

Each STM32F1 pin is controlled by a **4-bit nibble** (`CNF[1:0]` in the upper 2 bits, `MODE[1:0]` in the lower 2 bits):
- Pins `0–7` live in **`CRL`** (4 bits per pin → bit offset `pin * 4`).
- Pins `8–15` live in **`CRH`** (4 bits per pin → bit offset `(pin - 8) * 4`).

| Constant in `keypad_gpio.c` | Hex | Binary (`CNF \| MODE`) | `CNF[1:0]` | `MODE[1:0]` | Pin Behavior |
| :--- | :---: | :---: | :---: | :---: | :--- |
| `GPIO_CFG_OUT_PP_2MHZ` | `0x2` | `00 \| 10` | `00` (GP Push-Pull) | `10` (Output, 2 MHz) | Drives `0 V` or `3.3 V` actively (`PA5–PA7`) |
| `GPIO_CFG_OUT_OD_2MHZ` | `0x6` | `01 \| 10` | `01` (GP Open-Drain) | `10` (Output, 2 MHz) | `ODR=0` pulls LOW; `ODR=1` floats High-Z (`PB12–PB15`) |
| `GPIO_CFG_IN_PUPD` | `0x8` | `10 \| 00` | `10` (Input Pull-Up/Dn) | `00` (Input mode) | Pull direction selected by `ODR` (`1` = Pull-Up, `0` = Pull-Down) (`PB7–PB9`) |

> **Why 2 MHz slew rate?** LEDs, a relay driver, and a human keypad switch at millisecond timescales; 2 MHz minimizes edge ringing and EMI compared to 50 MHz mode.

---

### 2.3 `GPIOA_BRR` (`0x4001_0814`) & `GPIOA_CRL` (`0x4001_0800`) — Safe Output Init

```c
GPIOA_BRR = OUTPUT_ALL_MASK;                         /* Step 1: preload ODR[7:5] = 0 */

reg = GPIOA_CRL;
reg &= ~((0xFUL << 20) | (0xFUL << 24) | (0xFUL << 28));
reg |=  ((GPIO_CFG_OUT_PP_2MHZ << 20) |
         (GPIO_CFG_OUT_PP_2MHZ << 24) |
         (GPIO_CFG_OUT_PP_2MHZ << 28));
GPIOA_CRL = reg;                                     /* Step 2: enable Push-Pull */
```

1. **Glitch-Free Preload (`GPIOA_BRR`):**
   - `PIN_GREEN_LED = 1 << 5 = 0x0020`
   - `PIN_RED_LED   = 1 << 6 = 0x0040`
   - `PIN_RELAY     = 1 << 7 = 0x0080`
   - `OUTPUT_ALL_MASK = 0x0000_00E0` (`0b1110_0000`)
   - Writing `0x00E0` to `GPIOA_BRR` atomically clears `ODR5`, `ODR6`, and `ODR7` **before** `GPIOA_CRL` switches the pins from reset Floating-Input (`0x4`) to Push-Pull Output (`0x2`). This guarantees `PA7` never glitches HIGH during initialization.
2. **Bit-by-Bit `GPIOA_CRL` Breakdown:**

| Bits | Pin | Function | Clear Mask | OR Value | Final Nibble |
| :---: | :---: | :--- | :--- | :--- | :---: |
| `[31:28]` | `PA7` | Relay Driver | `0xF000_0000` | `0x2000_0000` | `0x2` (Out PP 2 MHz) |
| `[27:24]` | `PA6` | Red LED | `0x0F00_0000` | `0x0200_0000` | `0x2` (Out PP 2 MHz) |
| `[23:20]` | `PA5` | Green LED | `0x00F0_0000` | `0x0020_0000` | `0x2` (Out PP 2 MHz) |
| `[19:0]` | `PA4–PA0` | Unused | `0x0000_0000` | `0x0000_0000` | Preserved |
| **Combined** | — | — | `reg &= ~0xFFF0_0000` (`0x000F_FFFF`) | `reg \|= 0x2220_0000` | `0x222x_xxxx` |

> `GPIOA_CRH` is **never modified**, leaving `PA9`/`PA10` (USART1) and `PA13`/`PA14` (SWD debug) completely intact.

---

### 2.4 `GPIOA_BSRR` (`0x4001_0810`) — Atomic Output Updates (`hw_set_outputs`)

`BSRR` is a 32-bit write-only atomic set/reset register:
- **Lower 16 bits `BS[15:0]` (bits `15:0`):** writing `1` sets `ODR[n] = 1` (pin HIGH).
- **Upper 16 bits `BR[15:0]` (bits `31:16`):** writing `1` resets `ODR[n] = 0` (pin LOW).
- Writing `0` to any bit has **no effect** (so `PA0–PA4` and `PA8–PA15` are untouched without a read-modify-write race).

```c
bsrr |= (green_led != 0U) ? PIN_GREEN_LED : (PIN_GREEN_LED << 16);
bsrr |= (red_led   != 0U) ? PIN_RED_LED   : (PIN_RED_LED   << 16);
bsrr |= (relay     != 0U) ? PIN_RELAY     : (PIN_RELAY     << 16);
GPIOA_BSRR = bsrr;
```

| FSM State | `(Green, Red, Relay)` | Upper 16b `BR[15:0]` (Reset) | Lower 16b `BS[15:0]` (Set) | Exact `GPIOA_BSRR` Hex |
| :--- | :---: | :--- | :--- | :---: |
| `STATE_IDLE` | `(0, 0, 0)` | `BR7 \| BR6 \| BR5` = `0x00E0` | `0x0000` | **`0x00E0_0000`** |
| `STATE_UNLOCKED` | `(1, 0, 1)` | `BR6` = `0x0040` | `BS7 \| BS5` = `0x00A0` | **`0x0040_00A0`** |
| `STATE_ERROR` | `(0, 1, 0)` | `BR7 \| BR5` = `0x00A0` | `BS6` = `0x0040` | **`0x00A0_0040`** |

---

### 2.5 `GPIOB_BSRR`, `GPIOB_CRL`, and `GPIOB_CRH` — Keypad Matrix Init

```c
GPIOB_BSRR = (COL_PINS_MASK | ROW_PINS_MASK);        /* 0x0380 | 0xF000 = 0x0000_F380 */
```

Preloading `ODR = 1` via `GPIOB_BSRR = 0x0000_F380` serves **two distinct hardware purposes** simultaneously:
1. **Columns (`PB7–PB9`, mask `0x0380`):** When configured as `CNF=10, MODE=00`, `ODR=1` enables the **internal pull-up resistor** (~40 kΩ to 3.3 V) so unpressed columns read HIGH.
2. **Rows (`PB12–PB15`, mask `0xF000`):** When configured as Open-Drain (`CNF=01, MODE=10`), `ODR=1` turns off the N-MOSFET pull-down transistor, placing every row safely in **High-Z** at idle.

#### `GPIOB_CRL` (`0x4001_0C00`) — Column 1 (`PB7`)

| Bits | Pin | Function | Clear Mask | OR Value | Final Nibble |
| :---: | :---: | :--- | :--- | :--- | :---: |
| `[31:28]` | `PB7` | Col 1 | `0xF000_0000` | `0x8000_0000` | `0x8` (Input Pull-Up) |
| `[27:0]` | `PB6–PB0` | Unused | `0x0000_0000` | `0x0000_0000` | Preserved |

#### `GPIOB_CRH` (`0x4001_0C04`) — Cols 2–3 (`PB8–PB9`) & Rows 1–4 (`PB12–PB15`)

| Bits | Pin | Function | Clear Mask | OR Value | Final Nibble |
| :---: | :---: | :--- | :--- | :--- | :---: |
| `[31:28]` | `PB15` | Row 4 | `0xF000_0000` | `0x6000_0000` | `0x6` (Out OD 2 MHz) |
| `[27:24]` | `PB14` | Row 3 | `0x0F00_0000` | `0x0600_0000` | `0x6` (Out OD 2 MHz) |
| `[23:20]` | `PB13` | Row 2 | `0x00F0_0000` | `0x0060_0000` | `0x6` (Out OD 2 MHz) |
| `[19:16]` | `PB12` | Row 1 | `0x000F_0000` | `0x0006_0000` | `0x6` (Out OD 2 MHz) |
| `[15:8]` | `PB11–PB10` | Unused | `0x0000_0000` | `0x0000_0000` | Preserved |
| `[7:4]` | `PB9` | Col 3 | `0x0000_00F0` | `0x0000_0080` | `0x8` (Input Pull-Up) |
| `[3:0]` | `PB8` | Col 2 | `0x0000_000F` | `0x0000_0008` | `0x8` (Input Pull-Up) |
| **Combined** | — | — | `reg &= ~0xFFFF_00FF` (`0x0000_FF00`) | `reg \|= 0x6666_0088` | `0x6666_xx88` |

---

### 2.6 `GPIOB_BRR` (`0x4001_0C14`), `GPIOB_IDR` (`0x4001_0C08`), & `GPIOB_BSRR` (`0x4001_0C10`) — Matrix Scan

Inside `keypad_scan_raw()`:
1. **Idle all rows:** `GPIOB_BSRR = 0x0000_F000` (all four rows released to High-Z).
2. **Activate one row (`row = 0..3`):** `GPIOB_BRR = k_row_masks[row]` (`0x1000`, `0x2000`, `0x4000`, or `0x8000`) pulls *only* that row LOW.
3. **Settle delay:** `for (volatile uint32_t settle = 0U; settle < 32U; settle++) {}` (~15 µs at 8 MHz HSI) lets stray keypad capacitance discharge through the active row before sampling.
4. **Sample columns:** `uint32_t cols = GPIOB_IDR;` snapshots bits `[15:0]` of Port B.
5. **Release row immediately:** `GPIOB_BSRR = k_row_masks[row];` returns the row to High-Z before checking columns or moving to the next row.
6. **Active-LOW decode:** For `col = 0..2`, if `(cols & k_col_masks[col]) == 0U` (checking bit 7 = `0x0080`, bit 8 = `0x0100`, or bit 9 = `0x0200`), return `k_keypad_map[row][col]`.

> **Why Open-Drain is mandatory for matrix rows:** If two keys on the same column (different rows) are pressed simultaneously, a Push-Pull configuration would drive one row HIGH (`3.3 V`) directly into another row driven LOW (`0 V`), creating a dead short across two MCU I/O drivers. With Open-Drain, inactive rows float in High-Z so no short circuit can ever occur.

---

## 3. Cortex-M3 SysTick Registers (`Src/main.c`)

SysTick is a 24-bit down-counter inside the ARM Cortex-M3 Private Peripheral Bus (PPB).

| Register | Address | Value Written | Hex | Purpose |
| :--- | :--- | :--- | :---: | :--- |
| `SYST_CSR` | `0xE000_E010` | `0UL` (init) → `CLKSOURCE \| TICKINT \| ENABLE` | `0x0000_0000` → **`0x0000_0007`** | Stop, configure, then start SysTick |
| `SYST_RVR` | `0xE000_E014` | `SYSTICK_RELOAD_1MS` (`7999UL`) | **`0x0000_1F3F`** | Reload value for exact 1 ms period at 8 MHz |
| `SYST_CVR` | `0xE000_E018` | `0UL` | **`0x0000_0000`** | Writing any value clears current count & `COUNTFLAG` |

### `SYST_CSR` Bitfield Breakdown (`0x0000_0007`)

| Bit | Name | Value | Meaning |
| :---: | :--- | :---: | :--- |
| `0` | `ENABLE` | `1` (`0x1`) | Counter enabled |
| `1` | `TICKINT` | `1` (`0x2`) | Counting down to 0 asserts the `SysTick_Handler` exception |
| `2` | `CLKSOURCE` | `1` (`0x4`) | Uses processor clock `HCLK` (`8 MHz` HSI default) rather than `HCLK/8` |
| `16` | `COUNTFLAG` | Read-only | Set to 1 when timer counted to 0 since last read (cleared on `SYST_CVR` write) |

### Reload Formula Verification

$$\text{SYST\_RVR} = \frac{f_{\text{HCLK}}}{f_{\text{tick}}} - 1 = \frac{8{,}000{,}000\text{ Hz}}{1{,}000\text{ Hz}} - 1 = 7999 = \text{0x1F3F}$$

Because SysTick counts $N, N-1, \dots, 1, 0$ and reloads on the next clock edge, each period is $(N + 1) = 8000$ cycles = **$1.000\text{ ms}$**. `SysTick_Handler()` contains a single instruction (`g_ms_ticks++`), keeping ISR latency minimal and ensuring all lock logic runs non-blockingly in `main()`.

---

## 4. Debouncer & FSM Walkthrough (`Src/door_lock.c`)

### 4.1 20 ms Stability Debouncer & One-Shot Latch (`debounce_raw_key`)

Instead of calling a blocking `delay_ms(20)`, `door_lock_update(raw_key, now_ms)` runs continuously on every loop iteration:

1. **First call (`!candidate_initialized`):** Seeds `raw_candidate = raw_key`, `raw_since_ms = now_ms`, returns `'\0'`.
2. **Any change (`raw_key != raw_candidate`):** Resets `raw_candidate = raw_key` and `raw_since_ms = now_ms`, returning `'\0'`. Any contact bounce shorter than 20 ms (verified at 5 ms, 15 ms, and 19 ms in `T7`) resets this timer and never produces an event.
3. **Elapsed check:**
   ```c
   if ((uint32_t)(now_ms - g_lock.raw_since_ms) < DOOR_LOCK_DEBOUNCE_MS) {
       return '\0';
   }
   ```
   Unsigned 32-bit subtraction (`now_ms - start_ms`) stays mathematically exact even when `g_ms_ticks` wraps from `0xFFFF_FFFF` to `0x0000_0000` (~49.7 days).
4. **Release re-arm (`raw_candidate == '\0'` stable ≥ 20 ms):** Clears `key_latched = 0`. A brief 10 ms release bounce during a hold does **not** clear `key_latched`.
5. **Press emit (`raw_candidate != '\0'` stable ≥ 20 ms & `!key_latched`):** Sets `key_latched = 1` and returns `raw_candidate` **once**. Holding a key for 120 ms (or 10 s) emits only a single event.

---

### 4.2 Finite-State Machine Transition Table

Passcode constant: `DOOR_LOCK_PASSCODE = "0548"` (stored as `char[4]` so leading `'0'` is preserved, unlike an integer).

| Current State | Trigger / Condition | Next State | Outputs `(Green PA5, Red PA6, Relay PA7)` | Side Effects |
| :--- | :--- | :--- | :---: | :--- |
| *(Reset)* | `door_lock_init()` | `STATE_IDLE` | `(0, 0, 0)` | Clear `buffer[0..3]`, `buffer_len = 0`, reset debouncer |
| `STATE_IDLE` | Debounced `'0'–'9'` AND `buffer_len < 4` | `STATE_IDLE` | `(0, 0, 0)` | `buffer[buffer_len++] = key` |
| `STATE_IDLE` | Debounced `'0'–'9'` AND `buffer_len == 4` | `STATE_IDLE` | `(0, 0, 0)` | Ignore extra digit (buffer stays at first 4 digits) |
| `STATE_IDLE` | Debounced `'*'` | `STATE_IDLE` | `(0, 0, 0)` | Clear `buffer[0..3]`, `buffer_len = 0` |
| `STATE_IDLE` | Debounced `'#'` AND `buffer_len == 4` AND `buffer == "0548"` | `STATE_UNLOCKED` | **`(1, 0, 1)`** | `state_enter_ms = now_ms` |
| `STATE_IDLE` | Debounced `'#'` AND (`buffer_len < 4` OR `buffer != "0548"`) | `STATE_ERROR` | **`(0, 1, 0)`** | `state_enter_ms = now_ms` (Relay stays strictly OFF) |
| `STATE_UNLOCKED` | Any key event while `(now_ms - state_enter_ms) < 5000` | `STATE_UNLOCKED` | `(1, 0, 1)` | Ignore all key events (debouncer still tracks release cleanly) |
| `STATE_UNLOCKED` | `(now_ms - state_enter_ms) >= 5000` | `STATE_IDLE` | `(0, 0, 0)` | `enter_idle()`: outputs OFF, clear buffer |
| `STATE_ERROR` | Any key event while `(now_ms - state_enter_ms) < 2000` | `STATE_ERROR` | `(0, 1, 0)` | Ignore all key events |
| `STATE_ERROR` | `(now_ms - state_enter_ms) >= 2000` | `STATE_IDLE` | `(0, 0, 0)` | `enter_idle()`: outputs OFF, clear buffer |

```mermaid
stateDiagram-v2
    [*] --> STATE_IDLE: door_lock_init()\nG=0, R=0, RELAY=0, buf=0

    STATE_IDLE --> STATE_IDLE: '0'-'9' (append if len<4)\n'*' (clear buffer)
    STATE_IDLE --> STATE_UNLOCKED: '#' & len==4 & match("0548")\nG=1, R=0, RELAY=1
    STATE_IDLE --> STATE_ERROR: '#' & (len<4 || mismatch)\nG=0, R=1, RELAY=0

    STATE_UNLOCKED --> STATE_UNLOCKED: t < 5000 ms (ignore keys)
    STATE_UNLOCKED --> STATE_IDLE: t >= 5000 ms\nG=0, R=0, RELAY=0, clear buf

    STATE_ERROR --> STATE_ERROR: t < 2000 ms (ignore keys)
    STATE_ERROR --> STATE_IDLE: t >= 2000 ms\nG=0, R=0, RELAY=0, clear buf
```

### 4.3 Subtle Design Detail: Order of Operations in `door_lock_update()`

Notice the order inside `door_lock_update(raw_key, now_ms)`:
1. **Check timer expiry FIRST** (`STATE_UNLOCKED` ≥ 5000 ms or `STATE_ERROR` ≥ 2000 ms → `enter_idle()`).
2. **Always run `debounce_raw_key(raw_key, now_ms)`** — even during `STATE_UNLOCKED`/`STATE_ERROR`! Why? So if a user releases `#` (or presses/releases keys) during the 5 s / 2 s window, the debouncer tracks the release and re-arms cleanly; no stale key press leaks across the boundary when returning to `STATE_IDLE`.
3. **Dispatch `handle_idle_key()` ONLY if `g_lock.state == STATE_IDLE && key_event != '\0'`.**

---

## 5. Phase 3 Hardware Bring-Up Reminder (`PA7` Polarity Check)

In HW1/HW2, `hw_set_outputs()` drives `PA7` **Active-HIGH** (matching the Phase 1 KiCad 10 discrete `IRLML2502` N-MOSFET gate with 10 kΩ pull-down). When migrating to the Phase 3 breadboard using a **1-channel 5V relay PCB module (`JQC3F-05VDC-C`)**:
- Test whether pulling the module's `IN` pin LOW or HIGH energizes the coil on the bench before powering the 12V solenoid.
- If the module is **Active-LOW**, invert `PA7`'s idle preload in `hw_gpio_init()` (`GPIOA_BSRR = PIN_RELAY` instead of `BRR`) and invert the `relay` ternary in `hw_set_outputs()` so the door remains safely locked on power-up and MCU reset.
