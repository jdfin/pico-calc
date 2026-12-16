// Audio bring-up test. Connect over USB serial (any terminal, 115200 is fine)
// and press keys to play sounds. Without USB it plays a chirp at power-up and
// then a click every few seconds, so the speaker can be checked on battery.

#include <stdio.h>

#include "audio.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

static const char *const k_volume_names[] = {"off", "low", "medium", "high"};

static void help(void)
{
    printf("\naudio_test\n"
           "  c  key click        e  error buzz\n"
           "  d  chatter on/off   p  next droid phrase\n"
           "  t  typing test (12 clicks at 8/s)\n"
           "  w  wake amp         s  stop (fade out)\n"
           "  0-3  volume off/low/medium/high (now %s)\n"
           "  h  this help\n",
           k_volume_names[audio_get_volume()]);
}

int main(void)
{
    stdio_init_all();
    gpio_init(PIN_STATUS_LED);
    gpio_set_dir(PIN_STATUS_LED, GPIO_OUT);

    audio_init();
    audio_set_volume(AUDIO_VOLUME_LOW);
    audio_play(SND_DROID_FIRST); // "I'm alive", no USB needed

    bool chatter = false;
    uint phrase = 0;
    bool usb_seen = false;
    absolute_time_t next_blink = get_absolute_time();
    absolute_time_t next_auto_click = make_timeout_time_ms(3000);

    for (;;) {
        int c = getchar_timeout_us(10000);
        if (stdio_usb_connected() && !usb_seen) {
            usb_seen = true;
            help();
        }

        switch (c) {
        case 'c':
            audio_click();
            break;
        case 'e':
            audio_error();
            break;
        case 'd':
            chatter = !chatter;
            if (chatter) {
                audio_chatter_start();
            } else {
                audio_chatter_stop();
            }
            printf("chatter %s\n", chatter ? "on" : "off");
            break;
        case 'p':
            chatter = false;
            phrase = (phrase + 1) % SND_DROID_COUNT;
            audio_play((sound_id_t)(SND_DROID_FIRST + phrase));
            printf("droid phrase %u\n", phrase);
            break;
        case 't':
            for (int i = 0; i < 12; i++) {
                audio_click();
                sleep_ms(125);
            }
            break;
        case 'w':
            audio_wake();
            break;
        case 's':
            chatter = false;
            audio_stop();
            break;
        case '0':
        case '1':
        case '2':
        case '3':
            chatter = false;
            audio_set_volume((audio_volume_t)(c - '0'));
            printf("volume %s\n", k_volume_names[c - '0']);
            break;
        case 'h':
        case '?':
            help();
            break;
        default:
            break;
        }

        if (!usb_seen && time_reached(next_auto_click)) {
            audio_click();
            next_auto_click = make_timeout_time_ms(3000);
        }
        if (time_reached(next_blink)) {
            gpio_xor_mask(1u << PIN_STATUS_LED);
            next_blink = make_timeout_time_ms(audio_is_active() ? 100 : 500);
        }
    }
}
