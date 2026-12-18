#include "pico/stdlib.h"
//
#include "hardware/gpio.h"
//
#include "calculator/input.h"


void Input::setup()
{
    gpio_init(_gpio);
    gpio_set_dir(_gpio, GPIO_IN);
    if (_active_low)
        gpio_pull_up(_gpio);
    else
        gpio_pull_down(_gpio);
}
