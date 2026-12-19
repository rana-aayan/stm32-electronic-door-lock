#include <stdio.h>
#include <stdint.h>
#include "door_lock.h"

/* Simulation harness state */
static uint32_t g_sim_ms = 0U;
static char g_prev_raw = '\0';
static door_lock_state_t g_prev_state = STATE_IDLE;
static uint8_t g_prev_buf = 0U;
static uint8_t g_prev_green = 0U;
static uint8_t g_prev_red = 0U;
static uint8_t g_prev_relay = 0U;

static int g_pass_count = 0;
static int g_fail_count = 0;

static const char *state_to_str(door_lock_state_t st)
{
    switch (st) {
        case STATE_IDLE:     return "IDLE    ";
        case STATE_UNLOCKED: return "UNLOCKED";
        case STATE_ERROR:    return "ERROR   ";
        default:             return "UNKNOWN ";
    }
}

static char printable_key(char c)
{
    return (c == '\0') ? '-' : c;
}

static void print_trace_line(char raw_key, char ev, const char *note)
{
    printf("  [t=%06u ms] raw=%c | ev=%c | state=%s | buf=%u | G=%u R=%u RELAY=%u",
           (unsigned)g_sim_ms,
           printable_key(raw_key),
           printable_key(ev),
           state_to_str(door_lock_get_state()),
           (unsigned)door_lock_get_buffer_len(),
           (unsigned)door_lock_get_green_led(),
           (unsigned)door_lock_get_red_led(),
           (unsigned)door_lock_get_relay());
    if (note != NULL) {
        printf("  <%s>", note);
    }
    printf("\n");
}

static void sim_reset(void)
{
    g_sim_ms = 0U;
    door_lock_init();
    g_prev_raw = '\0';
    g_prev_state = door_lock_get_state();
    g_prev_buf = door_lock_get_buffer_len();
    g_prev_green = door_lock_get_green_led();
    g_prev_red = door_lock_get_red_led();
    g_prev_relay = door_lock_get_relay();
}

/* Advance simulated time by 1 ms and log any meaningful signal or state change */
static void sim_tick(char raw_key, const char *force_note)
{
    char ev;
    door_lock_state_t st;
    uint8_t buf, g, r, rel;
    int changed;

    door_lock_update(raw_key, g_sim_ms);

    ev  = door_lock_get_last_event();
    st  = door_lock_get_state();
    buf = door_lock_get_buffer_len();
    g   = door_lock_get_green_led();
    r   = door_lock_get_red_led();
    rel = door_lock_get_relay();

    changed = (raw_key != g_prev_raw) || (ev != '\0') ||
              (st != g_prev_state)    || (buf != g_prev_buf) ||
              (g != g_prev_green)     || (r != g_prev_red) ||
              (rel != g_prev_relay);

    if (changed || (force_note != NULL)) {
        print_trace_line(raw_key, ev, force_note);
    }

    g_prev_raw = raw_key;
    g_prev_state = st;
    g_prev_buf = buf;
    g_prev_green = g;
    g_prev_red = r;
    g_prev_relay = rel;

    g_sim_ms++;
}

static void sim_hold(char raw_key, uint32_t duration_ms)
{
    uint32_t i;

    for (i = 0U; i < duration_ms; i++) {
        sim_tick(raw_key, NULL);
    }
}

/* Clean physical keypress: 25 ms stable press + 25 ms stable release */
static void sim_press_key(char key)
{
    sim_hold(key, 25U);
    sim_hold('\0', 25U);
}

static void sim_enter_keys(const char *keys)
{
    while (*keys != '\0') {
        sim_press_key(*keys);
        keys++;
    }
}

static void report_result(const char *test_id, int ok, const char *detail)
{
    if (ok) {
        g_pass_count++;
        printf("=> %s: PASS (%s)\n\n", test_id, detail);
    } else {
        g_fail_count++;
        printf("=> %s: FAIL (%s)\n\n", test_id, detail);
    }
}

/* T1: Power-up / reset -> both LEDs OFF, relay OFF, buffer empty */
static void test_t1_power_up(void)
{
    int ok = 1;

    printf("=== T1: Power-up / Reset ===\n");
    sim_reset();
    sim_tick('\0', "after door_lock_init()");
    sim_hold('\0', 10U);

    ok &= (door_lock_get_state() == STATE_IDLE);
    ok &= (door_lock_get_green_led() == 0U);
    ok &= (door_lock_get_red_led() == 0U);
    ok &= (door_lock_get_relay() == 0U);
    ok &= (door_lock_get_buffer_len() == 0U);

    report_result("T1", ok, "IDLE, Green=0, Red=0, Relay=0, buf=0");
}

