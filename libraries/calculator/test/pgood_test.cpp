#include "pico/stdlib.h"
//
#include "calculator/input.h"
#include "calculator/output.h"

// The status LED follows PGOOD: LED on = USB power present, off = not.
//
// Run it with a battery connected and the power switch ON (so the board stays
// up when USB is unplugged), then plug and unplug USB. USB serial isn't used,
// so there is no waiting for a connection.


int main()
{
    Output status_led(PIN_STATUS_LED);
    status_led.setup(false);

    Input pgood(PIN_PGOOD);
    pgood.setup();

    while (true)
        status_led.set(pgood.asserted());

    return 0;
}
