
add_compile_options(-Wall -Wextra -Werror)

add_executable(blink
    blink.c
)

target_link_libraries(blink PRIVATE
    pico_stdlib
    pico_status_led
)

pico_add_extra_outputs(blink)
print_size(blink)
