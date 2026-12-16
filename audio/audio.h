// Sound effects: key clicks, error buzz and droid chatter.
//
// The samples live in flash (built by tools/make_sounds.py) and are DMA'd
// straight from flash into PWM slice 6 channel B (GPIO13). The CPU only steps
// in between segments, a few times per second at most.
//
// A new sound replaces whatever is playing; there is no mixing. After a sound
// ends, the amplifier is kept awake ("linger") for a few seconds so the next
// key click starts instantly, then it ramps down and shuts itself off.
//
// Call from one core only, not from interrupt handlers.

#pragma once

#include <stdbool.h>

#include "sounds.h"

typedef enum {
    AUDIO_VOLUME_OFF,
    AUDIO_VOLUME_LOW, // -12 dB
    AUDIO_VOLUME_MEDIUM, // -6 dB
    AUDIO_VOLUME_HIGH, // full scale, ~0.36 W sine into the speaker
} audio_volume_t;

void audio_init(void);

// Takes effect from the next sound. If something is playing it fades out first.
void audio_set_volume(audio_volume_t volume);
audio_volume_t audio_get_volume(void);

void audio_click(void); // one of the key-click variants, chosen at random
void audio_error(void); // error buzz
void audio_play(sound_id_t id);

// Droid chatter: random phrases with random gaps, until stopped.
void audio_chatter_start(void);
void audio_chatter_stop(void); // fades out the current phrase, then lingers

// Wake the amplifier without playing anything, e.g. when the display turns on,
// so the first key click doesn't wait ~60 ms for the amp to start.
void audio_wake(void);

void audio_stop(void); // fade out now and let the amp shut down
bool audio_is_active(void); // true until the amp has been ramped down
