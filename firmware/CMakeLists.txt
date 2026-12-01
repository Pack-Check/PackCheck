# =========================================================
# PackCheck cart firmware - top-level build file
# Firmware version lives here. Bump it for every release;
# it is printed at boot and (later) sent in every MQTT status.
# =========================================================
cmake_minimum_required(VERSION 3.16)

set(PROJECT_VER "0.15.1")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(packcheck)
