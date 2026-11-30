cmake_minimum_required(VERSION 3.20)
project(Volume3Native VERSION 0.3.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

enable_testing()

add_compile_definitions(UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS _WIN32_WINNT=0x0A00 WINVER=0x0A00)

add_executable(test_core
    tests/test_core.cpp
    src/core/config.cpp
)
if(WIN32)
    target_link_libraries(test_core PRIVATE shell32 ole32 uuid)
endif()
add_test(NAME CoreUnitTests COMMAND test_core)

if(WIN32)
    add_executable(volume-3 WIN32
        src/core/config.cpp
        src/audio/wasapi_audio.cpp
        src/ui/highlight_window.cpp
        src/ui/osd_window.cpp
        src/ui/settings_window.cpp
        src/input/mouse_hook.cpp
        src/main.cpp
        resources/volume3.rc
    )
    target_include_directories(volume-3 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/resources")
    if(MSVC)
        target_compile_options(volume-3 PRIVATE /O2 /W3 /utf-8)
        target_link_options(volume-3 PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup /MANIFEST:NO)
    else()
        target_compile_options(volume-3 PRIVATE -O2 -Wall -Wextra)
        target_link_options(volume-3 PRIVATE -mwindows -municode -static -static-libgcc -static-libstdc++ -s)
    endif()
    target_link_libraries(volume-3 PRIVATE
        user32 gdi32 gdiplus shell32 comctl32 ole32 uuid advapi32 psapi
    )
endif()
