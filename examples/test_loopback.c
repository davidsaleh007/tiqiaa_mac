#include "tiqiaa_driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>

static volatile bool running = true;
static tiqiaa_ir_signal_t captured_signal = {0};
static bool signal_captured = false;

void signal_handler(int sig) {
    printf("\nReceived signal %d, shutting down...\n", sig);
    running = false;
}

void ir_receive_callback(const tiqiaa_ir_signal_t *ir_signal, void *user_data) {
    (void)user_data;
    
    if (!signal_captured) {
        printf("\n✓ Signal captured! Pulse count: %u\n", ir_signal->count);
        
        /* Copy the signal for replay */
        captured_signal.frequency = ir_signal->frequency;
        captured_signal.count = ir_signal->count;
        captured_signal.pulses = malloc(ir_signal->count * sizeof(uint32_t));
        
        if (captured_signal.pulses) {
            memcpy(captured_signal.pulses, ir_signal->pulses, 
                   ir_signal->count * sizeof(uint32_t));
            signal_captured = true;
            printf("Signal copied for immediate replay!\n");
        }
    }
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    tiqiaa_device_t *device;
    tiqiaa_error_t result;

    printf("Tiqiaa Loopback Test\n");
    printf("====================\n");
    printf("1. Capture a signal from your remote\n");
    printf("2. Immediately replay it back\n");
    printf("Press Ctrl+C to quit\n\n");

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    /* Open device */
    printf("Opening device...\n");
    device = tiqiaa_open();
    if (!device) {
        fprintf(stderr, "Failed to open device\n");
        return 1;
    }

    printf("Starting capture mode...\n");
    printf("Press a button on your AC remote:\n");

    /* Start capturing */
    result = tiqiaa_start_capture(device, ir_receive_callback, NULL);
    if (result != TIQIAA_SUCCESS) {
        fprintf(stderr, "Failed to start capture: %s\n", tiqiaa_error_string(result));
        tiqiaa_close(device);
        return 1;
    }

    /* Wait for signal capture */
    while (running && !signal_captured) {
        sleep(1);
        printf(".");
        fflush(stdout);
    }

    if (signal_captured) {
        printf("\n\nStopping capture...\n");
        tiqiaa_stop_capture(device);
        
        printf("Waiting 3 seconds, then replaying the captured signal...\n");
        sleep(3);
        
        printf("Sending captured signal back to AC...\n");
        result = tiqiaa_send_ir(device, &captured_signal);
        
        if (result == TIQIAA_SUCCESS) {
            printf("✓ Signal replayed successfully!\n");
            printf("Check if your AC responded to its own signal.\n");
        } else {
            printf("✗ Failed to replay signal: %s\n", tiqiaa_error_string(result));
        }
        
        free(captured_signal.pulses);
    }

    tiqiaa_close(device);
    printf("Done.\n");
    return 0;
}