cmake_minimum_required(VERSION 3.22)

add_library(vUnikeyTSF SHARED
    src/guids.cpp
    src/shared_state.cpp
    src/display_attr.cpp
    src/edit_session.cpp
    src/langbar_button.cpp
    src/text_service.cpp
    src/register.cpp
    src/dllmain.cpp
    vUnikeyTSF.rc
    vUnikeyTSF.def
)

# Output architecture-specific DLL names matching ADR-001 & installer expectations
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set_target_properties(vUnikeyTSF PROPERTIES OUTPUT_NAME "vUnikeyTSF64")
else()
    set_target_properties(vUnikeyTSF PROPERTIES OUTPUT_NAME "vUnikeyTSF32")
endif()

set_target_properties(vUnikeyTSF PROPERTIES PREFIX "")

target_include_directories(vUnikeyTSF
    PUBLIC  include
)

target_link_libraries(vUnikeyTSF
    PRIVATE
        vUnikeyCore
        ole32
        oleaut32
        uuid
        advapi32
        user32
        gdi32
        shell32
)

target_compile_definitions(vUnikeyTSF PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)

if(MINGW)
    target_link_options(vUnikeyTSF PRIVATE -static -static-libgcc -static-libstdc++)
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        target_link_options(vUnikeyTSF PRIVATE -Wl,--enable-stdcall-fixup)
    endif()
endif()
