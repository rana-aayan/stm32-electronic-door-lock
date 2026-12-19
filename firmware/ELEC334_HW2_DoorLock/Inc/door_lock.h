#ifndef DOOR_LOCK_H
#define DOOR_LOCK_H

#include <stdint.h>

#define DOOR_LOCK_CODE_LEN      4U
#define DOOR_LOCK_DEBOUNCE_MS   20U
#define DOOR_LOCK_UNLOCK_MS     5000U
#define DOOR_LOCK_ERROR_MS      2000U

/* Chosen 4-digit passcode with a leading zero */
#define DOOR_LOCK_PASSCODE      "0548"

typedef enum {
    STATE_IDLE = 0,
    STATE_UNLOCKED,
    STATE_ERROR
} door_lock_state_t;

void door_lock_init(void);
void door_lock_update(char raw_key, uint32_t now_ms);

uint8_t door_lock_get_green_led(void);
uint8_t door_lock_get_red_led(void);
uint8_t door_lock_get_relay(void);
door_lock_state_t door_lock_get_state(void);
uint8_t door_lock_get_buffer_len(void);
char door_lock_get_last_event(void);

#endif /* DOOR_LOCK_H */
