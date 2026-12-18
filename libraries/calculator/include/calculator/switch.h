#pragma once

#include <cstdint>
//
#include "hardware/gpio.h"

// A slide switch that pulls its GPIO low when on.
//
// The GPIO gets an internal pull-up, so the switch only has to ground the pin.
// There is no loop(); on() just reads the pin.
//
// Instances for the calculator:
//   Switch pwr_sw(PIN_PWR_SW);   // power switch (SW4)
//   Switch run_sw(PIN_RUN_SW);   // prog/run switch
//
// Note that with USB power and the power switch off, the calculator stays
// running (see kicad/power-and-charging.md); on() is how the firmware tells.

class Switch
{

public:

    // Makes no SDK calls; setup() does the work.
    explicit Switch(int gpio) : _gpio(gpio) {}

    void setup();

    // true = switch is on (pin low), false = off (pin high)
    bool on() const { return !gpio_get(_gpio); }

private:

    int _gpio;
};
