#ifndef KEYPAD_GPIO_H
#define KEYPAD_GPIO_H

#include <stdint.h>

/*
 * STM32F103C8T6 GPIO Pinout (HW1 specification):
 *   PA5       : Green Status LED  (Output Push-Pull, Idle LOW)
 *   PA6       : Red Status LED    (Output Push-Pull, Idle LOW)
 *   PA7       : Relay Driver      (Output Push-Pull, Idle LOW, Active-HIGH)
 *   PB7..PB9  : Keypad Cols 1..3  (Input Pull-Up, Idle HIGH, Active-LOW)
 *   PB12..PB15: Keypad Rows 1..4  (Output Open-Drain, Idle High-Z)
 *   PA13/PA14 (SWD) and PA9/PA10 (USART1) are left untouched.
 */

void hw_gpio_init(void);
void hw_set_outputs(uint8_t green_led, uint8_t red_led, uint8_t relay);
char keypad_scan_raw(void);

#endif /* KEYPAD_GPIO_H */
