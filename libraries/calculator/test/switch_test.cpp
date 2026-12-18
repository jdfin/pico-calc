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
    bool prog_prev = !run_sw.on();

    while (true) {

        const bool pwr = pwr_sw.on();
        const bool prog = run_sw.on();

        if (pwr != pwr_prev || prog != prog_prev) {
            printf("pwr=%s prog=%s\n", pwr ? "on" : "off", prog ? "on" : "off");
            pwr_prev = pwr;
            prog_prev = prog;
        }

        sleep_ms(10);
    }

    return 0;
}
