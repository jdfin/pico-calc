#pragma once

#include <cstdint>

// Keyboard matrix scanner for the calculator board: 7 rows x 5 columns, 30
// keys, one diode per key (cathode to the row), so any combination of keys
// reads correctly. One row at a time is driven low; the columns have pull-ups,
// and a low column is a pressed key.
//
// Usage: call setup() once at init, then loop() very often from the main loop,
// and take events with get_event(). loop() scans one row per row_us, so the
// whole keyboard is scanned every 7 ms. A key changes state after it reads the
// same for debounce_scans scans (14 to 21 ms). A key already held at setup()
// is reported as a press. A key pressed and released while loop() isn't being
// called is lost.

class Keyboard
{

public:

    enum class Key : uint8_t {
        Sst, Bst, Gto, F, G,
        XY, Roll, Sto, Rcl, Sum,
        Enter, Chs, Eex, Clx,
        Minus, N7, N8, N9,
        Plus, N4, N5, N6,
        Times, N1, N2, N3,
        Divide, N0, Dp, RS,
        None, // no key; also the number of keys
    };

    static constexpr int key_count = int(Key::None);

    struct Event {
        Key key;
        bool pressed; // false: released
    };

    Keyboard() {}

    void setup();

    void loop();

    // Take the oldest event. Returns false if there are none. If more than
    // queue_len events pile up, the newest are dropped (is_down() stays right).
    bool get_event(Event &event);

    // Debounced state of a key.
    bool is_down(Key key) const;

    // Key legend, for debugging and tests.
    static const char *name(Key key);

    static constexpr uint32_t row_us = 1000;
    static constexpr int debounce_scans = 3;
    static constexpr uint32_t queue_len = 32; // a power of 2

private:

    static constexpr int row_count = 7;
    static constexpr int col_count = 5;

    static const Key key_map[row_count][col_count];

    void drive(int row, bool active);
    void update(Key key, bool down);

    int _row = 0;           // the row being driven
    uint32_t _row_time = 0; // when it was driven
    uint32_t _down = 0;     // debounced state, one bit per key
    uint8_t _count[key_count] = {}; // scans that disagreed with _down

    Event _queue[queue_len] = {};
    uint32_t _head = 0; // events put
    uint32_t _tail = 0; // events taken
};
