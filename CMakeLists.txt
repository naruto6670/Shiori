cmake_minimum_required(VERSION 3.20)
project(Shiori LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8;/EHsc>")
    add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(galpad_core STATIC
    src/core/matcher.cpp
    src/core/mapper_engine.cpp
    src/config/simple_json.cpp
    src/config/config_store.cpp
)
target_include_directories(galpad_core PUBLIC src)

add_executable(GalPad WIN32
    src/brand/shiori.rc
    src/ui/wheel_window.cpp
    src/output/game_audio.cpp
    src/app/wheel_actions.cpp
    src/app/main.cpp
    src/app/app_controller.cpp
    src/input/xinput_provider.cpp
    src/output/win32_emitter.cpp
    src/output/screenshot.cpp
    src/system/window_watcher.cpp
    src/ui/tray_icon.cpp
    src/ui/osd_window.cpp
    src/ui/settings_window.cpp
)
set_property(SOURCE src/brand/shiori.rc PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/brand/shiori.ico"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/brand/idle.ico"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/brand/pause.ico"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/brand/skip.ico")
set_target_properties(GalPad PROPERTIES OUTPUT_NAME Shiori)
target_include_directories(GalPad PRIVATE src/brand)
# Keep existing desktop and startup shortcuts working.
add_custom_command(TARGET GalPad POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:GalPad>" "$<TARGET_FILE_DIR:GalPad>/GalPad.exe"
    VERBATIM)

target_link_libraries(GalPad PRIVATE
    galpad_core
    gdiplus
    user32
    shell32
    gdi32
    comctl32
    comdlg32
    advapi32
    ole32
    windowscodecs
    dwmapi
)

enable_testing()
add_executable(galpad_tests tests/core_tests.cpp)
target_link_libraries(galpad_tests PRIVATE galpad_core)
add_test(NAME galpad_core_tests COMMAND galpad_tests)
