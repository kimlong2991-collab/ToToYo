add_executable(core_tests core_tests.cpp)
target_link_libraries(core_tests PRIVATE totoyo_core)
target_compile_options(core_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME core_tests COMMAND core_tests)

# Runs the real OpenGL ES drawing code without a screen, using Mesa's software renderer.
find_path(EGL_INCLUDE_DIR EGL/egl.h REQUIRED)
find_path(GLES3_INCLUDE_DIR GLES3/gl3.h REQUIRED)
find_library(EGL_LIBRARY NAMES EGL libEGL.so.1 REQUIRED)
find_library(GLES_LIBRARY NAMES GLESv2 libGLESv2.so.2 REQUIRED)

target_include_directories(totoyo_render PUBLIC ${GLES3_INCLUDE_DIR} ${EGL_INCLUDE_DIR})
target_link_libraries(totoyo_render PUBLIC ${GLES_LIBRARY})

add_executable(render_tests render_tests.cpp)
target_link_libraries(render_tests PRIVATE totoyo_render ${EGL_LIBRARY})
target_compile_options(render_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME render_tests COMMAND render_tests ${CMAKE_BINARY_DIR}/triangle.ppm)
set_tests_properties(render_tests PROPERTIES
    ENVIRONMENT "EGL_PLATFORM=surfaceless;LIBGL_ALWAYS_SOFTWARE=1")
