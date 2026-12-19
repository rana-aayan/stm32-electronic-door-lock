#include <stdint.h>
#include "keypad_gpio.h"
#include "door_lock.h"

/* Cortex-M3 SysTick registers (ARMv7-M Architecture Reference Manual) */
#define SYST_CSR            (*(volatile uint32_t *)0xE000E010UL)
#define SYST_RVR            (*(volatile uint32_t *)0xE000E014UL)
#define SYST_CVR            (*(volatile uint32_t *)0xE000E018UL)

#define SYST_CSR_ENABLE     (1UL << 0)
#define SYST_CSR_TICKINT    (1UL << 1)
#define SYST_CSR_CLKSOURCE  (1UL << 2)

/* 8 MHz HSI default clock -> 8000 cycles per 1 ms tick */
#define SYSTICK_RELOAD_1MS  7999UL

static volatile uint32_t g_ms_ticks = 0U;

void SysTick_Handler(void)
{
    g_ms_ticks++;
}

static void systick_init(void)
{
    SYST_CSR = 0UL;
    SYST_RVR = SYSTICK_RELOAD_1MS;
    SYST_CVR = 0UL;
    SYST_CSR = (SYST_CSR_CLKSOURCE | SYST_CSR_TICKINT | SYST_CSR_ENABLE);
}

int main(void)
{
    hw_gpio_init();
    door_lock_init();
    systick_init();

    while (1) {
        char raw_key = keypad_scan_raw();
        uint32_t now_ms = g_ms_ticks;

        door_lock_update(raw_key, now_ms);

        hw_set_outputs(door_lock_get_green_led(),
                       door_lock_get_red_led(),
                       door_lock_get_relay());
    }
}
