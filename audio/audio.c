// Sound effects player. See audio.h for the interface.
//
// Signal path: PWM slice 6 channel B on GPIO13 -> R23/C30/R24 low-pass and
// divider -> C31/C32 -> PAM8302A. D131/C33/R25 hold the amp's ~SD pin high
// while GPIO13 toggles; ~50-80 ms after it stops, the amp shuts down.
//
// How playback works:
// - Samples are 8-bit PWM levels stored as uint16_t in flash. DMA copies them
//   straight from flash (through the uncached XIP alias, so audio doesn't
//   evict code from the XIP cache) into the slice's CC register. Each 16-bit
//   write sets CC_B, the GPIO13 channel. CC_A drives nothing: GPIO12 must
//   never use its PWM function.
// - Volume is set by the PWM period (TOP = 255/511/1023), not by scaling the
//   samples, so every volume keeps the full 8-bit resolution. The carrier is
//   586/293/146 kHz.
// - A pinless PWM slice (PACER_SLICE) wraps every AUDIO_PACER_CYCLES clk_sys
//   cycles and paces the DMA at 24414.0625 Hz. Both slices start together
//   and 6144 is a multiple of every audio period, so a new sample always
//   arrives just after an audio wrap and is latched cleanly at the next one.
// - Playback is a queue of segments (ramp, hold, sound, ...). Two DMA channels
//   take turns: while one plays a segment, the other is programmed with the
//   next and chained to start the moment the first finishes, so there are no
//   gaps. A 1-sample "terminal" segment that chains nowhere ends a sequence.
// - Pops are avoided by ramping the output from 0 up to the silence level
//   (128) before the amp wakes, and back down to 0 afterwards. All sounds
//   begin and end at 128.

#include "audio.h"

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "pico/critical_section.h"
#include "pico/rand.h"
#include "pico/stdlib.h"

// PWM slices 8-11 have no pins on the RP2350A, so one can serve as the pacer.
#define PACER_SLICE 11u
static_assert(NUM_PWM_SLICES == 12, "pacer slice assumes the RP2350's 12 PWM slices");
static_assert(AUDIO_PACER_CYCLES % 1024u == 0, "pacer period must be a multiple of every audio period");

#define MID AUDIO_MID_LEVEL
#define WAKE_MS 30u // hold at MID after the ramp while the amp starts up
#define LINGER_MS 3000u // keep the amp awake this long after the last sound
#define GLIDE_LEN 64u // ~2.6 ms glide to MID when a sound is cut off
#define QUEUE_LEN 16u

typedef enum {
    SEG_RAMP_UP,
    SEG_WAKE,
    SEG_GLIDE,
    SEG_SOUND,
    SEG_GAP, // silence between chatter phrases
    SEG_LINGER,
    SEG_RAMP_DOWN,
    SEG_TERMINAL,
} seg_kind_t;

typedef struct {
    const uint16_t *src;
    uint32_t count;
    bool incr; // false: repeat one value (holds)
    seg_kind_t kind;
} segment_t;

static const uint16_t k_mid = MID;
static const uint16_t k_zero = 0;

static critical_section_t s_cs;
static uint s_slice;
static volatile void *s_cc_b; // upper half of the slice's CC register
static uint s_dma[2];

static segment_t s_queue[QUEUE_LEN];
static uint s_q_head;
static uint s_q_count;

static seg_kind_t s_kind[2]; // segment each DMA channel is programmed with
static int s_playing = -1; // index into s_dma of the channel playing now
static int s_terminal = -1; // index of the channel holding the terminal
static volatile bool s_active;

static bool s_chatter;
static int s_last_droid = -1;

static audio_volume_t s_volume = AUDIO_VOLUME_MEDIUM;
static int s_applied_wrap = -1;

static uint16_t s_glide[GLIDE_LEN];
static uint32_t s_rng;

static uint32_t ms_to_samples(uint32_t ms)
{
    return ms * AUDIO_SAMPLE_RATE_HZ / 1000u;
}

static uint32_t rand_below(uint32_t n)
{
    // xorshift32: cheap and safe to call from the IRQ handler.
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng % n;
}

