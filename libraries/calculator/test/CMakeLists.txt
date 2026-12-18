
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

# switch_test

add_executable(switch_test switch_test.cpp)

pico_enable_stdio_uart(switch_test 0)
pico_enable_stdio_usb(switch_test 1)

target_link_libraries(switch_test PRIVATE
    pico_stdlib
    pico_stdio_usb
    calculator
    misc
)

pico_add_extra_outputs(switch_test)
print_size(switch_test)
