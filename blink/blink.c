
#include "pico/status_led.h"
#include "pico/stdlib.h"

int main()
{
    status_led_init();

    // on, off1, on, off2
    const int on_ms = 100;
    const int off1_ms = 200;
    const int off2_ms = 600;

    while (true) {
        status_led_set_state(true);
        sleep_ms(on_ms);
        status_led_set_state(false);
        sleep_ms(off1_ms);
        status_led_set_state(true);
        sleep_ms(on_ms);
        status_led_set_state(false);
        sleep_ms(off2_ms);
    }
}
