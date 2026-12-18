#include "pico/stdlib.h"
//
#include "calculator/input.h"
#include "calculator/output.h"

// Tests PWR_KEEP: the board should power itself off after the power switch is
// turned off, drawing only microamps from the battery afterward.
//
// Run with the test flashed, the calculator off, a battery connected, and no
// USB:
//   1. Turn the power switch on. The board boots, asserts PWR_KEEP, and turns
//      on the status LED.
//   2. Turn the power switch off. The LED blinks rapidly for 2 s, then is on
//      solid for 1 s, then PWR_KEEP is released and the board loses power.
//
// Success: the LED goes off and the battery current is microamps.
//
// USB serial isn't used (there is no USB in this test).
//
// If the board does not turn off (e.g. USB is plugged in and keeps powering
// it), the LED stays on, and the test just idles.

static constexpr uint32_t poll_ms = 10;
static constexpr uint32_t debounce_polls = 3; // switch must agree this long
static constexpr uint32_t blink_ms = 2000;
static constexpr uint32_t blink_half_ms = 50; // 10 Hz
static constexpr uint32_t solid_ms = 1000;


// block until the power switch has read the given state for a few polls
static void wait_switch(const Input &sw, bool state)
{
    uint32_t count = 0;
    while (count < debounce_polls) {
        count = (sw.asserted() == state) ? count + 1 : 0;
        sleep_ms(poll_ms);
    }
}


int main()
{
    Output status_led(PIN_STATUS_LED);
    Output pwr_keep(PIN_PWR_KEEP);
    Input pwr_sw(PIN_PWR_SW);

    status_led.setup(false);
    pwr_sw.setup();

    // (1) power switch is on (it is what powers us on battery), so hold power
    wait_switch(pwr_sw, true);
    pwr_keep.setup(true);
    status_led.set(true);

    // (2) wait for the switch to be turned off
    wait_switch(pwr_sw, false);

    // (3) blink rapidly for two seconds
    for (uint32_t t = 0; t < blink_ms; t += 2 * blink_half_ms) {
        status_led.set(false);
        sleep_ms(blink_half_ms);
        status_led.set(true);
        sleep_ms(blink_half_ms);
    }

    // (4) solid on for one second, then let go
    status_led.set(true);
    sleep_ms(solid_ms);

    pwr_keep.set(false);

    // On battery alone we are already dead. If we get here, the board did not
    // turn off, and the LED staying on is the sign of that.
    while (true)
        tight_loop_contents();

    return 0;
}
