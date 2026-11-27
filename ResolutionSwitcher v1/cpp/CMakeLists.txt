cmake_minimum_required(VERSION 3.16)
project(ResolutionSwitcher LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(ResolutionSwitcher WIN32
    src/main.cpp
    src/display.cpp
    src/settings.cpp
    res/resource.rc
)

target_include_directories(ResolutionSwitcher PRIVATE src res)
target_compile_definitions(ResolutionSwitcher PRIVATE
    UNICODE _UNICODE NOMINMAX WINVER=0x0A00 _WIN32_WINNT=0x0A00)
target_link_libraries(ResolutionSwitcher PRIVATE user32 gdi32 shell32 comctl32 advapi32)

if(MSVC)
    target_compile_options(ResolutionSwitcher PRIVATE /W4 /utf-8)
    # The manifest is embedded through resource.rc
    target_link_options(ResolutionSwitcher PRIVATE /MANIFEST:NO)
    set_property(TARGET ResolutionSwitcher PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_link_options(ResolutionSwitcher PRIVATE -static -static-libgcc -static-libstdc++)
endif()
