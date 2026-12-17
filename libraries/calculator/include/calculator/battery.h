#pragma once

#include <cstdint>

// Battery voltage monitor.
//
// BATT2 (GPIO29, ADC3) is the battery voltage divided by 2.
//
// The ADC free-runs, converting BATT2 every sample_us and pushing the results
// to its FIFO (so this class owns the ADC; it can't be shared with other
// channels).
//
// Usage: call setup() once at init, then call loop() very often from the main
// loop (at least every few ms; the FIFO holds only 4 samples and drops new ones
// when full). loop() drains the FIFO into the running average. Call mv() at
// any time to get the running average of the battery voltage.

class Battery
{

public:

    Battery() : _initialized(false), _adc_sum(0) {}

    void setup();

    void loop();

    // Battery voltage in integer millivolts (running average).
    // Returns 0 until the first sample has been taken.
    int mv() const;

    // Number of samples taken since setup() (for debug/test).
    uint32_t samples() const { return _samples; }

    // time between samples; slowest possible is 48 MHz / 65536 = ~1365 us
    static constexpr uint32_t sample_us = 1000;

    // running average length (samples)
    static constexpr uint32_t sample_avg = 64;

private:

    // 12-bit adc, 3.3 V reference
    static constexpr uint32_t adc_val_max = 4096;
    static constexpr uint32_t adc_mv_max = 3300;

    // BATT2 is battery / 2
    static constexpr uint32_t divider = 2;

    bool _initialized;

    uint32_t _samples = 0;

    // Exponential running average, scaled up by sample_avg:
    //   sum = sum - sum / N + new   (steady state: sum = N * average)
    // Holds up to sample_avg * 4096.
    uint32_t _adc_sum;
};
