add_library(vUnikeyCore STATIC
    src/utf.cpp
    src/converter.cpp
    src/spellcheck.cpp
    src/syllable.cpp
    src/macro.cpp
    src/engine.cpp
)

target_include_directories(vUnikeyCore
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_features(vUnikeyCore PUBLIC cxx_std_20)
