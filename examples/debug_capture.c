#include "tiqiaa_driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>

static volatile bool running = true;
static int ir_signal_count = 0;

void signal_handler(int sig) {
    printf("\nReceived signal %d, shutting down...\n", sig);
    running = false;
}

void ir_receive_callback(const tiqiaa_ir_signal_t *ir_signal, void *user_data) {
    (void)user_data; /* Unused parameter */
    ir_signal_count++;
    printf("\n=== IR Signal #%d ===\n", ir_signal_count);
    printf("Frequency: %u Hz\n", ir_signal->frequency);
    printf("Pulse count: %u\n", ir_signal->count);
    
    /* Print all pulses for debugging */
    printf("All pulses (µs):\n");
    for (uint32_t i = 0; i < ir_signal->count; i++) {
        if (i % 8 == 0) printf("  ");
        printf("%7u ", ir_signal->pulses[i]);
        if ((i + 1) % 8 == 0) printf("\n");
    }
    if (ir_signal->count % 8 != 0) printf("\n");
    
    /* Analyze pulse pattern */
    if (ir_signal->count >= 4) {
        uint32_t start_burst = ir_signal->pulses[0];
        uint32_t start_space = ir_signal->pulses[1];
        
        printf("\nPattern Analysis:\n");
        printf("  Start burst: %u µs\n", start_burst);
        printf("  Start space: %u µs\n", start_space);
        
        if (start_burst > 8000 && start_burst < 10000 && 
            start_space > 4000 && start_space < 5000) {
            printf("  Protocol: Likely NEC\n");
        } else if (start_burst > 2000 && start_burst < 3000) {
            printf("  Protocol: Likely RC5/RC6\n");
        } else {
            printf("  Protocol: Unknown/Custom\n");
        }
        
        /* Calculate total signal duration */
        uint32_t total_duration = 0;
        for (uint32_t i = 0; i < ir_signal->count; i++) {
            total_duration += ir_signal->pulses[i];
        }
        printf("  Total duration: %u µs (%.1f ms)\n", total_duration, total_duration / 1000.0);
    }
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv; /* Unused parameters */
    tiqiaa_device_t *device;
    tiqiaa_error_t result;

    printf("Tiqiaa IR Debug Capture\n");
    printf("=======================\n");
    printf("This version shows detailed IR signal data\n");
    printf("Press Ctrl+C to stop capturing\n\n");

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
    printf("Starting IR capture...\n");
    printf("Point your remote at the device and press buttons\n\n");

    /* Start capturing */
    result = tiqiaa_start_capture(device, ir_receive_callback, NULL);
    if (result != TIQIAA_SUCCESS) {
        fprintf(stderr, "Failed to start capture: %s\n", tiqiaa_error_string(result));
        tiqiaa_close(device);
        return 1;
    }

    /* Main loop - just wait for signals */
    while (running) {
        sleep(1);
        if (ir_signal_count == 0) {
            printf(".");
            fflush(stdout);
        }
    }

    printf("\nStopping capture...\n");
    
    /* Stop capturing */
    result = tiqiaa_stop_capture(device);
    if (result != TIQIAA_SUCCESS) {
        fprintf(stderr, "Warning: Failed to stop capture cleanly: %s\n", 
                tiqiaa_error_string(result));
    }

    /* Cleanup */
    tiqiaa_close(device);

    printf("Captured %d IR signals total.\n", ir_signal_count);
    printf("Done.\n");
    return 0;
}