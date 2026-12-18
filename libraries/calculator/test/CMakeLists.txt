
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
