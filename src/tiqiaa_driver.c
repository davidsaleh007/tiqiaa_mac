#include "tiqiaa_driver.h"
#include "usb_comm.h"
#include "ir_protocol.h"
#include "platform_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

struct tiqiaa_device {
    libusb_device_handle *usb_handle;
    struct libusb_endpoint_descriptor ep_in;
    struct libusb_endpoint_descriptor ep_out;
    uint8_t device_state;
    bool is_capturing;
    platform_thread_t *capture_thread;
    platform_mutex_t *state_mutex;
    tiqiaa_receive_callback_t receive_callback;
    void *callback_user_data;
};

static volatile bool capture_active = false;
static void* capture_thread_func(void* arg);
static tiqiaa_error_t set_device_mode(tiqiaa_device_t *dev, uint8_t mode);

tiqiaa_device_t* tiqiaa_open(void) {
    tiqiaa_device_t *dev = calloc(1, sizeof(tiqiaa_device_t));
    if (!dev) {
        return NULL;
    }

    /* Initialize platform utilities */
    if (platform_init() != 0) {
        free(dev);
        return NULL;
    }

    /* Create state mutex */
    dev->state_mutex = platform_mutex_create();
    if (!dev->state_mutex) {
        free(dev);
        platform_cleanup();
        return NULL;
    }

    /* Initialize USB communication */
    if (usb_init_device(&dev->usb_handle, &dev->ep_in, &dev->ep_out) != 0) {
        platform_mutex_destroy(dev->state_mutex);
        free(dev);
        platform_cleanup();
        return NULL;
    }

    /* Set device to idle mode */
    if (set_device_mode(dev, CMD_IDLE_MODE) != TIQIAA_SUCCESS) {
        tiqiaa_close(dev);
        return NULL;
    }

    dev->device_state = STATE_IDLE;
    return dev;
}

void tiqiaa_close(tiqiaa_device_t *dev) {
    if (!dev) {
        return;
    }

    /* Stop capture if running */
    if (dev->is_capturing) {
        tiqiaa_stop_capture(dev);
    }

    /* Set device to idle mode */
    set_device_mode(dev, CMD_IDLE_MODE);

    /* Cleanup USB */
    if (dev->usb_handle) {
        usb_cleanup_device(dev->usb_handle);
    }

    /* Cleanup platform resources */
    if (dev->state_mutex) {
        platform_mutex_destroy(dev->state_mutex);
    }

    platform_cleanup();
    free(dev);
}

bool tiqiaa_is_connected(tiqiaa_device_t *dev) {
    return dev && dev->usb_handle;
}

tiqiaa_error_t tiqiaa_send_ir(tiqiaa_device_t *dev, const tiqiaa_ir_signal_t *signal) {
    if (!dev || !signal || !signal->pulses || signal->count == 0) {
        return TIQIAA_ERROR_INVALID_PARAM;
    }

    platform_mutex_lock(dev->state_mutex);

    /* Set device to send mode */
    tiqiaa_error_t result = set_device_mode(dev, CMD_SEND_MODE);
    if (result != TIQIAA_SUCCESS) {
        platform_mutex_unlock(dev->state_mutex);
        return result;
    }

    /* Encode IR signal - increased buffer for long AC signals */
    uint8_t ir_buffer[512];
    int encoded_size = ir_encode_pulses(signal, ir_buffer, sizeof(ir_buffer));
    printf("DEBUG: Signal pulses=%u, encoded_size=%d, buffer_size=%zu\n", 
           signal->count, encoded_size, sizeof(ir_buffer));
    if (encoded_size < 0) {
        platform_mutex_unlock(dev->state_mutex);
        return TIQIAA_ERROR_BUFFER_OVERFLOW;
    }

    /* Find frequency ID */
    uint8_t freq_id = ir_find_frequency_id(signal->frequency);
    uint8_t cmd_id = usb_get_next_cmd_id();

    /* Send IR data */
    if (usb_send_ir_data(dev->usb_handle, &dev->ep_out, freq_id, 
                        ir_buffer, encoded_size, cmd_id) != 0) {
        platform_mutex_unlock(dev->state_mutex);
        return TIQIAA_ERROR_COMM_FAILED;
    }

    /* Wait for response */
    uint8_t response_buffer[64];
    int response_size = usb_receive_response(dev->usb_handle, &dev->ep_in,
                                           response_buffer, sizeof(response_buffer), 1000);

    /* Set back to idle mode */
    set_device_mode(dev, CMD_IDLE_MODE);
    
    platform_mutex_unlock(dev->state_mutex);
    
    return (response_size >= 0) ? TIQIAA_SUCCESS : TIQIAA_ERROR_COMM_FAILED;
}

