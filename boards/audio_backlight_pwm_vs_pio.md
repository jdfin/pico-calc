# Audio and backlight: which one gets hardware PWM, which gets PIO?

Status: design note, written 2026-12-16 (revised after reading `~/pico-extras`),
**decision recorded 2026-12-20** (see "Decision" just below). The analysis
after that is the reasoning as it stood before the decision; places where
later work settled something that was open are marked **(resolved)**. The
original claims came from `~/.pico-sdk/sdk/2.2.0`, `~/pico-examples` and
`~/pico-extras`; claims about parts that could not be checked are marked
**(unverified)**.

## Decision (2026-12-20)

**Audio on PIO, backlight on hardware PWM** (Option B below), but with our own
PIO program, not `pico_audio_pwm`.

- **Audio** is `libraries/audio` (its own repo, `pico-libraries-audio`). One
  PIO state machine runs an 8-bit PWM program (`src/audio.pio`); a DMA channel,
  paced by a DMA timer at 16 kHz, copies 8-bit samples straight from flash into
  its FIFO. The carrier is `clk_sys / 515`, about 291 kHz at 150 MHz. The
  system clock does not have to be changed. The PIO state machine, DMA channel
  and DMA timer are claimed dynamically.
- **Backlight** stays on hardware PWM: `DISP_BL` (GPIO12) is slice 6 channel A,
  driven as `Tft` already does with `pwm_set_gpio_level()`. With audio on PIO,
  `AUDIO_PWM` (GPIO13) is no longer a PWM pin, so nothing else uses slice 6 and
  the backlight can pick any frequency (the CAT4104 wants 100 Hz to 5 kHz).
  There is no PIO backlight program and no `Tft` change. **Working:** the
  backlight on hardware PWM has been observed to work on the board. It has not
  been run at the same time as audio playing, but there is nothing to
  interfere: the two share no hardware (GPIO13 is a PIO pin, slice 6 is the
  backlight's alone). The one coupling left is electrical (backlight current
  pulses on the supply showing up as a buzz in the audio, if the dimming
  frequency is audible); listen for it when both are running.
- **Why not `pico_audio_pwm`:** it takes buffers the CPU fills, converts them to
  32-bit command words (so sounds pre-encoded in flash would take 4 bytes per
  sample instead of 1) and runs at a fixed 22.058 kHz that only holds with a
  48 MHz PIO clock. Its own `sine_wave` example calls `set_sys_clock_48mhz()`.
  That does not fit "DMA straight from flash" and "don't change the system
  clock". It was still worth having: running its `sine_wave` example on the
  calculator (built against `~/pico-extras`, since removed from this repo)
  proved the audio hardware. The carrier showed 353 kHz (48 MHz / 136) with
  varying duty, the RC filter output was the expected sine, and the PAM8302A
  gave a good tone into a 4 ohm speaker.
- **Measured and datasheet numbers worth keeping:**
  - Filter: R23 10 kohm in series, C30 10 nF and R24 1.2 kohm to ground,
    then C31 100 nF into the amp. The divider is 1.2 / 11.2, so the DC level at
    `AUD_FILT` is about 0.18 V at mid-level and a half-scale sine is about
    0.18 V p-p. At `AMP_INP`, 150 mV p-p was measured, as predicted.
  - PAM8302A: fixed gain 23.5 dB (about 15x), internal input resistance
    10 kohm, input bias about VDD/2, internal oscillator 250 kHz typical
    (200 to 300 kHz), SD pin needs 1.2 V or more, quiescent current about 4 mA.
    So half scale gives roughly 2.2 V p-p across the speaker, and full scale
    roughly 4.4 V p-p.
  - **Risk:** the PIO carrier (about 291 kHz) is close to the amp's own
    oscillator (about 250 kHz; the sample example's 353 kHz carrier was similarly
    close). The burst-within-burst structure seen on a speaker pin may be
    beating between the two (not confirmed). It is probably inaudible, but if a
    whine shows up, the carrier is the first thing to change. A higher carrier means fewer PWM bits
    (7 bits at about 580 kHz).
- **Pops:** the amp wakes only while the pin toggles (D2, R25, C33), and the
  filter DC level is AC-coupled into a 15x amp, so a step in the PWM average is
  a loud thump. `libraries/audio` ramps the PWM level between 0 and mid-level
  over 40 ms on wake and sleep, and ramps in and out of every sound.

`boards/calc_v1.h` used to say "Never give GPIO12 the PWM function: dim the
backlight with PIO instead." It has been changed to match this decision
(GPIO12 is hardware PWM; GPIO13 is a PIO pin).

