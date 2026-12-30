# =========================================================
# Host unit tests for the firmware's pure logic (firmware/main/logic).
# Run on a PC, no ESP32 or ESP-IDF needed:
#   cmake -S firmware/test/host -B firmware/test/host/build
#   cmake --build firmware/test/host/build
#   ctest --test-dir firmware/test/host/build --output-on-failure
# =========================================================
cmake_minimum_required(VERSION 3.16)
project(packcheck_firmware_host_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(firmware_host_tests
    main.cpp
    test_top_n.cpp
    test_floor_rule.cpp
    test_calibration_rule.cpp
    test_occupancy_rule.cpp
    test_task_id.cpp
    test_task_assignment_rule.cpp
    test_task_refusal.cpp
    test_mqtt_topics.cpp
    test_mqtt_recovery.cpp
)
# The same headers the firmware compiles ("logic/....h")
target_include_directories(firmware_host_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../main)
if(MSVC)
    target_compile_options(firmware_host_tests PRIVATE /W4 /WX)
else()
    target_compile_options(firmware_host_tests PRIVATE -Wall -Wextra -Werror)
endif()

enable_testing()
add_test(NAME firmware_host_tests COMMAND firmware_host_tests)
