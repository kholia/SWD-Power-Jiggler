#include "hardware/pio.h"
#include "pico/status_led.h"
#include "pico/stdlib.h"
#include "swd_capture.pio.h"
#include "swd_decoder.h"

#define SWD_IO_PIN (SWD_CLK_PIN + 1)

#define HEADER_GPIO(pin) (((pin) >= 0 && (pin) <= 22) || ((pin) >= 26 && (pin) <= 28))
_Static_assert(HEADER_GPIO(SWD_CLK_PIN) && HEADER_GPIO(SWD_IO_PIN),
               "SWCLK and SWDIO must be consecutive Pico 2 header GPIOs");
_Static_assert(HEADER_GPIO(TARGET_POWER_PIN) &&
               TARGET_POWER_PIN != SWD_CLK_PIN && TARGET_POWER_PIN != SWD_IO_PIN,
               "Target power must use a separate Pico 2 header GPIO");

enum {
    POWER_OFF_MS = 200,
    POWER_SETTLE_MS = 250,
    FAIL_WINDOW_US = 2000000,
};

static void set_target_power(bool enabled, bool led_ready)
{
    gpio_set_dir(TARGET_POWER_PIN, enabled ? GPIO_OUT : GPIO_IN);
    if (led_ready) {
        status_led_set_state(enabled);
    }
}

static void start_capture(PIO pio, uint sm, uint offset, const pio_sm_config *config)
{
    pio_sm_init(pio, sm, offset, config);
    pio_sm_set_enabled(pio, sm, true);
}

int main(void)
{
    const bool led_ready = status_led_init();

    // Latch the high level before switching the pin to output.
    gpio_init(TARGET_POWER_PIN);
    gpio_disable_pulls(TARGET_POWER_PIN);
    gpio_set_input_enabled(TARGET_POWER_PIN, false);
    gpio_set_drive_strength(TARGET_POWER_PIN, GPIO_DRIVE_STRENGTH_12MA);
    gpio_put(TARGET_POWER_PIN, true);
    set_target_power(true, led_ready);

    PIO pio = pio0;
    const uint sm = pio_claim_unused_sm(pio, true);
    const uint offset = pio_add_program(pio, &swd_capture_program);
    const uint32_t capture_stall = 1u << (PIO_FDEBUG_RXSTALL_LSB + sm);

    pio_sm_config config = swd_capture_program_get_default_config(offset);
    sm_config_set_in_pins(&config, SWD_CLK_PIN);
    sm_config_set_in_shift(&config, true, true, 2);
    sm_config_set_fifo_join(&config, PIO_FIFO_JOIN_RX);
    pio_gpio_init(pio, SWD_CLK_PIN);
    pio_gpio_init(pio, SWD_IO_PIN);
    gpio_disable_pulls(SWD_CLK_PIN);
    gpio_disable_pulls(SWD_IO_PIN);

    swd_decoder_t decoder = {0};
    uint64_t last_failure = 0;
    start_capture(pio, sm, offset, &config);

    while (true) {
        if (pio->fdebug & capture_stall) {
            // A full FIFO can lose clocks. Require a fresh line reset.
            decoder = (swd_decoder_t){0};
            last_failure = 0;
            start_capture(pio, sm, offset, &config);
            continue;
        }
        if (pio_sm_is_rx_fifo_empty(pio, sm)) {
            tight_loop_contents();
            continue;
        }

        const swd_event_t event = swd_decode_bit(&decoder, pio_sm_get(pio, sm) >> 31);
        if (event == SWD_TRANSFER_OK || event == SWD_WAIT_OR_FAULT) {
            last_failure = 0;
        }
        if (event != SWD_INVALID_ACK || (pio->fdebug & capture_stall)) {
            continue;
        }

        const uint64_t now = time_us_64();
        const bool repeated = last_failure != 0 && now - last_failure <= FAIL_WINDOW_US;
        last_failure = now;
        if (repeated) {
            last_failure = 0;
            pio_sm_set_enabled(pio, sm, false);
            set_target_power(false, led_ready);
            sleep_ms(POWER_OFF_MS);
            set_target_power(true, led_ready);
            sleep_ms(POWER_SETTLE_MS);
            decoder = (swd_decoder_t){0};
            start_capture(pio, sm, offset, &config);
        }
    }
}
