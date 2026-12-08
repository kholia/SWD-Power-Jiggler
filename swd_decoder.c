#include "swd_decoder.h"

enum {
    SWD_LINE_RESET_CLOCKS = 50,
    SWD_DPIDR_READ = 0xa5,
    SWD_REQUEST_READ_BIT = 1 << 2,
    SWD_ACK_OK = 1,
    SWD_ACK_WAIT = 2,
    SWD_ACK_FAULT = 4,
};

swd_event_t swd_decode_bit(swd_decoder_t *decoder, bool bit)
{
    if (!bit && decoder->high_clocks == SWD_LINE_RESET_CLOCKS) {
        decoder->high_clocks = 0;
        decoder->phase = SWD_RESET_IDLE;
        return SWD_NO_EVENT;
    }
    if (!bit) {
        decoder->high_clocks = 0;
    } else if (decoder->high_clocks < SWD_LINE_RESET_CLOCKS) {
        ++decoder->high_clocks;
    }

    switch (decoder->phase) {
    case SWD_FIND_RESET:
        break;
    case SWD_RESET_IDLE:
        decoder->need_dpidr = true;
        decoder->phase = bit ? SWD_FIND_RESET : SWD_IDLE;
        break;
    case SWD_IDLE:
        if (bit) {
            decoder->request = 1;
            decoder->bits = 1;
            decoder->parity = false;
            decoder->phase = SWD_REQUEST;
        }
        break;
    case SWD_REQUEST:
        decoder->request |= (uint8_t)bit << decoder->bits;
        // APnDP, RnW, A2, A3 and the parity bit must XOR to zero.
        if (decoder->bits <= 5) {
            decoder->parity ^= bit;
        }
        if (++decoder->bits == 8) {
            if (decoder->parity || (decoder->request & 0xc0) != 0x80 ||
                (decoder->need_dpidr && decoder->request != SWD_DPIDR_READ)) {
                decoder->phase = SWD_FIND_RESET;
                break;
            }
            decoder->bits = 0;
            decoder->ack = 0;
            decoder->phase = SWD_ACK;
        }
        break;
    case SWD_ACK:
        // Skip the first clock, when the probe releases SWDIO.
        if (decoder->bits != 0) {
            decoder->ack |= (uint8_t)bit << (decoder->bits - 1);
        }
        if (++decoder->bits == 4) {
            if (decoder->ack == SWD_ACK_WAIT || decoder->ack == SWD_ACK_FAULT) {
                // The data phase is optional with these replies.
                decoder->phase = SWD_FIND_RESET;
                return SWD_WAIT_OR_FAULT;
            }
            if (decoder->ack != SWD_ACK_OK) {
                decoder->phase = SWD_FIND_RESET;
                return SWD_INVALID_ACK;
            }
            decoder->bits = 0;
            decoder->phase = SWD_DATA;
        }
        break;
    case SWD_DATA: {
        const bool read = (decoder->request & SWD_REQUEST_READ_BIT) != 0;
        const bool turnaround = decoder->bits == (read ? 33 : 0);
        if (!turnaround) {
            decoder->parity ^= bit;
        }
        if (++decoder->bits == 34) {
            decoder->phase = decoder->parity ? SWD_FIND_RESET : SWD_IDLE;
            if (!decoder->parity) {
                decoder->need_dpidr = false;
                return SWD_TRANSFER_OK;
            }
        }
        break;
    }
    }
    return SWD_NO_EVENT;
}
