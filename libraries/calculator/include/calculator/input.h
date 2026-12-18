#pragma once

#include <cstdint>
//
#include "hardware/gpio.h"

// A digital input with a known active level, e.g. a switch to ground or an
// open-drain status output.
//
// By default the input is active low: the GPIO gets an internal pull-up, and
// the signal is asserted when the pin reads low. With active_low = false it
// gets a pull-down and is asserted when the pin reads high.
//
// There is no loop(); asserted() just reads the pin.
//
// Instances for the calculator (all active low):
//   Input pwr_sw(PIN_PWR_SW);  // asserted = power switch on
//   Input run_sw(PIN_RUN_SW);  // asserted = run/prog switch on
//   Input pgood(PIN_PGOOD);    // asserted = USB power present
//   Input charge(PIN_CHARGE);  // asserted = battery charging
//
// Note that with USB power and the power switch off, the calculator stays
// running (see kicad/power-and-charging.md); pwr_sw.asserted() is how the
// firmware tells.

class Input
{

public:

    // Makes no SDK calls; setup() does the work.
    explicit Input(int gpio, bool active_low = true) :
        _gpio(gpio), _active_low(active_low)
    {
    }

    void setup();

    // true = signal is asserted (active level), false = deasserted
    bool asserted() const { return gpio_get(_gpio) != _active_low; }

private:

    int _gpio;
    bool _active_low;
};