tiqiaa_error_t tiqiaa_start_capture(tiqiaa_device_t *dev, tiqiaa_receive_callback_t callback, void *user_data) {
    if (!dev || !callback) {
        return TIQIAA_ERROR_INVALID_PARAM;
    }

    platform_mutex_lock(dev->state_mutex);

    if (dev->is_capturing) {
        platform_mutex_unlock(dev->state_mutex);
        return TIQIAA_ERROR_INVALID_PARAM;
    }

    /* Set device to receive mode */
    tiqiaa_error_t result = set_device_mode(dev, CMD_RECV_MODE);
    if (result != TIQIAA_SUCCESS) {
        platform_mutex_unlock(dev->state_mutex);
        return result;
    }

    dev->receive_callback = callback;
    dev->callback_user_data = user_data;
    dev->is_capturing = true;
    capture_active = true;

    /* Start capture thread */
    dev->capture_thread = platform_thread_create(capture_thread_func, dev);
    if (!dev->capture_thread) {
        dev->is_capturing = false;
        capture_active = false;
        set_device_mode(dev, CMD_IDLE_MODE);
        platform_mutex_unlock(dev->state_mutex);
        return TIQIAA_ERROR_INIT_FAILED;
    }

    platform_mutex_unlock(dev->state_mutex);
    return TIQIAA_SUCCESS;
}

tiqiaa_error_t tiqiaa_stop_capture(tiqiaa_device_t *dev) {
    if (!dev || !dev->is_capturing) {
        return TIQIAA_ERROR_INVALID_PARAM;
    }

    platform_mutex_lock(dev->state_mutex);

    capture_active = false;
    dev->is_capturing = false;

    /* Wait for capture thread to finish */
    if (dev->capture_thread) {
        platform_thread_join(dev->capture_thread);
        platform_thread_destroy(dev->capture_thread);
        dev->capture_thread = NULL;
    }

    /* Set device back to idle mode */
    set_device_mode(dev, CMD_IDLE_MODE);

    platform_mutex_unlock(dev->state_mutex);
    return TIQIAA_SUCCESS;
}

static void* capture_thread_func(void* arg) {
    tiqiaa_device_t *dev = (tiqiaa_device_t*)arg;
    uint8_t receive_buffer[1024];
    
    while (capture_active) {
        int received = usb_receive_response(dev->usb_handle, &dev->ep_in,
                                          receive_buffer, sizeof(receive_buffer), 50);
        
        if (received > 0) {
            /* Debug: Print more of the raw USB data */
            printf("DEBUG: Received %d bytes: ", received);
            for (int i = 0; i < received && i < 32; i++) {
                printf("%02X ", receive_buffer[i]);
            }
            if (received > 32) printf("...");
            printf("\n");
            
            /* Handle different packet sizes - some buttons might send shorter packets */
            if (received < 7) {
                printf("DEBUG: Short packet - might be partial signal or noise\n");
                continue; /* Skip processing but continue listening */
            }
            
            /* Print last 16 bytes to see the end */
            if (received > 16) {
                printf("DEBUG: Last bytes: ");
                int start_idx = (received > 16) ? received - 16 : 0;
                for (int i = start_idx; i < received; i++) {
                    printf("%02X ", receive_buffer[i]);
                }
                printf("\n");
            }
            
            /* Check for valid IR data packet with correct header */
            if (received >= 7) { /* Need at least: ST(2) + cmd_id(1) + cmd_type(1) + freq_id(1) + data + EN(2) */
                uint16_t start_sign = *(uint16_t*)receive_buffer;
                
                printf("DEBUG: Start=0x%04X (expected 0x%04X)\n", start_sign, PACK_START_SIGN);
                
                /* Look for end signature in the data */
                bool found_end = false;
                int end_pos = -1;
                for (int i = 6; i < received - 1; i++) {
                    uint16_t potential_end = *(uint16_t*)(receive_buffer + i);
                    if (potential_end == PACK_END_SIGN) {
                        found_end = true;
                        end_pos = i;
                        printf("DEBUG: Found end signature at position %d\n", i);
                        break;
                    }
                }
                
                if (!found_end) {
                    printf("DEBUG: No valid end signature found. Last 2 bytes: 0x%04X (expected 0x%04X)\n", 
                           *(uint16_t*)(receive_buffer + received - 2), PACK_END_SIGN);
                }
                
                if (start_sign == PACK_START_SIGN) {
                    uint8_t cmd_type = receive_buffer[3];
                    printf("DEBUG: Command type = 0x%02X ('%c')\n", cmd_type, cmd_type);
                    
                    if (cmd_type == CMD_DATA) { /* 'D' command = IR data */
                        /* Extract IR frequency ID from packet */
                        uint8_t ir_freq_id = receive_buffer[4];
                        printf("DEBUG: Frequency ID = %d\n", ir_freq_id);
                        
                        uint32_t frequency = (ir_freq_id < IR_FREQ_TABLE_SIZE) ? 
                                           ir_frequency_table[ir_freq_id] : 38000;
                        
                        /* Determine IR data size */
                        int ir_data_size;
                        if (found_end) {
                            ir_data_size = end_pos - 5; /* From offset 5 to end signature */
                        } else {
                            /* Try without strict end signature requirement */
                            ir_data_size = received - 7; /* Assume 2-byte trailer */
                        }
                        
                        printf("DEBUG: IR data size = %d bytes\n", ir_data_size);
                        
                        if (ir_data_size > 0) {
                            tiqiaa_ir_signal_t signal = {0};
                            signal.frequency = frequency;
                            
                            /* Print first few bytes of IR data */
                            printf("DEBUG: IR data: ");
                            for (int i = 0; i < ir_data_size && i < 16; i++) {
                                printf("%02X ", receive_buffer[5 + i]);
                            }
                            printf("\n");
                            
                            if (ir_decode_pulses(receive_buffer + 5, ir_data_size, &signal) > 0) {
                                /* Call user callback */
                                if (dev->receive_callback) {
                                    dev->receive_callback(&signal, dev->callback_user_data);
                                }
                                
                                /* Free signal memory */
                                tiqiaa_free_signal(&signal);
                            } else {
                                printf("DEBUG: Failed to decode IR pulses\n");
                            }
                        }
                    }
                } else {
                    printf("DEBUG: Invalid start signature\n");
                }
            }
        }
        
        /* Smaller delay for better responsiveness to fast button presses */
        platform_sleep_ms(1);
    }
    
    return NULL;
}

