
add_library(calculator INTERFACE)

target_sources(calculator INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/src/battery.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/input.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/keyboard.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/output.cpp
)

target_include_directories(calculator INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/include
)

target_link_libraries(calculator INTERFACE
    pico_stdlib
    hardware_adc
    hardware_gpio
)

add_subdirectory(test)