/* T2: Correct 4-digit code (0548) + # -> Green & Relay ON for 5000 ms, then OFF */
static void test_t2_correct_code(void)
{
    int ok = 1;
    uint32_t t_unlock_start;
    uint32_t i;

    printf("=== T2: Correct 4-Digit Code (0548 + #) ===\n");
    sim_reset();
    sim_hold('\0', 5U);
    sim_enter_keys("0548");

    ok &= (door_lock_get_buffer_len() == 4U);
    ok &= (door_lock_get_state() == STATE_IDLE);

    /* Press '#' and stop at the exact tick where STATE_UNLOCKED begins */
    t_unlock_start = 0U;
    for (i = 0U; i < 25U; i++) {
        uint32_t cur_t = g_sim_ms;
        sim_tick('#', NULL);
        if ((t_unlock_start == 0U) && (door_lock_get_state() == STATE_UNLOCKED)) {
            t_unlock_start = cur_t;
        }
    }

    ok &= (t_unlock_start > 0U);
    ok &= (door_lock_get_state() == STATE_UNLOCKED);
    ok &= (door_lock_get_green_led() == 1U);
    ok &= (door_lock_get_red_led() == 0U);
    ok &= (door_lock_get_relay() == 1U);

    /* Verify outputs remain ON across the entire 5000 ms window up to +4999 ms */
    while (g_sim_ms < (t_unlock_start + DOOR_LOCK_UNLOCK_MS)) {
        const char *note = (g_sim_ms == (t_unlock_start + DOOR_LOCK_UNLOCK_MS - 1U))
                               ? "t_unlock + 4999 ms (last active ms)"
                               : NULL;
        sim_tick('\0', note);
        ok &= (door_lock_get_state() == STATE_UNLOCKED);
        ok &= (door_lock_get_green_led() == 1U);
        ok &= (door_lock_get_red_led() == 0U);
        ok &= (door_lock_get_relay() == 1U);
    }

    /* At exact t_unlock + 5000 ms, lock must return to IDLE with outputs OFF */
    sim_tick('\0', "t_unlock + 5000 ms (expiry)");
    ok &= (door_lock_get_state() == STATE_IDLE);
    ok &= (door_lock_get_green_led() == 0U);
    ok &= (door_lock_get_red_led() == 0U);
    ok &= (door_lock_get_relay() == 0U);
    ok &= (door_lock_get_buffer_len() == 0U);

    report_result("T2", ok, "Green=1 & Relay=1 for exact 5000 ms, then OFF & cleared");
}

/* T3: Wrong 4-digit code + # -> Red ON for 2000 ms, Relay stays OFF */
static void test_t3_wrong_code(void)
{
    int ok = 1;
    uint32_t t_err_start = 0U;
    uint32_t i;

    printf("=== T3: Wrong 4-Digit Code (1234 + #) ===\n");
    sim_reset();
    sim_hold('\0', 5U);
    sim_enter_keys("1234");

    for (i = 0U; i < 25U; i++) {
        uint32_t cur_t = g_sim_ms;
        sim_tick('#', NULL);
        if ((t_err_start == 0U) && (door_lock_get_state() == STATE_ERROR)) {
            t_err_start = cur_t;
        }
    }

    ok &= (t_err_start > 0U);
    ok &= (door_lock_get_state() == STATE_ERROR);
    ok &= (door_lock_get_green_led() == 0U);
    ok &= (door_lock_get_red_led() == 1U);
    ok &= (door_lock_get_relay() == 0U);

    while (g_sim_ms < (t_err_start + DOOR_LOCK_ERROR_MS)) {
        const char *note = (g_sim_ms == (t_err_start + DOOR_LOCK_ERROR_MS - 1U))
                               ? "t_err + 1999 ms (last active ms)"
                               : NULL;
        sim_tick('\0', note);
        ok &= (door_lock_get_state() == STATE_ERROR);
        ok &= (door_lock_get_green_led() == 0U);
        ok &= (door_lock_get_red_led() == 1U);
        ok &= (door_lock_get_relay() == 0U);
    }

    sim_tick('\0', "t_err + 2000 ms (expiry)");
    ok &= (door_lock_get_state() == STATE_IDLE);
    ok &= (door_lock_get_green_led() == 0U);
    ok &= (door_lock_get_red_led() == 0U);
    ok &= (door_lock_get_relay() == 0U);
    ok &= (door_lock_get_buffer_len() == 0U);

    report_result("T3", ok, "Red=1 for exact 2000 ms, Relay=0 throughout");
}

