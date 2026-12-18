#include <cstdint>
#include <cstdio>
//
#include "pico/stdio.h"
#include "pico/stdlib.h"
#include "pico/time.h"
//
#include "misc/stdio_extra.h"
//
#include "calculator/input.h"

// Prints the state of the power switch, run switch, PGOOD and CHARGE inputs
// whenever any of them changes.


int main()
{
    stdiox_wait_usb(-1);

    printf("\n");
    printf("input_test\n");
    printf("\n");

    Input pwr_sw(PIN_PWR_SW);
    Input run_sw(PIN_RUN_SW);
    Input pgood(PIN_PGOOD);
    Input charge(PIN_CHARGE);

    pwr_sw.setup();
    run_sw.setup();
    pgood.setup();
    charge.setup();

    sleep_ms(10); // let the pull-ups settle before the first read

    // force a print at startup
    bool pwr_prev = !pwr_sw.asserted();
    bool run_prev = !run_sw.asserted();
    bool pgood_prev = !pgood.asserted();
    bool charge_prev = !charge.asserted();

    while (true) {

        const bool pwr = pwr_sw.asserted();
        const bool run = run_sw.asserted();
        const bool pg = pgood.asserted();
        const bool chg = charge.asserted();

        if (pwr != pwr_prev || run != run_prev || pg != pgood_prev ||
            chg != charge_prev) {
            printf("pwr_sw=%d run_sw=%d pgood=%d charge=%d\n", pwr, run, pg,
                   chg);
            pwr_prev = pwr;
            run_prev = run;
            pgood_prev = pg;
            charge_prev = chg;
        }

        sleep_ms(10);
    }

    return 0;
}
