cmake_minimum_required(VERSION 3.16)
project(ImageComposer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(ImageComposer WIN32
    src/main.cpp
    src/export_dialog.cpp
    src/image_core.cpp
    src/util.cpp
)

target_include_directories(ImageComposer PRIVATE src third_party)
target_compile_definitions(ImageComposer PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(ImageComposer PRIVATE comctl32 comdlg32 shlwapi ole32 windowscodecs uuid gdi32 user32)

if(MSVC)
    target_compile_options(ImageComposer PRIVATE /utf-8)
    target_link_options(ImageComposer PRIVATE
        "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'"
    )
endif()

set_target_properties(ImageComposer PROPERTIES
    OUTPUT_NAME "图片合成工具"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
