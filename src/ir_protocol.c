#include "ir_protocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* IR frequency table from LIRC driver */
const int ir_frequency_table[IR_FREQ_TABLE_SIZE] = {
    38000, 37900, 37917, 36000, 40000, 39700, 35750, 36400, 36700, 37000,
    37700, 38380, 38400, 38462, 38740, 39200, 42000, 43600, 44000, 33000,
    33500, 34000, 34500, 35000, 40500, 41000, 41500, 42500, 43000, 45000
};

uint8_t ir_find_frequency_id(uint32_t frequency) {
    /* Search for exact match first */
    for (int i = 0; i < IR_FREQ_TABLE_SIZE; i++) {
        if (ir_frequency_table[i] == (int)frequency) {
            return i;
        }
    }
    
    /* If no exact match, find closest frequency */
    int closest_id = 0;
    int min_diff = (ir_frequency_table[0] > (int)frequency) ? 
                   (ir_frequency_table[0] - (int)frequency) : 
                   ((int)frequency - ir_frequency_table[0]);
    
    for (int i = 1; i < IR_FREQ_TABLE_SIZE; i++) {
        int diff = (ir_frequency_table[i] > (int)frequency) ? 
                   (ir_frequency_table[i] - (int)frequency) : 
                   ((int)frequency - ir_frequency_table[i]);
        if (diff < min_diff) {
            min_diff = diff;
            closest_id = i;
        }
    }
    
    return closest_id;
}

int ir_calculate_encoded_size(const tiqiaa_ir_signal_t *signal) {
    int size = 0;
    
    for (uint32_t i = 0; i < signal->count; i++) {
        uint32_t duration_us = signal->pulses[i];
        int ticks = duration_us / IR_TICK_SIZE_US;
        
        /* Each pulse may require multiple bytes if longer than MAX_IR_BLOCK_SIZE */
        while (ticks > 0) {
            size++;
            ticks -= (ticks > MAX_IR_BLOCK_SIZE) ? MAX_IR_BLOCK_SIZE : ticks;
        }
    }
    
    return size;
}

int ir_encode_pulse(uint8_t *buffer, int buffer_pos, bool is_high, uint32_t duration_us) {
    int ticks = duration_us / IR_TICK_SIZE_US;
    int encoded_bytes = 0;
    
    if (ticks <= 0) {
        ticks = 1; /* Minimum pulse duration */
    }
    
    /* Encode pulse in chunks of MAX_IR_BLOCK_SIZE ticks */
    while (ticks > 0) {
        int chunk_ticks = (ticks > MAX_IR_BLOCK_SIZE) ? MAX_IR_BLOCK_SIZE : ticks;
        uint8_t encoded_byte = (is_high ? 0x80 : 0x00) | chunk_ticks;
        
        buffer[buffer_pos + encoded_bytes] = encoded_byte;
        encoded_bytes++;
        ticks -= chunk_ticks;
    }
    
    return encoded_bytes;
}

int ir_encode_pulses(const tiqiaa_ir_signal_t *signal, uint8_t *buffer, int buffer_size) {
    int buffer_pos = 0;
    
    if (!signal || !buffer || buffer_size <= 0) {
        return -1;
    }
    
    /* Check if buffer is large enough */
    int required_size = ir_calculate_encoded_size(signal);
    if (required_size > buffer_size) {
        return -1;
    }
    
    /* Encode each pulse using actual state information */
    for (uint32_t i = 0; i < signal->count; i++) {
        bool is_high = signal->states ? signal->states[i] : (i % 2 == 0); /* Use stored state or fallback to alternating */
        int bytes_written = ir_encode_pulse(buffer, buffer_pos, is_high, signal->pulses[i]);
        
        if (bytes_written < 0 || buffer_pos + bytes_written > buffer_size) {
            return -1;
        }
        
        buffer_pos += bytes_written;
    }
    
    return buffer_pos;
}

int ir_decode_pulses(const uint8_t *buffer, int buffer_size, tiqiaa_ir_signal_t *signal) {
    if (!buffer || !signal || buffer_size <= 0) {
        return -1;
    }
    
    printf("DEBUG: ir_decode_pulses: buffer_size=%d\n", buffer_size);
    
    /* Print first few bytes for debugging */
    printf("DEBUG: First bytes: ");
    for (int i = 0; i < buffer_size && i < 32; i++) {
        printf("%02X ", buffer[i]);
    }
    printf("\n");
    
    /* Each byte represents a pulse/space with timing */
    /* Bit 7 = pulse type (1=high, 0=low), bits 6-0 = duration in ticks */
    uint32_t pulse_count = 0;
    
    /* Count valid pulses (non-zero durations) */
    for (int i = 0; i < buffer_size; i++) {
        uint8_t ticks = buffer[i] & 0x7F;
        if (ticks > 0) {
            pulse_count++;
        }
    }
    
    printf("DEBUG: Found %u valid pulses\n", pulse_count);
    
    if (pulse_count == 0) {
        return 0;
    }
    
    /* Allocate memory for pulses and states */
    signal->pulses = malloc(pulse_count * sizeof(uint32_t));
    signal->states = malloc(pulse_count * sizeof(bool));
    if (!signal->pulses || !signal->states) {
        free(signal->pulses);
        free(signal->states);
        return -1;
    }
    
    /* Decode pulses */
    signal->count = 0;
    for (int i = 0; i < buffer_size && signal->count < pulse_count; i++) {
        uint8_t byte = buffer[i];
        bool is_high = (byte & 0x80) != 0;
        uint8_t ticks = byte & 0x7F;
        
        if (ticks > 0) {
            uint32_t duration_us = ticks * IR_TICK_SIZE_US;
            signal->pulses[signal->count] = duration_us;
            signal->states[signal->count] = is_high;
            
            if (signal->count < 10) { /* Debug first few pulses */
                printf("DEBUG: Pulse %u: %s %u ticks = %u µs\n", 
                       signal->count, is_high ? "HIGH" : "LOW", ticks, duration_us);
            }
            
            signal->count++;
        }
    }
    
    printf("DEBUG: Decoded %u pulses\n", signal->count);
    return signal->count;
}