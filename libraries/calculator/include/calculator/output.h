#pragma once

#include <cstdint>
//
#include "hardware/gpio.h"

// A digital output with a known active level, the counterpart of Input.
//
// By default the output is active high: asserted drives the pin high. With
// active_low = true, asserted drives it low.
//
// Instances for the calculator:
//   Output pwr_keep(PIN_PWR_KEEP);        // asserted = hold power on
//   Output status_led(PIN_STATUS_LED);    // asserted = LED on
//
// (The method is set(), not assert(), which would collide with the macro.)

class Output
{

public:

    // Makes no SDK calls; setup() does the work.
    explicit Output(int gpio, bool active_low = false) :
        _gpio(gpio), _active_low(active_low)
    {
    }

    // Make the pin an output, starting out asserted or not. The level is set
    // before the pin is switched to output, so there is no glitch.
    void setup(bool asserted = false);

    void set(bool asserted) { gpio_put(_gpio, asserted != _active_low); }

    bool asserted() const { return gpio_get_out_level(_gpio) != _active_low; }

private:

    int _gpio;
    bool _active_low;
};
