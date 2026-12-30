# Mesa's software renderer runs the real OpenGL ES drawing code without a screen.
find_path(EGL_INCLUDE_DIR EGL/egl.h REQUIRED)
find_path(GLES3_INCLUDE_DIR GLES3/gl3.h REQUIRED)
find_library(EGL_LIBRARY NAMES EGL libEGL.so.1 REQUIRED)
find_library(GLES_LIBRARY NAMES GLESv2 libGLESv2.so.2 REQUIRED)
target_include_directories(totoyo_game PUBLIC ${GLES3_INCLUDE_DIR} ${EGL_INCLUDE_DIR})
find_package(Threads REQUIRED)
target_link_libraries(totoyo_game PUBLIC ${GLES_LIBRARY} Threads::Threads)

# The game data is not in the repo: it lives on the game server and comes with ToToYo-server.zip. With the
# folder "content" beside "app" the tests check it too and play the whole game. Without it they check the code.
set(TOTOYO_CONTENT ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../content)
if(EXISTS ${TOTOYO_CONTENT}/textures.bin)
    set(TOTOYO_HAS_CONTENT ON)
    set(CONTENT_ARGUMENT ${TOTOYO_CONTENT})
    set(MAPS_ARGUMENT ${TOTOYO_CONTENT}/maps)
else()
    set(TOTOYO_HAS_CONTENT OFF)
    set(CONTENT_ARGUMENT "")
    set(MAPS_ARGUMENT "-")
    message(STATUS "No folder content: the tests that need the game data are left out")
endif()

add_executable(core_tests core_tests.cpp)
target_link_libraries(core_tests PRIVATE totoyo_game)
target_compile_options(core_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME core_tests COMMAND core_tests ${CMAKE_BINARY_DIR} ${CONTENT_ARGUMENT})

add_executable(world_tests world_tests.cpp)
target_link_libraries(world_tests PRIVATE totoyo_game)
target_compile_options(world_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME world_tests COMMAND world_tests ${MAPS_ARGUMENT} ${CMAKE_CURRENT_SOURCE_DIR}/../../assets/maps/forest.txt)

add_executable(battle_tests battle_tests.cpp)
target_link_libraries(battle_tests PRIVATE totoyo_game)
target_compile_options(battle_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME battle_tests COMMAND battle_tests ${CONTENT_ARGUMENT})

# Plays through the menus with taps and saves a picture of every screen.
add_executable(play_tests play_tests.cpp)
target_link_libraries(play_tests PRIVATE totoyo_game ${EGL_LIBRARY})
target_compile_options(play_tests PRIVATE -Wall -Wextra -Werror)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/screens)
if(TOTOYO_HAS_CONTENT)
add_test(NAME play_tests COMMAND play_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../../assets ${CMAKE_BINARY_DIR}/screens)
set_tests_properties(play_tests PROPERTIES
    ENVIRONMENT "EGL_PLATFORM=surfaceless;LIBGL_ALWAYS_SOFTWARE=1")

add_test(NAME first_start_test COMMAND play_tests ${CMAKE_CURRENT_SOURCE_DIR}/../../assets ${CMAKE_BINARY_DIR}/screens first)
set_tests_properties(first_start_test PROPERTIES
    ENVIRONMENT "EGL_PLATFORM=surfaceless;LIBGL_ALWAYS_SOFTWARE=1")
endif()

# Writes the 3D models for the admin page of the server, see scripts/pack_show.py.
if(TOTOYO_HAS_CONTENT)
add_executable(show_export show_export.cpp)
target_link_libraries(show_export PRIVATE totoyo_game ${EGL_LIBRARY} ${CMAKE_DL_LIBS})
target_compile_options(show_export PRIVATE -Wall -Wextra -Werror)
endif()

# The server must know the same things and prices as the app.
add_executable(catalog_export catalog_export.cpp)
target_link_libraries(catalog_export PRIVATE totoyo_game)
add_test(NAME catalog_test COMMAND catalog_export ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../server/src/catalog.json)
