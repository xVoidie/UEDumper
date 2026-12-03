include(FetchContent)

add_library(uedumper_json INTERFACE)
target_include_directories(uedumper_json SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(uedumper_stb INTERFACE)
target_include_directories(uedumper_stb SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(uedumper_aes STATIC AES/AES.cpp)
target_include_directories(uedumper_aes SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

if (NOT WIN32 AND NOT UEDUMPER_FETCH_DEPENDENCIES)
    find_package(SDL3 CONFIG QUIET)
    find_package(Freetype QUIET)
endif ()

if (NOT SDL3_FOUND)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(SDL3
        URL "https://github.com/libsdl-org/SDL/releases/download/release-${UEDUMPER_SDL3_VERSION}/SDL3-${UEDUMPER_SDL3_VERSION}.tar.gz"
    )

    FetchContent_MakeAvailable(SDL3)
endif ()

if (NOT FREETYPE_FOUND)
    set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
    set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)

    FetchContent_Declare(freetype
        URL "https://github.com/freetype/freetype/archive/refs/tags/VER-${UEDUMPER_FREETYPE_VERSION}.tar.gz"
    )

    FetchContent_MakeAvailable(freetype)

    add_library(Freetype::Freetype ALIAS freetype)
endif ()

file(GLOB_RECURSE UEDUMPER_RMLUI_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/RmlUi/Source/Core/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RmlUi/Source/Debugger/*.cpp"
)

add_library(uedumper_rmlui STATIC
    ${UEDUMPER_RMLUI_SOURCES}
    RmlUi/Backends/RmlUi_Platform_SDL.cpp
    RmlUi/Backends/RmlUi_Renderer_GL3.cpp
)

target_include_directories(uedumper_rmlui SYSTEM PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/RmlUi/Include"
    "${CMAKE_CURRENT_SOURCE_DIR}/RmlUi/Backends"
)

target_compile_features(uedumper_rmlui PUBLIC cxx_std_17)
target_compile_definitions(uedumper_rmlui PUBLIC RMLUI_STATIC_LIB RMLUI_SDL_VERSION_MAJOR=3)
target_compile_definitions(uedumper_rmlui PRIVATE RMLUI_FONT_ENGINE_FREETYPE "RMLUI_VERSION=\"6.3\"")
target_link_libraries(uedumper_rmlui PUBLIC SDL3::SDL3 PRIVATE Freetype::Freetype ${CMAKE_DL_LIBS})

if (MSVC)
    target_compile_options(uedumper_rmlui PRIVATE /utf-8 /MP)
endif ()
