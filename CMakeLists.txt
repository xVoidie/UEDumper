cmake_minimum_required(VERSION 3.28)

project(UEDumper VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(UEDUMPER_FETCH_SDL3 "Download and build SDL3 even if an installed copy is found (Linux)" OFF)
set(UEDUMPER_SDL3_VERSION "3.4.20" CACHE STRING "SDL3 release used when SDL3 is downloaded")

if (NOT WIN32 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "UEDumper builds for Windows and Linux only")
endif ()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_program(UEDUMPER_MOLD mold)

    if (UEDUMPER_MOLD)
        add_link_options(-fuse-ld=mold)
    endif ()
endif ()

find_package(Threads REQUIRED)

add_subdirectory(ThirdParty)

file(GLOB_RECURSE UEDUMPER_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_SOURCE_DIR}/Source/*.hpp"
)

set(UEDUMPER_WINDOWS_SOURCES
    "${CMAKE_SOURCE_DIR}/Source/Memory/Driver/DriverWindows.cpp"
    "${CMAKE_SOURCE_DIR}/Source/UI/Platform/WindowWin32.cpp"
)

set(UEDUMPER_LINUX_SOURCES
    "${CMAKE_SOURCE_DIR}/Source/Memory/Driver/DriverLinux.cpp"
    "${CMAKE_SOURCE_DIR}/Source/UI/Platform/WindowSdl3.cpp"
)

if (WIN32)
    list(REMOVE_ITEM UEDUMPER_SOURCES ${UEDUMPER_LINUX_SOURCES})
else ()
    list(REMOVE_ITEM UEDUMPER_SOURCES ${UEDUMPER_WINDOWS_SOURCES})
endif ()

add_executable(UEDumper ${UEDUMPER_SOURCES})

source_group(TREE "${CMAKE_SOURCE_DIR}/Source" PREFIX "Source" FILES ${UEDUMPER_SOURCES})

target_include_directories(UEDumper PRIVATE "${CMAKE_SOURCE_DIR}/Source")

target_link_libraries(UEDumper PRIVATE
    uedumper_imgui
    uedumper_json
    uedumper_stb
    uedumper_aes
    Threads::Threads
)

if (WIN32)
    target_compile_definitions(UEDumper PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    target_sources(UEDumper PRIVATE "${CMAKE_SOURCE_DIR}/Resources/Windows/UEDumper.rc")
    target_link_libraries(UEDumper PRIVATE comdlg32 shell32 ole32)
endif ()

if (MSVC)
    target_compile_options(UEDumper PRIVATE /utf-8 /permissive- /Zc:__cplusplus /MP)
    target_compile_options(uedumper_imgui PRIVATE /utf-8)
endif ()

if (MINGW)
    target_link_options(UEDumper PRIVATE -static)
endif ()

set(UEDUMPER_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Output/${CMAKE_SYSTEM_NAME}/$<CONFIG>")

set_target_properties(UEDumper PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${UEDUMPER_OUTPUT_DIRECTORY}"
    VS_DEBUGGER_WORKING_DIRECTORY "${UEDUMPER_OUTPUT_DIRECTORY}"
)

set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT UEDumper)
