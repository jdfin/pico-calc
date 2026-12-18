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
#include "calculator/input.h"
#include "calculator/output.h"

// Samples the battery continuously and prints the averaged voltage once per
// second, along with whether the battery is charging.
//
// BATT2 only works while PWR_KEEP is high (it also switches the battery-sense
// divider on), so this test drives PWR_KEEP high first thing. It follows the
// power switch after that: PWR_KEEP is released when the switch is off (so a
// battery-powered board shuts off) and driven high again if it is turned back
// on (e.g. when running from USB). How the real firmware handles this is TBD.

// time for the sense circuit to settle after PWR_KEEP goes high
static constexpr uint32_t sense_settle_ms = 40;

static constexpr uint32_t print_interval_ms = 1000;


// abort callback for stdiox_wait_usb_cb: give up if the power switch is off
static bool sw_is_off(void *arg)
{
    return !static_cast<const Input *>(arg)->asserted();
}


int main()
{
    Output pwr_keep(PIN_PWR_KEEP);
    pwr_keep.setup(true);

    Input pwr_sw(PIN_PWR_SW);
    pwr_sw.setup();

    Input charge(PIN_CHARGE);
    charge.setup();

    // If the switch is turned off before USB connects, stop waiting and fall
    // through to the main loop, which releases PWR_KEEP.
    stdiox_wait_usb_cb(-1, sw_is_off, &pwr_sw);

    printf("\n");
    printf("battery_test\n");
    printf("\n");

    sleep_ms(sense_settle_ms); // also lets the switch pull-up settle

    Battery batt;
    batt.setup();

    uint32_t next_ms = to_ms_since_boot(get_absolute_time()) + print_interval_ms;

    bool keep = true;

    while (true) {

        batt.loop();

        const bool sw_on = pwr_sw.asserted();
        if (sw_on != keep) {
            keep = sw_on;
            pwr_keep.set(keep);
            printf("power switch %s: PWR_KEEP %s\n", keep ? "on" : "off",
                   keep ? "high" : "released");
        }

        if ((int32_t)(to_ms_since_boot(get_absolute_time()) - next_ms) < 0)
            continue;

        next_ms += print_interval_ms;

        // CHARGE is only meaningful while PWR_KEEP is asserted (SYSOFF low)
        printf("%d mV (%lu samples) %s\n", batt.mv(),
               (unsigned long)batt.samples(),
               !keep ? "charge n/a"
               : charge.asserted() ? "charging"
                                   : "not charging");
    }

    return 0;
}
