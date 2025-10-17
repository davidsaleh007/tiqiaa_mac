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
    (void)argc; (void)argv;
    tiqiaa_device_t *device;
    tiqiaa_ir_signal_t *ir_signal;
    tiqiaa_error_t result;

    printf("Tiqiaa IR Signal Replay\n");
    printf("=======================\n");
    printf("Sending captured AC remote signal\n\n");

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

    /* Create signal based on your captured data */
    /* Using the pattern from your last successful capture */
    uint32_t ac_signal_pulses[] = {
        2032, 336, 2032, 2032, 336, 544, 1616, 544,
        528, 544, 1616, 544, 1616, 544, 528, 544,
        528, 544, 1616, 544, 528, 544, 528, 544,
        1616, 544, 528, 544, 528, 544, 1616, 544,
        1616, 544, 528, 544, 1616, 544, 528, 544,
        1616, 544, 528, 544, 1616, 544, 1616, 544,
        1600, 544, 1616, 544, 1600, 544, 1616, 544,
        528, 544, 1616, 544, 528, 544, 528, 544,
        528, 544, 528, 544, 528, 544, 528, 544,
        528, 544, 1616, 544, 1600, 544, 528, 544,
        544, 544, 528, 544, 528, 544, 1616, 544,
        1616, 544, 528, 544, 528, 544, 1616, 544,
        1616, 544, 1616, 544, 1616, 544, 2032, 2032,
        1136, 2032, 2032, 336, 2032, 2032, 336, 544,
        1616, 544, 528, 544, 1616, 544, 1616, 544,
        528, 544, 528, 544, 1616, 544, 528, 544,
        528, 544, 1616, 544, 544, 544, 528, 544,
        1616, 544, 1616, 544, 528, 544, 1600, 544,
        528, 544, 1616, 544, 544, 544, 1616, 544,
        1600, 544, 1616, 544, 1616, 544, 1616, 544,
        1616, 544, 528, 544, 1616, 544, 528, 544,
        528, 544, 528, 544, 528, 544, 528, 544,
        528, 544, 528, 544, 1616, 544, 1616, 544,
        528, 544, 528, 544, 528, 544, 528, 544,
        1600, 544, 1616, 544, 528, 544, 528, 544,
        1616, 544, 1616, 544, 1616, 544, 1616, 544,
        304
    };

    uint32_t pulse_count = sizeof(ac_signal_pulses) / sizeof(ac_signal_pulses[0]);

    ir_signal = tiqiaa_create_signal(38000, pulse_count);
    if (!ir_signal) {
        fprintf(stderr, "Failed to create IR signal\n");
        tiqiaa_close(device);
        return 1;
    }

    /* Add all pulses to the signal */
    for (uint32_t i = 0; i < pulse_count; i++) {
        tiqiaa_add_pulse(ir_signal, ac_signal_pulses[i], (i % 2) == 0);
    }

    printf("Created signal with %u pulses\n", ir_signal->count);
    printf("Ready to transmit...\n\n");

    printf("Point the device at your air conditioner and press Enter to send signal...\n");
    getchar();

    printf("Sending AC signal...\n");
    result = tiqiaa_send_ir(device, ir_signal);

    if (result == TIQIAA_SUCCESS) {
        printf("✓ AC signal sent successfully!\n");
        printf("Check if your air conditioner responded.\n");
    } else {
        fprintf(stderr, "✗ Failed to send signal: %s\n", tiqiaa_error_string(result));
    }

    /* Cleanup */
    tiqiaa_free_signal(ir_signal);
    tiqiaa_close(device);

    printf("\nDone.\n");
    return (result == TIQIAA_SUCCESS) ? 0 : 1;
}