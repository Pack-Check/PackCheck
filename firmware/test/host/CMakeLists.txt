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

file(GLOB_RECURSE FIRMWARE_HOST_TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp"
)
add_executable(firmware_host_tests main.cpp ${FIRMWARE_HOST_TEST_SOURCES})
# The same headers the firmware compiles ("logic/....h")
target_include_directories(firmware_host_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../main)
if(MSVC)
    target_compile_options(firmware_host_tests PRIVATE /W4 /WX)
else()
    target_compile_options(firmware_host_tests PRIVATE -Wall -Wextra -Werror)
endif()

enable_testing()
add_test(NAME firmware_host_tests COMMAND firmware_host_tests)
