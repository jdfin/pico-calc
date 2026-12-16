# Sound effects library. The sound data is generated at build time by
# tools/make_sounds.py (standard-library Python, no packages needed).

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(SOUNDS_SCRIPT ${PROJECT_SOURCE_DIR}/tools/make_sounds.py)
set(SOUNDS_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)

add_custom_command(
    OUTPUT ${SOUNDS_DIR}/sounds.c ${SOUNDS_DIR}/sounds.h
    COMMAND ${Python3_EXECUTABLE} ${SOUNDS_SCRIPT} --out-dir ${SOUNDS_DIR}
            --wav-dir ${CMAKE_BINARY_DIR}/sound_previews
    DEPENDS ${SOUNDS_SCRIPT}
    COMMENT "Generating sound effects"
    VERBATIM)

add_library(audio STATIC
    audio.c
    ${SOUNDS_DIR}/sounds.c)

target_include_directories(audio PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}
    ${SOUNDS_DIR})

target_link_libraries(audio PUBLIC
    pico_stdlib
    pico_sync
    pico_rand
    hardware_clocks
    hardware_dma
    hardware_irq
    hardware_pwm)