// DMA reads flash through the uncached alias; RAM addresses pass through.
static const void *dma_src(const void *p)
{
    uintptr_t a = (uintptr_t)p;
    if (a >= XIP_BASE && a < XIP_NOCACHE_NOALLOC_BASE) {
        a = a - XIP_BASE + XIP_NOCACHE_NOALLOC_BASE;
    }
    return (const void *)a;
}

static uint16_t wrap_for(audio_volume_t v)
{
    switch (v) {
    case AUDIO_VOLUME_LOW:
        return 1023;
    case AUDIO_VOLUME_MEDIUM:
        return 511;
    default:
        return 255;
    }
}

static uint level_now(void)
{
    return pwm_hw->slice[s_slice].cc >> PWM_CH0_CC_B_LSB;
}

// --- Segment queue -------------------------------------------------------------

static void push(const uint16_t *src, uint32_t count, bool incr, seg_kind_t kind)
{
    if (count == 0 || s_q_count == QUEUE_LEN) {
        return;
    }
    s_queue[(s_q_head + s_q_count) % QUEUE_LEN] = (segment_t){src, count, incr, kind};
    s_q_count++;
}

static bool pop(segment_t *seg)
{
    if (s_q_count == 0) {
        return false;
    }
    *seg = s_queue[s_q_head];
    s_q_head = (s_q_head + 1) % QUEUE_LEN;
    s_q_count--;
    return true;
}

static void push_hold(uint32_t ms, seg_kind_t kind)
{
    push(&k_mid, ms_to_samples(ms), false, kind);
}

// Glide from any level to MID, shaped like the ramp table. Plays from RAM.
static void push_glide(uint from)
{
    for (uint i = 0; i < GLIDE_LEN; i++) {
        uint32_t w = audio_ramp_up[(i + 1) * AUDIO_RAMP_LEN / GLIDE_LEN - 1]; // 0..MID
        s_glide[i] = (uint16_t)((int)from + ((int)MID - (int)from) * (int)w / (int)MID);
    }
    push(s_glide, GLIDE_LEN, true, SEG_GLIDE);
}

// The ramps start part-way in when the output is already part-way there.
static void push_ramp_up_from(uint level)
{
    uint i = 0;
    while (i < AUDIO_RAMP_LEN && audio_ramp_up[i] <= level) {
        i++;
    }
    push(&audio_ramp_up[i], AUDIO_RAMP_LEN - i, true, SEG_RAMP_UP);
}

static void push_ramp_down_from(uint level)
{
    uint i = 0;
    while (i < AUDIO_RAMP_LEN && audio_ramp_down[i] >= level) {
        i++;
    }
    push(&audio_ramp_down[i], AUDIO_RAMP_LEN - i, true, SEG_RAMP_DOWN);
}

static void push_tail(void)
{
    push_hold(LINGER_MS, SEG_LINGER);
    push_ramp_down_from(MID);
}

static void push_chatter(void)
{
    uint i;
    if (s_last_droid < 0) {
        i = rand_below(SND_DROID_COUNT);
    } else {
        i = rand_below(SND_DROID_COUNT - 1);
        if ((int)i >= s_last_droid) {
            i++; // never the same phrase twice in a row
        }
    }
    s_last_droid = (int)i;
    const audio_sound_t *snd = &audio_sounds[SND_DROID_FIRST + i];
    push(snd->samples, snd->count, true, SEG_SOUND);
    uint32_t gap_ms = rand_below(100) < 12 ? 400 + rand_below(500) : 40 + rand_below(240);
    push_hold(gap_ms, SEG_GAP);
}

// --- DMA -------------------------------------------------------------------------

static void program(int k, const segment_t *seg, uint chain_to)
{
    dma_channel_config c = dma_channel_get_default_config(s_dma[k]);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_16);
    channel_config_set_read_increment(&c, seg->incr);
    channel_config_set_write_increment(&c, false);
    channel_config_set_dreq(&c, pwm_get_dreq(PACER_SLICE));
    channel_config_set_chain_to(&c, chain_to);
    dma_channel_configure(s_dma[k], &c, s_cc_b, dma_src(seg->src), seg->count, false);
    s_kind[k] = seg->kind;
}