static tiqiaa_error_t set_device_mode(tiqiaa_device_t *dev, uint8_t mode) {
    uint8_t cmd_id = usb_get_next_cmd_id();
    
    if (usb_send_command(dev->usb_handle, &dev->ep_out, mode, cmd_id) != 0) {
        return TIQIAA_ERROR_COMM_FAILED;
    }

    /* Wait for command response */
    uint8_t response_buffer[64];
    int response_size = usb_receive_response(dev->usb_handle, &dev->ep_in,
                                           response_buffer, sizeof(response_buffer), 500);
    
    return (response_size >= 0) ? TIQIAA_SUCCESS : TIQIAA_ERROR_TIMEOUT;
}

const char* tiqiaa_error_string(tiqiaa_error_t error) {
    switch (error) {
        case TIQIAA_SUCCESS:
            return "Success";
        case TIQIAA_ERROR_NOT_FOUND:
            return "Device not found";
        case TIQIAA_ERROR_INIT_FAILED:
            return "Initialization failed";
        case TIQIAA_ERROR_COMM_FAILED:
            return "Communication failed";
        case TIQIAA_ERROR_INVALID_PARAM:
            return "Invalid parameter";
        case TIQIAA_ERROR_TIMEOUT:
            return "Operation timeout";
        case TIQIAA_ERROR_BUFFER_OVERFLOW:
            return "Buffer overflow";
        default:
            return "Unknown error";
    }
}

void tiqiaa_free_signal(tiqiaa_ir_signal_t *signal) {
    if (signal) {
        if (signal->pulses) {
            free(signal->pulses);
            signal->pulses = NULL;
        }
        if (signal->states) {
            free(signal->states);
            signal->states = NULL;
        }
        signal->count = 0;
    }
}

tiqiaa_ir_signal_t* tiqiaa_create_signal(uint32_t frequency, uint32_t pulse_count) {
    tiqiaa_ir_signal_t *signal = malloc(sizeof(tiqiaa_ir_signal_t));
    if (!signal) {
        return NULL;
    }

    signal->pulses = malloc(pulse_count * sizeof(uint32_t));
    signal->states = malloc(pulse_count * sizeof(bool));
    if (!signal->pulses || !signal->states) {
        free(signal->pulses);
        free(signal->states);
        free(signal);
        return NULL;
    }

    signal->frequency = frequency;
    signal->count = 0; /* Will be filled by tiqiaa_add_pulse */
    return signal;
}

tiqiaa_error_t tiqiaa_add_pulse(tiqiaa_ir_signal_t *signal, uint32_t duration, bool high) {
    if (!signal || !signal->pulses || !signal->states) {
        return TIQIAA_ERROR_INVALID_PARAM;
    }

    /* Store both pulse duration and state */
    signal->pulses[signal->count] = duration;
    signal->states[signal->count] = high;
    signal->count++;
    return TIQIAA_SUCCESS;
}