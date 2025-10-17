#ifndef TIQIAA_DRIVER_H
#define TIQIAA_DRIVER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Device identification */
#define TIQIAA_VENDOR_ID  0x10C4
#define TIQIAA_PRODUCT_ID 0x8468

/* Error codes */
typedef enum {
    TIQIAA_SUCCESS = 0,
    TIQIAA_ERROR_NOT_FOUND = -1,
    TIQIAA_ERROR_INIT_FAILED = -2,
    TIQIAA_ERROR_COMM_FAILED = -3,
    TIQIAA_ERROR_INVALID_PARAM = -4,
    TIQIAA_ERROR_TIMEOUT = -5,
    TIQIAA_ERROR_BUFFER_OVERFLOW = -6
} tiqiaa_error_t;

/* IR signal structure */
typedef struct {
    uint32_t *pulses;      /* Array of pulse durations in microseconds */
    bool *states;          /* Array of pulse states (true=high, false=low) */
    uint32_t count;        /* Number of pulses */
    uint32_t frequency;    /* Carrier frequency in Hz */
} tiqiaa_ir_signal_t;

/* Device handle (opaque) */
typedef struct tiqiaa_device tiqiaa_device_t;

/* Callback for received IR signals */
typedef void (*tiqiaa_receive_callback_t)(const tiqiaa_ir_signal_t *signal, void *user_data);

/* Device management */
tiqiaa_device_t* tiqiaa_open(void);
void tiqiaa_close(tiqiaa_device_t *dev);
bool tiqiaa_is_connected(tiqiaa_device_t *dev);

/* IR transmission */
tiqiaa_error_t tiqiaa_send_ir(tiqiaa_device_t *dev, const tiqiaa_ir_signal_t *signal);

/* IR reception */
tiqiaa_error_t tiqiaa_start_capture(tiqiaa_device_t *dev, tiqiaa_receive_callback_t callback, void *user_data);
tiqiaa_error_t tiqiaa_stop_capture(tiqiaa_device_t *dev);

/* Utility functions */
const char* tiqiaa_error_string(tiqiaa_error_t error);
void tiqiaa_free_signal(tiqiaa_ir_signal_t *signal);

/* Signal creation helpers */
tiqiaa_ir_signal_t* tiqiaa_create_signal(uint32_t frequency, uint32_t pulse_count);
tiqiaa_error_t tiqiaa_add_pulse(tiqiaa_ir_signal_t *signal, uint32_t duration, bool high);

#ifdef __cplusplus
}
#endif

#endif /* TIQIAA_DRIVER_H */