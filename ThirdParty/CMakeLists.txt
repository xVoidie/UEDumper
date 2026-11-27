add_library(uedumper_json INTERFACE)
target_include_directories(uedumper_json SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(uedumper_stb INTERFACE)
target_include_directories(uedumper_stb SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(uedumper_aes STATIC AES/AES.cpp)
target_include_directories(uedumper_aes SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(uedumper_imgui STATIC
    imgui/imgui.cpp
    imgui/imgui_draw.cpp
    imgui/imgui_tables.cpp
    imgui/imgui_widgets.cpp
)

target_include_directories(uedumper_imgui SYSTEM PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends"
)

target_compile_definitions(uedumper_imgui PUBLIC IMGUI_DEFINE_MATH_OPERATORS)

if (WIN32)
    target_sources(uedumper_imgui PRIVATE
        imgui/backends/imgui_impl_win32.cpp
        imgui/backends/imgui_impl_dx11.cpp
    )

    target_link_libraries(uedumper_imgui PUBLIC d3d11 d3dcompiler dxgi dwmapi)
else ()
    if (NOT UEDUMPER_FETCH_SDL3)
        find_package(SDL3 CONFIG QUIET)
    endif ()

    if (NOT SDL3_FOUND)
        include(FetchContent)

        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
        set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
        set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

        FetchContent_Declare(SDL3
            URL "https://github.com/libsdl-org/SDL/releases/download/release-${UEDUMPER_SDL3_VERSION}/SDL3-${UEDUMPER_SDL3_VERSION}.tar.gz"
        )

        FetchContent_MakeAvailable(SDL3)
    endif ()

    target_sources(uedumper_imgui PRIVATE
        imgui/backends/imgui_impl_sdl3.cpp
        imgui/backends/imgui_impl_opengl3.cpp
    )

    find_package(OpenGL REQUIRED)
    target_link_libraries(uedumper_imgui PUBLIC SDL3::SDL3 OpenGL::GL ${CMAKE_DL_LIBS})
endif ()
