#include "pico/stdlib.h"
//
#include "hardware/gpio.h"
//
#include "calculator/switch.h"


void Switch::setup()
{
    gpio_init(_gpio);
    gpio_set_dir(_gpio, GPIO_IN);
    gpio_pull_up(_gpio);
}


bool Switch::on() const
{
    return !gpio_get(_gpio);
}
