add_library(vUnikeyHook STATIC
    src/window_info.cpp
    src/input_sender.cpp
    src/keyboard_hook.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../vUnikeyTSF/src/shared_state.cpp"
)

target_include_directories(vUnikeyHook
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../vUnikeyTSF/include"
)

target_link_libraries(vUnikeyHook
    PUBLIC
        vUnikeyCore
        vUnikeyAI
    PRIVATE
        user32
        shell32
        ole32
)

target_compile_features(vUnikeyHook PUBLIC cxx_std_20)
