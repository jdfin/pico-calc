
add_compile_options(-Wall -Wextra -Werror)

# battery_test

add_executable(battery_test battery_test.cpp)

pico_enable_stdio_uart(battery_test 0)
pico_enable_stdio_usb(battery_test 1)

target_link_libraries(battery_test PRIVATE
    pico_stdlib
    pico_stdio_usb
    calculator
    misc
)

pico_add_extra_outputs(battery_test)
print_size(battery_test)

# input_test

add_executable(input_test input_test.cpp)

pico_enable_stdio_uart(input_test 0)
pico_enable_stdio_usb(input_test 1)

target_link_libraries(input_test PRIVATE
    pico_stdlib
    pico_stdio_usb
    calculator
    misc
)

pico_add_extra_outputs(input_test)
print_size(input_test)

# pgood_test

add_executable(pgood_test pgood_test.cpp)

pico_enable_stdio_uart(pgood_test 0)
pico_enable_stdio_usb(pgood_test 0)

target_link_libraries(pgood_test PRIVATE
    pico_stdlib
    calculator
)

pico_add_extra_outputs(pgood_test)
print_size(pgood_test)

# pwr_keep_test

add_executable(pwr_keep_test pwr_keep_test.cpp)

pico_enable_stdio_uart(pwr_keep_test 0)
pico_enable_stdio_usb(pwr_keep_test 0)

target_link_libraries(pwr_keep_test PRIVATE
    pico_stdlib
    calculator
)

pico_add_extra_outputs(pwr_keep_test)
print_size(pwr_keep_test)

# kbd_test

add_executable(kbd_test kbd_test.cpp)

pico_enable_stdio_uart(kbd_test 0)
pico_enable_stdio_usb(kbd_test 1)

target_link_libraries(kbd_test PRIVATE
    pico_stdlib
    pico_stdio_usb
    calculator
    misc
)

pico_add_extra_outputs(kbd_test)
print_size(kbd_test)
