#include <cstdint>
#include <cstdio>
//
#include "pico/stdio.h"
#include "pico/stdlib.h"
//
#include "misc/stdio_extra.h"
//
#include "calculator/keyboard.h"

// Print each key press and release, and how many of the keys have been seen.
// The leading number counts presses, so an unwanted double press (a long bounce)
// shows up as the count going up twice for one touch. The second number is the
// milliseconds since the previous event (since scanning began, for the first one).

int main()
{
    stdiox_wait_usb(-1);

    printf("kbd_test: press each key\n");

    Keyboard keyboard;
    keyboard.setup();

    uint32_t seen = 0; // one bit per key
    int seen_count = 0;
    uint32_t presses = 0;
    uint32_t last_ms = to_ms_since_boot(get_absolute_time());

    while (true) {
        keyboard.loop();

        Keyboard::Event event;
        while (keyboard.get_event(event)) {
            const uint32_t bit = 1u << int(event.key);
            if (event.pressed)
                presses++;
            const uint32_t now_ms = to_ms_since_boot(get_absolute_time());
            const uint32_t delta_ms = now_ms - last_ms;
            last_ms = now_ms;
            if (event.pressed && (seen & bit) == 0) {
                seen |= bit;
                seen_count++;
            }
            int down = 0;
            for (int k = 0; k < Keyboard::key_count; k++)
                down += keyboard.is_down(Keyboard::Key(k)) ? 1 : 0;
            printf("%4lu %6lu ms  %-7s %-5s  (%d down, %d of %d seen)\n",
                   (unsigned long)presses, (unsigned long)delta_ms,
                   event.pressed ? "press" : "release",
                   Keyboard::name(event.key), down, seen_count,
                   Keyboard::key_count);
        }
    }

    return 0;
}