// Program channel k (which is idle) with whatever comes next.
static void refill(int k)
{
    if (s_chatter && s_q_count < 2) {
        push_chatter();
    }
    segment_t seg;
    if (pop(&seg)) {
        program(k, &seg, s_dma[k ^ 1]);
    } else if (s_terminal < 0) {
        const segment_t term = {&k_zero, 1, false, SEG_TERMINAL};
        program(k, &term, s_dma[k]); // chaining to itself = no chain
        s_terminal = k;
    }
}

static void dma_stop(void)
{
    uint32_t mask = (1u << s_dma[0]) | (1u << s_dma[1]);
    for (int k = 0; k < 2; k++) {
        dma_channel_set_irq0_enabled(s_dma[k], false);
        // RP2350-E5: clear EN on the aborted channel and anything it chains to.
        hw_clear_bits(&dma_hw->ch[s_dma[k]].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    }
    dma_hw->abort = mask;
    while (dma_hw->abort & mask) {
        tight_loop_contents();
    }
    for (int k = 0; k < 2; k++) {
        while (dma_channel_is_busy(s_dma[k])) {
            tight_loop_contents();
        }
        dma_channel_acknowledge_irq0(s_dma[k]);
        dma_channel_set_irq0_enabled(s_dma[k], true);
    }
    s_q_count = 0;
    s_terminal = -1;
}

static void kick(void)
{
    segment_t seg;
    if (!pop(&seg)) {
        s_active = false;
        return;
    }
    s_terminal = -1;
    program(0, &seg, s_dma[1]);
    refill(1);
    s_playing = 0;
    s_active = true;
    dma_channel_start(s_dma[0]);
}

// Only call while the output is at 0 (nothing playing): the duty cycle is
// then 0 whatever TOP is, so changing TOP makes no sound.
static void apply_volume(void)
{
    int wrap = wrap_for(s_volume);
    if (wrap == s_applied_wrap) {
        return;
    }
    uint32_t mask = (1u << s_slice) | (1u << PACER_SLICE);
    hw_clear_bits(&pwm_hw->en, mask);
    pwm_set_wrap(s_slice, (uint16_t)wrap);
    pwm_set_counter(s_slice, 0);
    pwm_set_counter(PACER_SLICE, 0);
    hw_set_bits(&pwm_hw->en, mask); // both slices start on the same cycle
    s_applied_wrap = wrap;
}

static bool amp_awake(void)
{
    if (!s_active || s_playing < 0) {
        return false;
    }
    switch (s_kind[s_playing]) {
    case SEG_GLIDE:
    case SEG_SOUND:
    case SEG_GAP:
    case SEG_LINGER:
        return true;
    default:
        return false;
    }
}

// Stop whatever is playing and queue the lead-in for a new sound: a short
// glide if the amp is already awake, otherwise a ramp and a wake-up hold.
static void begin(void)
{
    bool awake = amp_awake();
    dma_stop();
    s_active = false;
    uint level = level_now();
    if (level == 0) {
        apply_volume();
    }
    if (awake || level > MID) {
        if (level != MID) {
            push_glide(level);
        }
    } else {
        push_ramp_up_from(level);
    }
    if (!awake) {
        push_hold(WAKE_MS, SEG_WAKE);
    }
}

static void fade_out(void)
{
    s_chatter = false;
    if (!s_active) {
        return;
    }
    dma_stop();
    uint level = level_now();
    if (level > MID) {
        push_glide(level);
        level = MID;
    }
    push_ramp_down_from(level);
    kick();
    if (!s_active) {
        apply_volume();
    }
}

static void play_locked(sound_id_t id)
{
    if (s_volume == AUDIO_VOLUME_OFF || id >= SND_COUNT) {
        return;
    }
    s_chatter = false;
    begin();
    push(audio_sounds[id].samples, audio_sounds[id].count, true, SEG_SOUND);
    push_tail();
    kick();
}

static void __isr dma_irq_handler(void)
{
    critical_section_enter_blocking(&s_cs);
    for (int k = 0; k < 2; k++) {
        if (!dma_channel_get_irq0_status(s_dma[k])) {
            continue;
        }
        dma_channel_acknowledge_irq0(s_dma[k]);
        if (!s_active) {
            continue;
        }
        if (k == s_terminal) {
            s_active = false;
            s_terminal = -1;
            s_playing = -1;
            apply_volume();
            continue;
        }
        s_playing = k ^ 1;
        refill(k);
    }
    critical_section_exit(&s_cs);
}

// --- Public interface --------------------------------------------------------------

void audio_init(void)
{
    if (clock_get_hz(clk_sys) != AUDIO_SYS_CLK_HZ) {
        panic("audio: clk_sys must be %u Hz", AUDIO_SYS_CLK_HZ);
    }
    critical_section_init(&s_cs);
    s_rng = get_rand_32() | 1u;

    s_slice = pwm_gpio_to_slice_num(PIN_AUDIO_PWM);
    hard_assert(pwm_gpio_to_channel(PIN_AUDIO_PWM) == PWM_CHAN_B);
    // A halfword write to the upper half lands in CC_B however the bus
    // handles narrow writes (replicated or byte-laned).
    s_cc_b = (volatile uint8_t *)&pwm_hw->slice[s_slice].cc + 2;

    pwm_config cfg = pwm_get_default_config();
    pwm_config_set_clkdiv_int(&cfg, 1);
    pwm_config_set_wrap(&cfg, wrap_for(s_volume));
    pwm_init(s_slice, &cfg, false);
    pwm_set_chan_level(s_slice, PWM_CHAN_B, 0);
    pwm_config_set_wrap(&cfg, AUDIO_PACER_CYCLES - 1);
    pwm_init(PACER_SLICE, &cfg, false);
    gpio_set_function(PIN_AUDIO_PWM, GPIO_FUNC_PWM);
    apply_volume(); // starts both slices in step

    for (int k = 0; k < 2; k++) {
        s_dma[k] = (uint)dma_claim_unused_channel(true);
    }
    irq_add_shared_handler(DMA_IRQ_0, dma_irq_handler, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
    irq_set_enabled(DMA_IRQ_0, true);
    for (int k = 0; k < 2; k++) {
        dma_channel_set_irq0_enabled(s_dma[k], true);
    }
}

void audio_set_volume(audio_volume_t volume)
{
    critical_section_enter_blocking(&s_cs);
    if (volume != s_volume) {
        s_volume = volume;
        if (s_active) {
            fade_out(); // the new TOP is applied once the output reaches 0
        } else {
            apply_volume();
        }
    }
    critical_section_exit(&s_cs);
}

audio_volume_t audio_get_volume(void)
{
    return s_volume;
}

void audio_click(void)
{
    critical_section_enter_blocking(&s_cs);
    play_locked((sound_id_t)(SND_CLICK_FIRST + rand_below(SND_CLICK_COUNT)));
    critical_section_exit(&s_cs);
}

void audio_error(void)
{
    audio_play(SND_ERROR);
}

void audio_play(sound_id_t id)
{
    critical_section_enter_blocking(&s_cs);
    play_locked(id);
    critical_section_exit(&s_cs);
}

void audio_chatter_start(void)
{
    critical_section_enter_blocking(&s_cs);
    if (s_volume != AUDIO_VOLUME_OFF && !s_chatter) {
        begin();
        s_chatter = true;
        s_last_droid = -1;
        kick(); // refill() keeps the queue topped up with phrases
    }
    critical_section_exit(&s_cs);
}

void audio_chatter_stop(void)
{
    critical_section_enter_blocking(&s_cs);
    if (s_chatter) {
        s_chatter = false;
        dma_stop();
        uint level = level_now();
        if (level != MID) {
            push_glide(level);
        }
        push_tail();
        kick();
    }
    critical_section_exit(&s_cs);
}

void audio_wake(void)
{
    critical_section_enter_blocking(&s_cs);
    if (s_volume != AUDIO_VOLUME_OFF && !amp_awake()) {
        begin();
        push_tail();
        kick();
    }
    critical_section_exit(&s_cs);
}

void audio_stop(void)
{
    critical_section_enter_blocking(&s_cs);
    fade_out();
    critical_section_exit(&s_cs);
}

bool audio_is_active(void)
{
    return s_active;
}
