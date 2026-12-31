#include "calculator/keyboard.h"

#include "hardware/gpio.h"
#include "pico/time.h"

using Key = Keyboard::Key;

// [row][column], from the schematic
const Key Keyboard::key_map[row_count][col_count] = {
    {Key::Sst, Key::Bst, Key::Gto, Key::F, Key::G},
    {Key::XY, Key::Roll, Key::Sto, Key::Rcl, Key::Sum},
    {Key::Enter, Key::None, Key::Chs, Key::Eex, Key::Clx},
    {Key::Minus, Key::N7, Key::None, Key::N8, Key::N9},
    {Key::Plus, Key::N4, Key::None, Key::N5, Key::N6},
    {Key::Times, Key::N1, Key::None, Key::N2, Key::N3},
    {Key::Divide, Key::N0, Key::None, Key::Dp, Key::RS},
};


void Keyboard::setup()
{
    static_assert(row_count == PIN_KBD_ROW_COUNT);
    static_assert(col_count == PIN_KBD_COL_COUNT);

    // inactive rows are driven high; the diodes keep rows from fighting
    for (int r = 0; r < row_count; r++) {
        gpio_init(PIN_KBD_ROW_0 + r);
        gpio_put(PIN_KBD_ROW_0 + r, true);
        gpio_set_dir(PIN_KBD_ROW_0 + r, GPIO_OUT);
    }
    for (int c = 0; c < col_count; c++) {
        gpio_init(PIN_KBD_COL_0 + c);
        gpio_set_dir(PIN_KBD_COL_0 + c, GPIO_IN);
        gpio_pull_up(PIN_KBD_COL_0 + c);
    }

    _row = 0;
    drive(_row, true);
    _row_time = time_us_32();
}


void Keyboard::loop()
{
    if (time_us_32() - _row_time < row_us)
        return;

    // the row has had row_us to settle
    const uint32_t cols = gpio_get_all();
    for (int c = 0; c < col_count; c++) {
        const Key key = key_map[_row][c];
        if (key != Key::None)
            update(key, (cols & (1u << (PIN_KBD_COL_0 + c))) == 0);
    }

    drive(_row, false);
    _row = (_row + 1) % row_count;
    drive(_row, true);
    _row_time = time_us_32();
}


bool Keyboard::get_event(Event &event)
{
    if (_tail == _head)
        return false;
    event = _queue[_tail++ % queue_len];
    return true;
}


bool Keyboard::is_down(Key key) const
{
    return key != Key::None && (_down & (1u << int(key))) != 0;
}


const char *Keyboard::name(Key key)
{
    static const char *const names[key_count] = {
        "SST", "BST", "GTO", "f", "g",
        "x<>y", "ROLL", "STO", "RCL", "SUM+",
        "ENTER", "CHS", "EEX", "CLx",
        "-", "7", "8", "9",
        "+", "4", "5", "6",
        "x", "1", "2", "3",
        "/", "0", ".", "R/S",
    };
    return key == Key::None ? "none" : names[int(key)];
}


void Keyboard::drive(int row, bool active)
{
    gpio_put(PIN_KBD_ROW_0 + row, !active);
}


void Keyboard::update(Key key, bool down)
{
    const int k = int(key);

    if (down == is_down(key)) {
        _count[k] = 0;
        return;
    }
    if (++_count[k] < debounce_scans)
        return;

    _count[k] = 0;
    _down ^= 1u << k;
    if (_head - _tail < queue_len)
        _queue[_head++ % queue_len] = {key, down};
}
