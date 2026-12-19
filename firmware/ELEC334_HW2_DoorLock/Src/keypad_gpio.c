#include "keypad_gpio.h"

/* STM32F103C8T6 register addresses (RM0008) */
#define RCC_BASE        0x40021000UL
#define GPIOA_BASE      0x40010800UL
#define GPIOB_BASE      0x40010C00UL

#define RCC_APB2ENR     (*(volatile uint32_t *)(RCC_BASE   + 0x18UL))

#define GPIOA_CRL       (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIOA_BSRR      (*(volatile uint32_t *)(GPIOA_BASE + 0x10UL))
#define GPIOA_BRR       (*(volatile uint32_t *)(GPIOA_BASE + 0x14UL))

#define GPIOB_CRL       (*(volatile uint32_t *)(GPIOB_BASE + 0x00UL))
#define GPIOB_CRH       (*(volatile uint32_t *)(GPIOB_BASE + 0x04UL))
#define GPIOB_IDR       (*(volatile uint32_t *)(GPIOB_BASE + 0x08UL))
#define GPIOB_BSRR      (*(volatile uint32_t *)(GPIOB_BASE + 0x10UL))
#define GPIOB_BRR       (*(volatile uint32_t *)(GPIOB_BASE + 0x14UL))

#define RCC_APB2ENR_IOPAEN  (1UL << 2)
#define RCC_APB2ENR_IOPBEN  (1UL << 3)

/* Output pin masks on GPIOA */
#define PIN_GREEN_LED   (1UL << 5)
#define PIN_RED_LED     (1UL << 6)
#define PIN_RELAY       (1UL << 7)
#define OUTPUT_ALL_MASK (PIN_GREEN_LED | PIN_RED_LED | PIN_RELAY)

/* Keypad pin masks on GPIOB */
#define COL_PINS_MASK   ((1UL << 7) | (1UL << 8) | (1UL << 9))
#define ROW_PINS_MASK   ((1UL << 12) | (1UL << 13) | (1UL << 14) | (1UL << 15))

/* 4-bit CRL/CRH configurations: CNF[1:0] | MODE[1:0] */
#define GPIO_CFG_OUT_PP_2MHZ   0x2UL  /* CNF=00 (Push-Pull),  MODE=10 (2 MHz) */
#define GPIO_CFG_OUT_OD_2MHZ   0x6UL  /* CNF=01 (Open-Drain), MODE=10 (2 MHz) */
#define GPIO_CFG_IN_PUPD       0x8UL  /* CNF=10 (Pull-Up/Dn), MODE=00 (Input) */

static const uint32_t k_row_masks[4] = {
    (1UL << 12), /* Row 1: PB12 */
    (1UL << 13), /* Row 2: PB13 */
    (1UL << 14), /* Row 3: PB14 */
    (1UL << 15)  /* Row 4: PB15 */
};

static const uint32_t k_col_masks[3] = {
    (1UL << 7),  /* Col 1: PB7 */
    (1UL << 8),  /* Col 2: PB8 */
    (1UL << 9)   /* Col 3: PB9 */
};

static const char k_keypad_map[4][3] = {
    { '1', '2', '3' },
    { '4', '5', '6' },
    { '7', '8', '9' },
    { '*', '0', '#' }
};

void hw_gpio_init(void)
{
    uint32_t reg;

    RCC_APB2ENR |= (RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN);
    (void)RCC_APB2ENR;

    GPIOA_BRR = OUTPUT_ALL_MASK;

    reg = GPIOA_CRL;
    reg &= ~((0xFUL << 20) | (0xFUL << 24) | (0xFUL << 28));
    reg |=  ((GPIO_CFG_OUT_PP_2MHZ << 20) |
             (GPIO_CFG_OUT_PP_2MHZ << 24) |
             (GPIO_CFG_OUT_PP_2MHZ << 28));
    GPIOA_CRL = reg;

    GPIOB_BSRR = (COL_PINS_MASK | ROW_PINS_MASK);

    reg = GPIOB_CRL;
    reg &= ~(0xFUL << 28);
    reg |=  (GPIO_CFG_IN_PUPD << 28);
    GPIOB_CRL = reg;

    reg = GPIOB_CRH;
    reg &= ~((0xFUL << 0)  | (0xFUL << 4)  |
             (0xFUL << 16) | (0xFUL << 20) | (0xFUL << 24) | (0xFUL << 28));
    reg |=  ((GPIO_CFG_IN_PUPD     << 0)  |
             (GPIO_CFG_IN_PUPD     << 4)  |
             (GPIO_CFG_OUT_OD_2MHZ << 16) |
             (GPIO_CFG_OUT_OD_2MHZ << 20) |
             (GPIO_CFG_OUT_OD_2MHZ << 24) |
             (GPIO_CFG_OUT_OD_2MHZ << 28));
    GPIOB_CRH = reg;
}

void hw_set_outputs(uint8_t green_led, uint8_t red_led, uint8_t relay)
{
    uint32_t bsrr = 0UL;

    bsrr |= (green_led != 0U) ? PIN_GREEN_LED : (PIN_GREEN_LED << 16);
    bsrr |= (red_led   != 0U) ? PIN_RED_LED   : (PIN_RED_LED   << 16);
    bsrr |= (relay     != 0U) ? PIN_RELAY     : (PIN_RELAY     << 16);

    GPIOA_BSRR = bsrr;
}

char keypad_scan_raw(void)
{
    uint8_t row;
    uint8_t col;

    GPIOB_BSRR = ROW_PINS_MASK;

    for (row = 0U; row < 4U; row++) {
        GPIOB_BRR = k_row_masks[row];

        for (volatile uint32_t settle = 0U; settle < 32U; settle++) {

        }

        uint32_t cols = GPIOB_IDR;

        GPIOB_BSRR = k_row_masks[row];

        for (col = 0U; col < 3U; col++) {
            if ((cols & k_col_masks[col]) == 0U) {
                return k_keypad_map[row][col];
            }
        }
    }

    return '\0';
}
