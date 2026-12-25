add_library(vUnikeyAIProtocol INTERFACE)
target_include_directories(vUnikeyAIProtocol INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(vUnikeyAIProtocol INTERFACE vUnikeyCore)

if(WIN32)
    add_library(vUnikeyAI STATIC
        src/named_pipe_provider.cpp
        src/suggestion_popup.cpp
    )
    target_include_directories(vUnikeyAI PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_compile_definitions(vUnikeyAI PRIVATE UNICODE _UNICODE)
    target_link_libraries(vUnikeyAI
        PUBLIC
            vUnikeyCore
        PRIVATE
            user32
            gdi32
    )
    target_compile_features(vUnikeyAI PUBLIC cxx_std_20)
endif()
