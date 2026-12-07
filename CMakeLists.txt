cmake_minimum_required(VERSION 3.21)

project(Slimdown VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

set(SLIMDOWN_COPYRIGHT "Copyright (C) 2026 TOSHIYA INOUE")
set(SLIMDOWN_COMPANY "Fukuoka Shimin Hall Service, Inc.")

configure_file(src/version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/version.h" @ONLY)
configure_file(res/slimdown.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/slimdown.rc" @ONLY)

qt_add_executable(Slimdown WIN32
    src/main.cpp
    src/MainWindow.cpp src/MainWindow.h
    src/Compressor.cpp src/Compressor.h
    src/EncoderProbe.cpp src/EncoderProbe.h
    src/Encoders.cpp src/Encoders.h
    src/Containers.cpp src/Containers.h
    src/ProcessUtil.cpp src/ProcessUtil.h
    "${CMAKE_CURRENT_BINARY_DIR}/generated/slimdown.rc"
)

qt_add_resources(Slimdown "icons"
    PREFIX "/"
    BASE res
    FILES res/app_icon.ico
)

target_include_directories(Slimdown PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated" res)
target_link_libraries(Slimdown PRIVATE Qt6::Widgets)
target_compile_definitions(Slimdown PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
    target_compile_options(Slimdown PRIVATE /utf-8 /W4 /permissive-)
endif()

# Headless pipeline test: build/slimdown_selftest.exe <ffmpeg.exe> <work dir>
qt_add_executable(slimdown_selftest
    tests/selftest.cpp
    src/Compressor.cpp src/Compressor.h
    src/EncoderProbe.cpp src/EncoderProbe.h
    src/Encoders.cpp src/Encoders.h
    src/Containers.cpp src/Containers.h
    src/ProcessUtil.cpp src/ProcessUtil.h
)
target_include_directories(slimdown_selftest PRIVATE src)
target_link_libraries(slimdown_selftest PRIVATE Qt6::Gui)
target_compile_definitions(slimdown_selftest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
    target_compile_options(slimdown_selftest PRIVATE /utf-8 /W4 /permissive-)
endif()
