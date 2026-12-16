# Bring-up test for the audio circuit: plays each sound on command over USB serial.

add_executable(audio_test main.c)

target_link_libraries(audio_test audio pico_stdlib)

pico_enable_stdio_usb(audio_test 1)
pico_enable_stdio_uart(audio_test 0)

pico_add_extra_outputs(audio_test)
print_size(audio_test)
