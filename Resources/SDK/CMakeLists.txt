cmake_minimum_required(VERSION 3.28)
project(SDK VERSION 2.0.0 LANGUAGES CXX)

if (NOT WIN32)
    message(FATAL_ERROR "The SDK is loaded into the game process and only builds for Windows. Use the windows-mingw presets to cross-compile from Linux.")
endif ()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(SDK_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Output/Windows/$<IF:$<CONFIG:Debug>,Debug,Release>")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${SDK_OUTPUT_DIRECTORY}")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${SDK_OUTPUT_DIRECTORY}")
endif ()

file(GLOB SDK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/SDK/*.cpp")

add_library(sdk STATIC ${SDK_SOURCES})

target_include_directories(sdk PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_precompile_headers(sdk PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/SDK.h")

if (MSVC)
    target_compile_options(sdk PRIVATE /bigobj /W0)
else ()
    target_compile_options(sdk PRIVATE -w -Wa,-mbig-obj)
endif ()

add_library(SDKExample SHARED Example/Main.cpp)

target_link_libraries(SDKExample PRIVATE sdk)

set_target_properties(SDKExample PROPERTIES PREFIX "")

if (NOT MSVC)
    target_link_options(SDKExample PRIVATE -static)
endif ()
