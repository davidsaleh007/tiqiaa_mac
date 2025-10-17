#ifndef IR_PROTOCOL_H
#define IR_PROTOCOL_H

#include <stdint.h>
#include "tiqiaa_driver.h"

/* IR frequency table from LIRC driver */
#define IR_FREQ_TABLE_SIZE 30
extern const int ir_frequency_table[IR_FREQ_TABLE_SIZE];

/* IR signal timing constants */
#define IR_TICK_SIZE_US 16        /* 16 microseconds per tick */
#define MAX_IR_BLOCK_SIZE 127     /* Maximum ticks per block */
#define MAX_PULSE_DURATION_US (MAX_IR_BLOCK_SIZE * IR_TICK_SIZE_US)

/* IR protocol functions */
uint8_t ir_find_frequency_id(uint32_t frequency);
int ir_encode_pulses(const tiqiaa_ir_signal_t *signal, uint8_t *buffer, int buffer_size);
int ir_decode_pulses(const uint8_t *buffer, int buffer_size, tiqiaa_ir_signal_t *signal);

/* Pulse encoding/decoding helpers */
int ir_encode_pulse(uint8_t *buffer, int buffer_pos, bool is_high, uint32_t duration_us);
int ir_calculate_encoded_size(const tiqiaa_ir_signal_t *signal);

#endif /* IR_PROTOCOL_H */