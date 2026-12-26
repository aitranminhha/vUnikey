add_executable(vUnikey WIN32
    src/app_config.cpp
    src/clipboard_converter.cpp
    src/macro_dialog.cpp
    src/smart_switch_dialog.cpp
    src/ai_dialog.cpp
    src/updater.cpp
    src/tray_icon.cpp
    src/settings_dialog.cpp
    src/main.cpp
    vUnikey.rc
)

option(VUNIKEY_ENABLE_UIACCESS "Embed uiAccess=true manifest for signed installed build" OFF)

target_compile_definitions(vUnikey PRIVATE UNICODE _UNICODE)
if(VUNIKEY_ENABLE_UIACCESS)
    target_compile_definitions(vUnikey PRIVATE VUNIKEY_UIACCESS_MANIFEST=1)
endif()

target_link_libraries(vUnikey
    PRIVATE
        vUnikeyHook
        vUnikeyAI
        vUnikeyCore
        user32
        gdi32
        shell32
        advapi32
        comctl32
        comdlg32
        ole32
        winhttp
)

if(MINGW)
    target_link_options(vUnikey PRIVATE -static -static-libgcc -static-libstdc++ -municode -mwindows)
elseif(MSVC)
    # Tắt tự động nhúng manifest của MSVC vì đã nhúng thủ công trong vUnikey.rc
    target_link_options(vUnikey PRIVATE /MANIFEST:NO)
endif()

target_compile_features(vUnikey PRIVATE cxx_std_20)