/* T4: Early '#' after 1-3 digits -> same 2000 ms error behavior, Relay stays OFF */
static void test_t4_short_code(void)
{
    int ok = 1;
    uint32_t t_err_start = 0U;
    uint32_t i;

    printf("=== T4: Incomplete Code (05 + #) ===\n");
    sim_reset();
    sim_hold('\0', 5U);
    sim_enter_keys("05");
    ok &= (door_lock_get_buffer_len() == 2U);

    for (i = 0U; i < 25U; i++) {
        uint32_t cur_t = g_sim_ms;
        sim_tick('#', NULL);
        if ((t_err_start == 0U) && (door_lock_get_state() == STATE_ERROR)) {
            t_err_start = cur_t;
        }
    }

    ok &= (t_err_start > 0U);
    ok &= (door_lock_get_state() == STATE_ERROR);
    ok &= (door_lock_get_red_led() == 1U);
    ok &= (door_lock_get_relay() == 0U);

    while (g_sim_ms < (t_err_start + DOOR_LOCK_ERROR_MS)) {
        const char *note = (g_sim_ms == (t_err_start + DOOR_LOCK_ERROR_MS - 1U))
                               ? "t_err + 1999 ms (last active ms)"
                               : NULL;
        sim_tick('\0', note);
        ok &= (door_lock_get_state() == STATE_ERROR);
        ok &= (door_lock_get_red_led() == 1U);
        ok &= (door_lock_get_relay() == 0U);
    }

    sim_tick('\0', "t_err + 2000 ms (expiry)");
    ok &= (door_lock_get_state() == STATE_IDLE);
    ok &= (door_lock_get_red_led() == 0U);
    ok &= (door_lock_get_relay() == 0U);
    ok &= (door_lock_get_buffer_len() == 0U);

    report_result("T4", ok, "2-digit submission rejected with 2000 ms Red LED, Relay=0");
}

/* T5: Enter 6 digits (054899) + # -> 5th & 6th ignored, first 4 (0548) unlock */
static void test_t5_excess_digits(void)
{
    int ok = 1;

    printf("=== T5: Excess Digits (054899 + #) ===\n");
    sim_reset();
    sim_hold('\0', 5U);
    sim_enter_keys("0548");
    ok &= (door_lock_get_buffer_len() == 4U);

    sim_press_key('9');
    ok &= (door_lock_get_buffer_len() == 4U);
    sim_press_key('9');
    ok &= (door_lock_get_buffer_len() == 4U);

    sim_press_key('#');
    ok &= (door_lock_get_state() == STATE_UNLOCKED);
    ok &= (door_lock_get_green_led() == 1U);
    ok &= (door_lock_get_relay() == 1U);

    /* Wait out unlock window */
    sim_hold('\0', DOOR_LOCK_UNLOCK_MS);
    ok &= (door_lock_get_state() == STATE_IDLE);
    ok &= (door_lock_get_relay() == 0U);

    report_result("T5", ok, "5th/6th digits ignored; first 4 (0548) unlocked");
}

/* T6: Enter wrong digits, press '*', then enter 0548 + # -> unlocks */
static void test_t6_clear_key(void)
{
    int ok = 1;

    printf("=== T6: Clear Key (*) Recovery (991 * 0548 #) ===\n");
    sim_reset();
    sim_hold('\0', 5U);
    sim_enter_keys("991");
    ok &= (door_lock_get_buffer_len() == 3U);

    sim_press_key('*');
    ok &= (door_lock_get_buffer_len() == 0U);
    ok &= (door_lock_get_state() == STATE_IDLE);
    ok &= (door_lock_get_relay() == 0U);

    sim_enter_keys("0548#");
    ok &= (door_lock_get_state() == STATE_UNLOCKED);
    ok &= (door_lock_get_green_led() == 1U);
    ok &= (door_lock_get_relay() == 1U);

    sim_hold('\0', DOOR_LOCK_UNLOCK_MS);
    ok &= (door_lock_get_state() == STATE_IDLE);

    report_result("T6", ok, "'*' cleared buffer; subsequent 0548 + # unlocked");
}

/* T7: Bounce (< 20 ms) rejected AND 120 ms continuous hold generates only 1 digit */
static void test_t7_debounce_and_hold(void)
{
    int ok = 1;

    printf("=== T7: Contact Bounce (<20 ms) and 120 ms Key Hold ===\n");
    sim_reset();
    sim_hold('\0', 5U);

    /* 5 ms bounce pulse -> must be rejected */
    sim_hold('0', 5U);
    sim_hold('\0', 25U);
    ok &= (door_lock_get_buffer_len() == 0U);

    /* 15 ms bounce pulse -> must be rejected */
    sim_hold('0', 15U);
    sim_hold('\0', 25U);
    ok &= (door_lock_get_buffer_len() == 0U);

    /* 19 ms bounce pulse -> still < 20 ms, must be rejected */
    sim_hold('0', 19U);
    sim_hold('\0', 25U);
    ok &= (door_lock_get_buffer_len() == 0U);

    /* Hold '0' continuously for 120 ms -> must produce exactly ONE '0' */
    sim_hold('0', 120U);
    ok &= (door_lock_get_buffer_len() == 1U);

    /* Brief 10 ms release bounce followed by 40 ms hold -> must NOT re-trigger */
    sim_hold('\0', 10U);
    sim_hold('0', 40U);
    ok &= (door_lock_get_buffer_len() == 1U);

    /* Clean release >= 20 ms, then finish "548#" to confirm buffer holds single '0' */
    sim_hold('\0', 25U);
    sim_enter_keys("548#");
    ok &= (door_lock_get_state() == STATE_UNLOCKED);
    ok &= (door_lock_get_green_led() == 1U);
    ok &= (door_lock_get_relay() == 1U);

    report_result("T7", ok, "5/15/19 ms bounces rejected; 120 ms hold yielded 1 digit");
}

