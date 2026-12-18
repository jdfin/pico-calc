#include "hardware/gpio.h"
#include "pico/stdlib.h"
//
#include "calculator/input.h"

// The status LED follows PGOOD: LED on = USB power present, off = not.
//
// Run it with a battery connected and the power switch ON (so the board stays
// up when USB is unplugged), then plug and unplug USB. USB serial isn't used,
// so there is no waiting for a connection.


int main()
{
    gpio_init(PIN_STATUS_LED);
    gpio_set_dir(PIN_STATUS_LED, GPIO_OUT);
    gpio_put(PIN_STATUS_LED, 0);

    Input pgood(PIN_PGOOD);
    pgood.setup();

    while (true)
        gpio_put(PIN_STATUS_LED, pgood.asserted()); // high = LED on

    return 0;
}
