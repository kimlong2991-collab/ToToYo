cmake_minimum_required(VERSION 3.22.1)
project(totoyo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Shared by the phone build and the desktop tests.
add_library(totoyo_core STATIC core/frame_clock.cpp core/mat4.cpp)
target_include_directories(totoyo_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(totoyo_core PRIVATE -Wall -Wextra)

add_library(totoyo_render STATIC render/shader_program.cpp render/triangle_renderer.cpp)
target_link_libraries(totoyo_render PUBLIC totoyo_core)
target_compile_options(totoyo_render PRIVATE -Wall -Wextra)

if(ANDROID)
    set_target_properties(totoyo_core totoyo_render PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(totoyo_render PUBLIC GLESv3 log)

    find_package(game-activity REQUIRED CONFIG)

    add_library(totoyo SHARED platform/egl_window.cpp platform/android_main.cpp)
    target_compile_options(totoyo PRIVATE -Wall -Wextra)
    target_link_libraries(totoyo PRIVATE
        totoyo_render
        game-activity::game-activity_static
        EGL
        android)
    # Java calls these two by name only. Without -u the linker would drop them.
    target_link_options(totoyo PRIVATE
        "-Wl,-u,Java_com_google_androidgamesdk_GameActivity_initializeNativeCode"
        "-Wl,-u,GameActivity_onCreate")
else()
    enable_testing()
    add_subdirectory(tests)
endif()