/* T8: Keys pressed during 5000 ms unlock and 2000 ms error windows are ignored */
static void test_t8_ignore_during_feedback(void)
{
    int ok = 1;
    uint32_t t_start = 0U;
    uint32_t i;

    printf("=== T8: Ignore Keys During Unlock (5000 ms) and Error (2000 ms) ===\n");
    sim_reset();
    sim_hold('\0', 5U);

    /* Part A: Enter unlock state and press keys during the 5000 ms window */
    sim_enter_keys("0548");
    for (i = 0U; i < 25U; i++) {
        uint32_t cur_t = g_sim_ms;
        sim_tick('#', NULL);
        if ((t_start == 0U) && (door_lock_get_state() == STATE_UNLOCKED)) {
            t_start = cur_t;
        }
    }
    sim_hold('\0', 25U);

    /* Press valid and control keys inside STATE_UNLOCKED */
    sim_enter_keys("9*#0");
    ok &= (door_lock_get_state() == STATE_UNLOCKED);
    ok &= (door_lock_get_green_led() == 1U);
    ok &= (door_lock_get_red_led() == 0U);
    ok &= (door_lock_get_relay() == 1U);

    /* Finish exact 5000 ms unlock window */
    while (g_sim_ms < (t_start + DOOR_LOCK_UNLOCK_MS)) {
        sim_tick('\0', NULL);
        ok &= (door_lock_get_state() == STATE_UNLOCKED);
        ok &= (door_lock_get_relay() == 1U);
    }
    sim_tick('\0', "unlock window expired");
    ok &= (door_lock_get_state() == STATE_IDLE);
    ok &= (door_lock_get_buffer_len() == 0U);
    ok &= (door_lock_get_relay() == 0U);

    /* Part B: Enter error state and press keys during the 2000 ms window */
    sim_hold('\0', 25U);
    sim_enter_keys("1111");
    t_start = 0U;
    for (i = 0U; i < 25U; i++) {
        uint32_t cur_t = g_sim_ms;
        sim_tick('#', NULL);
        if ((t_start == 0U) && (door_lock_get_state() == STATE_ERROR)) {
            t_start = cur_t;
        }
    }
    sim_hold('\0', 25U);

    /* Press digits and control keys inside STATE_ERROR */
    sim_enter_keys("05*#");
    ok &= (door_lock_get_state() == STATE_ERROR);
    ok &= (door_lock_get_green_led() == 0U);
    ok &= (door_lock_get_red_led() == 1U);
    ok &= (door_lock_get_relay() == 0U);

    /* Finish exact 2000 ms error window */
    while (g_sim_ms < (t_start + DOOR_LOCK_ERROR_MS)) {
        sim_tick('\0', NULL);
        ok &= (door_lock_get_state() == STATE_ERROR);
        ok &= (door_lock_get_relay() == 0U);
    }
    sim_tick('\0', "error window expired");
    ok &= (door_lock_get_state() == STATE_IDLE);
    ok &= (door_lock_get_buffer_len() == 0U);
    ok &= (door_lock_get_red_led() == 0U);
    ok &= (door_lock_get_relay() == 0U);

    report_result("T8", ok, "Keys ignored in both unlock (5000 ms) and error (2000 ms) states");
}

int main(void)
{
    printf("ELEC 334 HW2 - Path B Deterministic Firmware Test Harness\n");
    printf("Target logic: Src/door_lock.c | Passcode: %s | Debounce: %u ms\n\n",
           DOOR_LOCK_PASSCODE, (unsigned)DOOR_LOCK_DEBOUNCE_MS);

    test_t1_power_up();
    test_t2_correct_code();
    test_t3_wrong_code();
    test_t4_short_code();
    test_t5_excess_digits();
    test_t6_clear_key();
    test_t7_debounce_and_hold();
    test_t8_ignore_during_feedback();

    printf("============================================================\n");
    printf("SUMMARY: %d PASSED, %d FAILED (TOTAL %d)\n",
           g_pass_count, g_fail_count, g_pass_count + g_fail_count);
    printf("============================================================\n");

    return (g_fail_count == 0) ? 0 : 1;
}
