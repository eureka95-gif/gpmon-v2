cmake_minimum_required(VERSION 3.15)
find_package(bouffalo_sdk REQUIRED HINTS $ENV{BL_SDK_BASE})
sdk_add_include_directories(.)
sdk_add_include_directories("${CMAKE_CURRENT_SOURCE_DIR}/src")
sdk_add_include_directories("${CMAKE_CURRENT_SOURCE_DIR}/include")
sdk_set_main_file(src/main.c)
project(GPMon_v2 C CXX ASM)
target_sources(app PRIVATE
  src/main.c src/capture.c src/framing.c src/queue.c src/flash_spool.c
  src/tcp_sender.c src/wifi_prov.c src/web.c src/decode.c src/ota.c
  src/ble.c src/reboot.c src/auth.c src/counters.c src/common.c src/hal.c
)
target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