**Key finding from pico-extras:** the only audio-over-PWM library in these
repos, `pico_audio_pwm`, is implemented with **PIO**, not the hardware PWM
slices (details under "Prior art" below). There is no stock hardware-PWM audio
example anywhere in the SDK, pico-examples or pico-extras.

## The constraint

Two board nets that matter live on the same PWM slice, and the PCB fixes both:

| Net            | GPIO | RP2350 PWM slice/channel | Load                                   |
|----------------|------|--------------------------|----------------------------------------|
| `DISP_BL`      | 12   | slice 6, channel A       | CAT4104 EN/PWM input (LED driver)      |
| `AUDIO_PWM`    | 13   | slice 6, channel B       | RC filter, then PAM8302A class-D amp   |

Both channels of a slice share one counter, so they share **wrap** (period) and
**clock divider**. Only the compare level is per-channel. So with hardware PWM
on both pins, the backlight is forced to the audio carrier frequency and to the
audio's counter range.

`calc_v1.h` recorded the earlier decision "dim the backlight with PIO instead."
This note was the reasoning behind that and what the alternatives would cost.
That decision has since been reversed (see "Decision" above).

The two loads want very different PWM:

|                     | Audio                                   | Backlight                          |
|---------------------|-----------------------------------------|------------------------------------|
| Frequency           | High carrier, well above audible, so the RC filter can remove it. The existing design notes assume about 146-586 kHz. | Low: a few hundred Hz to a few kHz is plenty. Must be above visible flicker and camera banding. |
| Resolution          | 8 bits or more                          | 6-8 bits is fine                   |
| Value changes       | Every audio sample (tens of kHz)        | Rarely (user changes brightness)   |
| Glitch sensitivity  | Audible                                 | Invisible                          |

## Prior art in the repos

- **`pico-extras/src/rp2_common/pico_audio_pwm`** (PIO audio): one state
  machine per channel, one DMA channel per channel, pin set to a PIO function
  (`GPIO_FUNC_PIO0/1`). The PIO program (`audio_pwm.pio`) generates each
  output cycle from a high length and a low length unpacked from a 32-bit
  command word. Samples are quantized to 7 bits and the remaining 9 bits are
  recovered by dithering over 16 cycles per sample. The sources describe a
  carrier of about 350 kHz and a sample rate of 22.058 kHz (11.029 kHz with
  `AUDIO_HALF_FREQ`), with an optional noise-shaped variant. Each sample is
  one 32-bit command word by DMA, so DMA runs at the sample rate, not the
  carrier rate. It sits on the `pico_audio` framework (buffer pools, sample
  conversion using the interpolators, an optional core 1 worker), and
  `PICO_AUDIO_PWM_PIO` must be 0 or 1. It is a mono/stereo audio streamer,
  not a sound-effect player.
- **`pico-extras` also has `pico_audio_i2s` and `pico_audio_spdif`**, not
  useful here (no I2S DAC on the board).
- **`pico-examples/pio/pwm`**: a 7-instruction PIO PWM for LED dimming;
  period is loaded into ISR, levels go through the FIFO, and `pull noblock`
  reuses the last level when the FIFO is empty.
- **`pico-examples/pwm/hello_pwm`, `pwm/led_fade`**: hardware PWM API. The
  `led_fade` example updates the level from a wrap interrupt, which is
  workable for a slow fade but not for audio.
- **`pico-examples/dma/channel_irq`**: pushes a wavetable of 0/1 bits to a
  GPIO as "crude PWM" and points to the PIO PWM example as the better way.
  It is not a hardware-PWM audio example.

So for hardware-PWM audio you would be assembling it yourself (hardware PWM
slice, a DMA channel writing the compare register, a DMA timer or the slice's
wrap DREQ to pace it), with no stock library to start from. For PIO audio there
is a library, with its dependencies and limits.

## Options

### A. Audio on hardware PWM, backlight on PIO (the current plan)

**Pros**
- Audio keeps its natural fit: the pin is already on slice 6 B, and the slice
  can be set to whatever carrier and wrap the audio wants, with nobody else
  touching it. See `~/pico-examples/pwm/hello_pwm` and `pwm/led_fade` for the
  hardware API.
- The PWM compare register is double-buffered by the hardware: a new level
  takes effect at the next counter wrap, so there are no mid-period glitches
  and no PIO program to get right.
- Hardware PWM can do 8 bits at about 586 kHz at a 150 MHz `clk_sys`
  (150 MHz / 256). The stock PIO PWM example cannot (see B).
- The backlight is the easy half to move to PIO: it needs a low frequency, a
  low update rate and no DMA. A PIO program holds its last value, so the CPU
  writes the FIFO only when brightness changes.
- Backlight dimming frequency is chosen freely (for example 1-5 kHz), so it can
  be set to whatever the CAT4104 handles well.

