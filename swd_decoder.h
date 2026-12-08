#ifndef SWD_DECODER_H
#define SWD_DECODER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SWD_NO_EVENT,
    SWD_INVALID_ACK,
    SWD_WAIT_OR_FAULT,
    SWD_TRANSFER_OK,
} swd_event_t;

typedef enum {
    SWD_FIND_RESET,
    SWD_RESET_IDLE,
    SWD_IDLE,
    SWD_REQUEST,
    SWD_ACK,
    SWD_DATA,
} swd_phase_t;

typedef struct {
    swd_phase_t phase;
    uint8_t high_clocks;
    uint8_t bits;
    uint8_t request;
    uint8_t ack;
    bool need_dpidr;
    bool parity;
} swd_decoder_t;

swd_event_t swd_decode_bit(swd_decoder_t *decoder, bool bit);

#endif
