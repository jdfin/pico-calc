#include <cstdint>
//
#include "pico/stdlib.h"
//
#include "hardware/adc.h"
//
#include "calculator/battery.h"


void Battery::setup()
{
    static_assert(PIN_BATT2 >= 26 && PIN_BATT2 <= 29, "BATT2 must be an ADC pin");

    adc_init();
    adc_gpio_init(PIN_BATT2);
    adc_select_input(PIN_BATT2 - 26);

    adc_fifo_setup(true,     // use fifo
                   false, 0, // no dma
                   true,     // bit 15 is error flag
                   false);   // 16 bits in fifo (not shifted to 8)

    // divide 48 MHz clock down to sample period
    adc_set_clkdiv(48'000'000 / sample_us - 1);

    _adc_sum = 0;
    _samples = 0;
    _initialized = true;

    adc_run(true);
}


void Battery::loop()
{
    if (!_initialized)
        return;

    while (!adc_fifo_is_empty()) {

        const uint16_t raw = adc_fifo_get();

        if (raw & (1u << 15))
            continue; // conversion error; ignore

        const uint32_t adc_val = raw & (adc_val_max - 1);

        if (_samples == 0)
            _adc_sum = adc_val * sample_avg; // seed the average
        else
            _adc_sum =
                _adc_sum - (_adc_sum + sample_avg / 2) / sample_avg + adc_val;

        _samples++;
    }
}


int Battery::mv() const
{
    if (_samples == 0)
        return 0;

    const uint32_t denom = sample_avg * adc_val_max;

    // average adc value * (3300 / 4096) * 2, rounded, without losing the
    // fractional part of the average
    return (_adc_sum * adc_mv_max * divider + denom / 2) / denom;
}
