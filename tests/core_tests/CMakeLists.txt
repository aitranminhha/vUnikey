add_executable(vunikey_core_tests
    test_main.cpp
)

target_link_libraries(vunikey_core_tests PRIVATE vUnikeyCore vUnikeyAIProtocol)
target_compile_features(vunikey_core_tests PRIVATE cxx_std_20)

add_test(NAME vUnikeyCoreTests COMMAND vunikey_core_tests)
