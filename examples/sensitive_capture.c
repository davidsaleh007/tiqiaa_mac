#include "tiqiaa_driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>

static volatile bool running = true;
static int signal_count = 0;

void signal_handler(int sig) {
    printf("\nReceived signal %d, shutting down...\n", sig);
    running = false;
}

void ir_receive_callback(const tiqiaa_ir_signal_t *ir_signal, void *user_data) {
    (void)user_data;
    signal_count++;
    
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    
    printf("\n=== IR Signal #%d at %02d:%02d:%02d ===\n", 
           signal_count, tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec);
    printf("Frequency: %u Hz\n", ir_signal->frequency);
    printf("Pulse count: %u\n", ir_signal->count);
    
    if (ir_signal->count > 0) {
        printf("First pulse: %u µs\n", ir_signal->pulses[0]);
        
        /* Calculate total signal duration */
        uint32_t total_duration = 0;
        for (uint32_t i = 0; i < ir_signal->count; i++) {
            total_duration += ir_signal->pulses[i];
        }
        printf("Total duration: %u µs (%.1f ms)\n", total_duration, total_duration / 1000.0);
        
        /* Quick protocol detection */
        if (ir_signal->count >= 2) {
            uint32_t first_pulse = ir_signal->pulses[0];
            uint32_t second_pulse = ir_signal->pulses[1];
            
            if (first_pulse > 8000 && first_pulse < 10000 && second_pulse > 4000 && second_pulse < 5000) {
                printf("Protocol: NEC-like (9ms + 4.5ms start)\n");
            } else if (first_pulse > 2000 && first_pulse < 4000) {
                printf("Protocol: RC5/RC6-like\n");
            } else if (first_pulse > 500 && first_pulse < 1000) {
                printf("Protocol: Sony SIRC-like\n");
            } else {
                printf("Protocol: Unknown (first: %uµs, second: %uµs)\n", first_pulse, second_pulse);
            }
        }
        
        /* Show pulse pattern summary */
        printf("Pulse pattern: ");
        for (uint32_t i = 0; i < ir_signal->count && i < 6; i++) {
            printf("%u ", ir_signal->pulses[i]);
        }
        if (ir_signal->count > 6) printf("...");
        printf("\n");
    }
    
    printf("---\n");
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    tiqiaa_device_t *device;
    tiqiaa_error_t result;

    printf("Tiqiaa Sensitive IR Capture\n");
    printf("===========================\n");
    printf("Enhanced sensitivity for testing all remote buttons\n");
    printf("Press Ctrl+C to stop\n\n");

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    printf("Opening device...\n");
    device = tiqiaa_open();
    if (!device) {
        fprintf(stderr, "Failed to open device\n");
        return 1;
    }

    printf("Starting sensitive capture...\n");
    printf("Try these buttons one by one:\n");
    printf("1. Power button (working)\n");
    printf("2. Temperature UP\n");
    printf("3. Temperature DOWN\n");
    printf("4. Any other buttons\n\n");

    result = tiqiaa_start_capture(device, ir_receive_callback, NULL);
    if (result != TIQIAA_SUCCESS) {
        fprintf(stderr, "Failed to start capture: %s\n", tiqiaa_error_string(result));
        tiqiaa_close(device);
        return 1;
    }

    /* Give instructions during capture */
    int instruction_counter = 0;
    while (running) {
        sleep(1);
        instruction_counter++;
        
        if (signal_count == 0 && instruction_counter % 10 == 0) {
            printf("No signals yet - try pressing buttons closer to the device\n");
        } else if (instruction_counter % 5 == 0) {
            printf(".");
            fflush(stdout);
        }
    }

    printf("\nStopping capture...\n");
    tiqiaa_stop_capture(device);
    tiqiaa_close(device);

    printf("Session summary:\n");
    printf("- Total signals captured: %d\n", signal_count);
    if (signal_count == 0) {
        printf("- No signals detected. Try:\n");
        printf("  * Moving remote closer to device\n");
        printf("  * Pressing buttons longer/harder\n");
        printf("  * Checking remote battery\n");
    }
    printf("Done.\n");
    return 0;
}