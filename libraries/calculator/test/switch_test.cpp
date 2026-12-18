#include <cstdint>
#include <cstdio>
//
#include "pico/stdio.h"
#include "pico/stdlib.h"
#include "pico/time.h"
//
#include "misc/stdio_extra.h"
//
#include "calculator/switch.h"

// Prints the state of the power and prog/run switches whenever either changes.


int main()
{
    stdiox_wait_usb(-1);

    printf("\n");
    printf("switch_test\n");
    printf("\n");

    Switch pwr_sw(PIN_PWR_SW);
    Switch run_sw(PIN_RUN_SW);

    pwr_sw.setup();
    run_sw.setup();

    sleep_ms(10); // let the pull-ups settle before the first read

    bool pwr_prev = !pwr_sw.on(); // force a print at startup
    bool run_prev = !run_sw.on();

    while (true) {

        const bool pwr = pwr_sw.on();
        const bool run = run_sw.on();

        if (pwr != pwr_prev || run != run_prev) {
            printf("pwr=%s run=%s\n", pwr ? "on" : "off", run ? "on" : "off");
            pwr_prev = pwr;
            run_prev = run;
        }

        sleep_ms(10);
    }

    return 0;
}
