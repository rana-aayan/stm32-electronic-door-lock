#include "door_lock.h"

typedef struct {
    door_lock_state_t state;
    uint32_t state_enter_ms;

    char buffer[DOOR_LOCK_CODE_LEN];
    uint8_t buffer_len;

    uint8_t green_led;
    uint8_t red_led;
    uint8_t relay;

    /* 20 ms stability debouncer and one-event-per-press latch */
    char raw_candidate;
    uint32_t raw_since_ms;
    uint8_t candidate_initialized;
    uint8_t key_latched;
    char last_event;
} door_lock_ctx_t;

static door_lock_ctx_t g_lock;

static const char k_passcode[DOOR_LOCK_CODE_LEN + 1U] = DOOR_LOCK_PASSCODE;

static void clear_buffer(void)
{
    uint8_t i;

    for (i = 0U; i < DOOR_LOCK_CODE_LEN; i++) {
        g_lock.buffer[i] = '\0';
    }
    g_lock.buffer_len = 0U;
}

static uint8_t passcode_matches(void)
{
    uint8_t i;

    if (g_lock.buffer_len != DOOR_LOCK_CODE_LEN) {
        return 0U;
    }

    for (i = 0U; i < DOOR_LOCK_CODE_LEN; i++) {
        if (g_lock.buffer[i] != k_passcode[i]) {
            return 0U;
        }
    }

    return 1U;
}

static char debounce_raw_key(char raw_key, uint32_t now_ms)
{
    if (!g_lock.candidate_initialized) {
        g_lock.raw_candidate = raw_key;
        g_lock.raw_since_ms = now_ms;
        g_lock.candidate_initialized = 1U;
        return '\0';
    }

    /* Any transition resets the stability timer */
    if (raw_key != g_lock.raw_candidate) {
        g_lock.raw_candidate = raw_key;
        g_lock.raw_since_ms = now_ms;
        return '\0';
    }

    /* Unsigned subtraction remains safe across 32-bit tick wraparound */
    if ((uint32_t)(now_ms - g_lock.raw_since_ms) < DOOR_LOCK_DEBOUNCE_MS) {
        return '\0';
    }

    if (g_lock.raw_candidate == '\0') {
        /* Key has been stably released for >= 20 ms; re-arm for next press */
        g_lock.key_latched = 0U;
        return '\0';
    }

    if (!g_lock.key_latched) {
        /* Emit exactly one event per physical press */
        g_lock.key_latched = 1U;
        return g_lock.raw_candidate;
    }

    return '\0';
}

static void enter_idle(void)
{
    g_lock.state = STATE_IDLE;
    g_lock.green_led = 0U;
    g_lock.red_led = 0U;
    g_lock.relay = 0U;
    clear_buffer();
}

static void handle_idle_key(char key, uint32_t now_ms)
{
    if ((key >= '0') && (key <= '9')) {
        if (g_lock.buffer_len < DOOR_LOCK_CODE_LEN) {
            g_lock.buffer[g_lock.buffer_len] = key;
            g_lock.buffer_len++;
        }
    } else if (key == '*') {
        clear_buffer();
    } else if (key == '#') {
        if (passcode_matches() != 0U) {
            g_lock.state = STATE_UNLOCKED;
            g_lock.state_enter_ms = now_ms;
            g_lock.green_led = 1U;
            g_lock.red_led = 0U;
            g_lock.relay = 1U;
        } else {
            g_lock.state = STATE_ERROR;
            g_lock.state_enter_ms = now_ms;
            g_lock.green_led = 0U;
            g_lock.red_led = 1U;
            g_lock.relay = 0U;
        }
    }
}

void door_lock_init(void)
{
    g_lock.state_enter_ms = 0U;
    g_lock.raw_candidate = '\0';
    g_lock.raw_since_ms = 0U;
    g_lock.candidate_initialized = 0U;
    g_lock.key_latched = 0U;
    g_lock.last_event = '\0';
    enter_idle();
}

void door_lock_update(char raw_key, uint32_t now_ms)
{
    char key_event;

    /* Non-blocking expiry checks for timed feedback states */
    if (g_lock.state == STATE_UNLOCKED) {
        if ((uint32_t)(now_ms - g_lock.state_enter_ms) >= DOOR_LOCK_UNLOCK_MS) {
            enter_idle();
        }
    } else if (g_lock.state == STATE_ERROR) {
        if ((uint32_t)(now_ms - g_lock.state_enter_ms) >= DOOR_LOCK_ERROR_MS) {
            enter_idle();
        }
    }

    key_event = debounce_raw_key(raw_key, now_ms);
    g_lock.last_event = key_event;

    /* Ignore all key events while in STATE_UNLOCKED or STATE_ERROR */
    if ((g_lock.state == STATE_IDLE) && (key_event != '\0')) {
        handle_idle_key(key_event, now_ms);
    }
}

uint8_t door_lock_get_green_led(void)
{
    return g_lock.green_led;
}

uint8_t door_lock_get_red_led(void)
{
    return g_lock.red_led;
}

uint8_t door_lock_get_relay(void)
{
    return g_lock.relay;
}

door_lock_state_t door_lock_get_state(void)
{
    return g_lock.state;
}

uint8_t door_lock_get_buffer_len(void)
{
    return g_lock.buffer_len;
}

char door_lock_get_last_event(void)
{
    return g_lock.last_event;
}
