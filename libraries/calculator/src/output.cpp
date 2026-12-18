#include "pico/stdlib.h"
//
#include "hardware/gpio.h"
//
#include "calculator/output.h"


void Output::setup(bool asserted)
{
    gpio_init(_gpio);
    set(asserted);
    gpio_set_dir(_gpio, GPIO_OUT);
}
