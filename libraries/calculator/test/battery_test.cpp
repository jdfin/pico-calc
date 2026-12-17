#include <cstdint>
#include <cstdio>
//
#include "pico/stdio.h"
#include "pico/stdlib.h"
#include "pico/time.h"
//
#include "misc/stdio_extra.h"
//
#include "calculator/battery.h"

// Samples the battery continuously and prints the averaged voltage once per
// second.

static constexpr uint32_t print_interval_ms = 1000;


int main()
{
    stdiox_wait_usb(-1);

    printf("\n");
    printf("battery_test\n");
    printf("\n");

    Battery batt;
    batt.setup();

    uint32_t next_ms = to_ms_since_boot(get_absolute_time()) + print_interval_ms;

    while (true) {

        batt.loop();

        if ((int32_t)(to_ms_since_boot(get_absolute_time()) - next_ms) < 0)
            continue;

        next_ms += print_interval_ms;

        printf("%d mV (%lu samples)\n", batt.mv(), (unsigned long)batt.samples());
    }

    return 0;
}
