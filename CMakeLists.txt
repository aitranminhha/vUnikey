cmake_minimum_required(VERSION 3.22)
project(vUnikey VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VUNIKEY_BUILD_TESTS "Build vUnikeyCore unit tests" ON)
option(VUNIKEY_BUILD_HOOK "Build Portable WH_KEYBOARD_LL backend (Windows)" ON)
option(VUNIKEY_BUILD_TSF "Build TSF COM DLL backend (Windows)" ON)
option(VUNIKEY_BUILD_UI "Build Win32 System Tray & Dialog UI (Windows)" ON)

if(MSVC)
    # Static link CRT (/MT) for Portable single-exe reliability
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/W4 /utf-8 /permissive-)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_subdirectory(src/vUnikeyCore)
add_subdirectory(src/vUnikeyAI)

if(WIN32)
    # Enable as modules are implemented in Phases 2 & 3
    if(VUNIKEY_BUILD_HOOK AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/vUnikeyHook/CMakeLists.txt")
        add_subdirectory(src/vUnikeyHook)
    endif()
    if(VUNIKEY_BUILD_TSF AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/vUnikeyTSF/CMakeLists.txt")
        add_subdirectory(src/vUnikeyTSF)
    endif()
    if(VUNIKEY_BUILD_UI AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/vUnikeyUI/CMakeLists.txt")
        add_subdirectory(src/vUnikeyUI)
    endif()
endif()

if(VUNIKEY_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/core_tests/CMakeLists.txt")
    enable_testing()
    add_subdirectory(tests/core_tests)
endif()
