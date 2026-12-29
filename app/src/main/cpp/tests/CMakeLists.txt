# Mesa's software renderer runs the real OpenGL ES drawing code without a screen.
find_path(EGL_INCLUDE_DIR EGL/egl.h REQUIRED)
find_path(GLES3_INCLUDE_DIR GLES3/gl3.h REQUIRED)
find_library(EGL_LIBRARY NAMES EGL libEGL.so.1 REQUIRED)
find_library(GLES_LIBRARY NAMES GLESv2 libGLESv2.so.2 REQUIRED)
target_include_directories(totoyo_game PUBLIC ${GLES3_INCLUDE_DIR} ${EGL_INCLUDE_DIR})
find_package(Threads REQUIRED)
target_link_libraries(totoyo_game PUBLIC ${GLES_LIBRARY} Threads::Threads)

add_executable(core_tests core_tests.cpp)
target_link_libraries(core_tests PRIVATE totoyo_game)
target_compile_options(core_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME core_tests COMMAND core_tests ${CMAKE_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../content)

add_executable(world_tests world_tests.cpp)
target_link_libraries(world_tests PRIVATE totoyo_game)
target_compile_options(world_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME world_tests COMMAND world_tests ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../content/maps ${CMAKE_CURRENT_SOURCE_DIR}/../../assets/maps/forest.txt)

add_executable(battle_tests battle_tests.cpp)
target_link_libraries(battle_tests PRIVATE totoyo_game)
target_compile_options(battle_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME battle_tests COMMAND battle_tests ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../content)

# Plays through the menus with taps and saves a picture of every screen.
add_executable(play_tests play_tests.cpp)
target_link_libraries(play_tests PRIVATE totoyo_game ${EGL_LIBRARY})
target_compile_options(play_tests PRIVATE -Wall -Wextra -Werror)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/screens)
add_test(NAME play_tests COMMAND play_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../../assets ${CMAKE_BINARY_DIR}/screens)
set_tests_properties(play_tests PROPERTIES
    ENVIRONMENT "EGL_PLATFORM=surfaceless;LIBGL_ALWAYS_SOFTWARE=1")

add_test(NAME first_start_test COMMAND play_tests ${CMAKE_CURRENT_SOURCE_DIR}/../../assets ${CMAKE_BINARY_DIR}/screens first)
set_tests_properties(first_start_test PROPERTIES
    ENVIRONMENT "EGL_PLATFORM=surfaceless;LIBGL_ALWAYS_SOFTWARE=1")

# The server must know the same things and prices as the app.
add_executable(catalog_export catalog_export.cpp)
target_link_libraries(catalog_export PRIVATE totoyo_game)
add_test(NAME catalog_test COMMAND catalog_export ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../server/src/catalog.json)