**Cons**
- There is no stock hardware-PWM audio code in the SDK, pico-examples or
  pico-extras to start from. The audio path (PWM slice, DMA into the compare
  register, pacing from a DMA timer or the slice wrap DREQ, optional
  dither/volume) is yours to write, using `hello_pwm` for the PWM API only.
- Spends one PIO state machine and a few instructions on the backlight. The
  RP2350 has 3 PIO blocks of 4 state machines and 32 instructions each; the
  display's `spi3.pio` already uses one state machine on one block, and a
  WS2812 status LED on GPIO3 would use another. Tight but fine **(not counted
  exactly)**.
- Backlight PWM is software-defined, so it is one more PIO program to build
  and test. The starting point is `~/pico-examples/pio/pwm/pwm.pio` (7
  instructions, with `pwm.c` as the driver).
- The framebuffer library (`~/pico-display/libraries/framebuffer`, `Tft`)
  currently drives its backlight with hardware PWM through `pwm_set_gpio_level()`.
  It would need a PIO backlight option instead. (The display test on calc_v1
  uses that hardware PWM backlight as is, since it doesn't run audio.)
- If the PIO state machine is stopped or reset, GPIO12 holds whatever level it
  last had, which could be "backlight stuck on" or "stuck off".

### B. Audio on PIO, backlight on hardware PWM

**Pros**
- Backlight is the trivial part: set slice 6 up and call
  `pwm_set_gpio_level()`, as `Tft` already does. No framebuffer changes, and no
  new PIO backlight program to write.
- With audio on PIO, nothing else uses slice 6 (GPIO13 would be a PIO pin),
  so the backlight can pick any frequency and wrap with no coupling to audio.
- There is a real starting point from Raspberry Pi for audio (`pico_audio_pwm`),
  rather than writing the DMA/PWM path from scratch (whether it is still maintained is unverified).

**Cons**
- The stock PIO PWM example costs 2 PIO cycles per count, so its frequency is
  roughly `sm_clk / (2 * period + a few)`. At 150 MHz that is about 586 kHz at
  7 bits, or about 293 kHz at 8 bits. Getting 8 bits at 586 kHz would need a
  different, tighter PIO program.
- Audio has to be fed to the state machine by DMA. That is doable (the same
  holds for hardware PWM, and in both cases a DMA timer can pace transfers at
  the audio sample rate, since the PWM compare register and the PIO example's
  `pull noblock` both hold the last value), but there is more custom code on the part that is
  hardest to debug, because audio defects are audible and the PIO program has
  no hardware double-buffering of the compare value (the example reloads
  after each period via `pull noblock`).
- Stock PIO audio exists (`pico_audio_pwm`, see Prior art), but it brings
  the `pico_audio` framework, runs at a fixed 22 kHz sample rate (11 kHz in
  half-rate mode) with 7-bit quantization plus dither, and fixes the
  PIO block to 0 or 1. Fine for key clicks and chatter, less so for anything
  that needs more bandwidth.
- It's written around streamed buffers, not triggered sound effects, so the
  sample store, fades and amplifier timing would still be your code on top.
- **(Resolved)** the library never sets a PIO clock divider, and the rates
  assume a 48 MHz PIO clock (its example calls `set_sys_clock_48mhz()`). At the
  RP2350's default 150 MHz the carrier and sample rate would be about 3 times
  higher. The carrier measured on the board was 353 kHz with the clock at
  48 MHz, as expected (48 MHz / 136).
- **(Resolved)** the library builds for RP2350 with SDK 2.3.1 and runs on the
  calculator board.

### C. Both on hardware PWM, sharing slice 6

Only workable if one frequency suits both loads.

**Pros**
- No PIO at all, no extra code beyond the two `pwm_set_gpio_level()` calls.

**Cons**
- With the existing audio carrier (hundreds of kHz) the backlight would be
  dimmed at that frequency. The CAT4104 datasheet only promises accurate
  dimming at 100 Hz-5 kHz (up to 50 kHz above 10% duty), so it cannot be
  expected to follow a carrier that fast.
- Lowering the shared carrier to suit the backlight (say 20-30 kHz) puts the
  audio carrier near the audible band and makes the RC filter much less
  effective. The PAM8302A is a class-D amp, so carrier leakage matters.
- Any audio change to wrap or divider (volume steps that change the carrier,
  sample-rate changes) silently changes the backlight brightness and
  frequency, and vice versa. Both pieces of firmware have to cooperate on one
  slice.
- A `Tft`-style `pwm_init()` on GPIO12 would reconfigure the audio's slice
  under it. The `calc_v1.h` note ("never give GPIO12 the PWM function") exists
  to prevent exactly this.

### D. Backlight on/off only (a plain GPIO)

**Pros**
- Zero PIO and zero PWM. This is what the display test did before it got PWM.
- No coupling with audio at all.

**Cons**
- No brightness control, which is a real loss for a battery-powered device
  (backlight is a large share of the power budget).

## Comparison

| | A: audio PWM, BL PIO | B: audio PIO, BL PWM | C: both PWM | D: BL on/off |
|---|---|---|---|---|
| Audio carrier/resolution | Best (hardware, ~8 bit at ~586 kHz) | Stock lib: ~350 kHz, 7 bit + dither, 22 kHz rate | Compromised | Best |
| Backlight dimming | Yes, free frequency | Yes | Yes, but wrong frequency | No |
| PIO cost | 1 SM, ~7 instr | 1 SM | none | none |
| Audio and backlight independent | Yes | Yes | No | Yes |
| New code | PIO backlight + `Tft` hook + own audio path | adapt `pico_audio_pwm` + own effects layer | own audio path | none |
| Risk | Low-medium (write DMA/PWM audio) | Medium (RP2350 port, clock divider) | Medium (coupling) | None |

## Recommendation (as written 2026-12-16; superseded by the decision above)

The pico-extras finding makes this closer than I first wrote, but I would
still lean to Option A, with B a credible alternative.

- **A** keeps audio on the hardware that suits it (8 bits, high carrier, glitch-free
  compare latching, no fixed sample rate) and puts the less demanding load
  (backlight, a few kHz, rare updates) on PIO. The cost is writing the
  PWM+DMA audio path yourself, and a small PIO backlight program (based on
  `pio/pwm`).
- **B** gets an existing audio library and trivial backlight code, but the
  audio is fixed at a 22 kHz sample rate with 7-bit-plus-dither quality, drags
  in `pico_audio`, and has two unverified points (clock divider, RP2350
  support). For key clicks and droid chatter, 22 kHz may be enough; for
  anything wider-band it isn't.

Pick B if getting sound working soonest matters and the effects are
low-bandwidth. Pick A if audio quality/headroom or avoiding the `pico_audio`
dependency matters more. Use D (plain on/off backlight) until either is built.

## Things to check before committing to it

(Status on 2026-12-20 is in the notes marked "now".)

1. **CAT4104 datasheet (checked):** accurate linear dimming for 100 Hz-5 kHz
   down to 1% duty; up to 50 kHz is supported only for duty above 10%. Held
   low for about 4 ms it enters shutdown. So the backlight period should be
   100 Hz-5 kHz, and the audio carrier (hundreds of kHz) is far outside the
   range, which rules out C.
2. **Audio carrier** (now: about 291 kHz from our own PIO program; filter
   corner about 15 kHz; amp oscillator 250 kHz typical, which is close, see
   "Decision"): choose it from the RC filter corner and the PAM8302A
   (not from the existing `audio.c` comments, which are an untested design
   input). If considering B, also check that the library's roughly 350 kHz
   carrier suits that RC filter, and how its PIO clock divider is set at
   150 MHz.
2a. **If considering B:** build `pico_audio_pwm` for RP2350 under SDK 2.2.0
   and confirm the 22 kHz rate on a scope or logic analyser before designing
   around it. (Now: done; it builds under SDK 2.3.1 and the 353 kHz carrier at
   a 48 MHz clock was seen on the board. Not used in the end.)
3. **PIO budget:** after the display (`spi3.pio`), status LED (`ws2812`) and
   backlight programs are all loaded, confirm each block's 32-instruction
   memory and the 4 state machines per block are not exhausted. (Now: the
   backlight needs no PIO. Audio uses 1 state machine and 7 instructions, and is
   claimed dynamically.)
4. **Pin state on exit/reset:** decide what the backlight pin should do if the
   backlight state machine is stopped (CAT4104 EN may need a pull-down or
   pull-up so a stopped state machine leaves a known state). (Now: no backlight
   state machine. The audio pin is driven low from the CPU whenever audio is
   asleep, which also lets the amp shut itself off.)

## References

- `boards/calc_v1.h`: pin map and the "never give GPIO12 the PWM function" note.
- `~/pico-extras/src/rp2_common/pico_audio_pwm/` (`audio_pwm.pio`,
  `audio_pwm.c`, `sample_encoding.*`): PIO-based audio output.
- `~/pico-examples/pio/pwm/` (`pwm.pio`, `pwm.c`): PIO PWM, side-set output,
  `pull noblock` to reload the duty value.
- `~/pico-examples/pwm/hello_pwm`, `pwm/led_fade`: hardware PWM API.
- `~/pico-display/libraries/framebuffer/src/tft.cpp`: current hardware-PWM
  backlight code, which would need a PIO alternative.
