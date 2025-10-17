#include "tiqiaa_driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>

static volatile bool running = true;

void signal_handler(int sig) {
    printf("\nReceived signal %d, shutting down...\n", sig);
    running = false;
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv; /* Unused parameters */
    tiqiaa_device_t *device;
    tiqiaa_ir_signal_t *ir_signal;
    tiqiaa_error_t result;

    printf("Tiqiaa IR Transmitter Example\n");
    printf("=============================\n");

    /* Setup signal handler for graceful shutdown */
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    /* Open device */
    printf("Opening Tiqiaa device...\n");
    device = tiqiaa_open();
    if (!device) {
        fprintf(stderr, "Failed to open Tiqiaa device\n");
        return 1;
    }

    printf("Device opened successfully\n");

    /* Create a simple NEC-style IR signal (power button example) */
    ir_signal = tiqiaa_create_signal(38000, 68); /* 38kHz, 68 pulses for NEC */
    if (!ir_signal) {
        fprintf(stderr, "Failed to create IR signal\n");
        tiqiaa_close(device);
        return 1;
    }

    /* NEC protocol: 9ms burst, 4.5ms space, then 32 bits of data */
    /* Each bit: 562.5µs burst + 562.5µs space (0) or 1687.5µs space (1) */
    
    printf("Creating NEC IR signal...\n");
    
    /* Start burst (9ms) */
    tiqiaa_add_pulse(ir_signal, 9000, true);
    /* Start space (4.5ms) */
    tiqiaa_add_pulse(ir_signal, 4500, false);
    
    /* Example: Send address 0x00 and command 0x12 (power on for some devices) */
    uint32_t data = 0x12ED00FF; /* Address 0x00, Command 0x12, with complements */
    
    for (int i = 0; i < 32; i++) {
        /* 562.5µs burst for every bit */
        tiqiaa_add_pulse(ir_signal, 563, true);
        
        /* Space duration depends on bit value */
        if (data & (1 << i)) {
            tiqiaa_add_pulse(ir_signal, 1688, false); /* '1' bit */
        } else {
            tiqiaa_add_pulse(ir_signal, 563, false);  /* '0' bit */
        }
    }
    
    /* Final burst */
    tiqiaa_add_pulse(ir_signal, 563, true);

    printf("Sending IR signal...\n");
    result = tiqiaa_send_ir(device, ir_signal);
    
    if (result == TIQIAA_SUCCESS) {
        printf("IR signal sent successfully!\n");
    } else {
        fprintf(stderr, "Failed to send IR signal: %s\n", tiqiaa_error_string(result));
    }

    /* Cleanup */
    tiqiaa_free_signal(ir_signal);
    tiqiaa_close(device);

    printf("Done.\n");
    return (result == TIQIAA_SUCCESS) ? 0 : 1;
}