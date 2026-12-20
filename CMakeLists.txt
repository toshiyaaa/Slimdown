cmake_minimum_required(VERSION 3.21)

project(Slimdown VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Svg Widgets)
qt_standard_project_setup()

set(SLIMDOWN_COPYRIGHT "Copyright (C) 2026 TOSHIYA INOUE")
set(SLIMDOWN_COMPANY "Fukuoka Shimin Hall Service, Inc.")

configure_file(src/version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/version.h" @ONLY)
configure_file(res/slimdown.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/slimdown.rc" @ONLY)

set(SLIMDOWN_UI
    src/MainWindow.cpp src/MainWindow.h
    src/Theme.cpp src/Theme.h
    src/Compressor.cpp src/Compressor.h
    src/EncoderProbe.cpp src/EncoderProbe.h
    src/Encoders.cpp src/Encoders.h
    src/Containers.cpp src/Containers.h
    src/ProcessUtil.cpp src/ProcessUtil.h
)
qt_add_executable(Slimdown WIN32 src/main.cpp ${SLIMDOWN_UI} "${CMAKE_CURRENT_BINARY_DIR}/generated/slimdown.rc")
# Operates the real window and saves pictures of it:
#   slimdown_ui_test <short video> <long video> <picture folder>
qt_add_executable(slimdown_ui_test tests/ui_test.cpp ${SLIMDOWN_UI})

# Japanese texts of Qt's own dialogs and buttons.
get_filename_component(QT_TRANSLATIONS "${Qt6_DIR}/../../../translations" ABSOLUTE)
foreach(t Slimdown slimdown_ui_test)
    qt_add_resources(${t} "${t}_icons" PREFIX "/" BASE res FILES res/app_icon.ico)
    qt_add_resources(${t} "${t}_theme" PREFIX "/theme" BASE src/theme FILES src/theme/slimdown.qss src/theme/down.svg)
    qt_add_resources(${t} "${t}_i18n" PREFIX "/i18n" BASE "${QT_TRANSLATIONS}" FILES "${QT_TRANSLATIONS}/qtbase_ja.qm")
    target_include_directories(${t} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated" res src)
    target_link_libraries(${t} PRIVATE Qt6::Svg Qt6::Widgets)
    target_compile_definitions(${t} PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    if(MSVC)
        target_compile_options(${t} PRIVATE /utf-8 /W4 /permissive-)
    endif()
endforeach()

# Headless pipeline test: build-<arch>/slimdown_selftest.exe <ffmpeg.exe> <work dir>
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
