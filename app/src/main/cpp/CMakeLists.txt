cmake_minimum_required(VERSION 3.22.1)
project(totoyo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Shared by the phone build and the desktop tests.
add_library(totoyo_game STATIC
    platform/content_store.cpp
    audio/mixer.cpp
    audio/voice.cpp
    character/character_clothing.cpp
    character/character_face.cpp
    character/character_hair.cpp
    character/character_model.cpp
    character/character_renderer.cpp
    character/gltf.cpp
    character/gltf_character.cpp
    character/skeleton.cpp
    core/frame_clock.cpp
    core/json.cpp
    core/mat4.cpp
    game/backpack_screen.cpp
    game/match_scope.cpp
    game/sense_screen.cpp
    game/account.cpp
    game/airdrops.cpp
    game/armory.cpp
    game/backdrop.cpp
    game/battle.cpp
    game/bots.cpp
    game/control_editor.cpp
    game/content.cpp
    game/game.cpp
    game/inventory.cpp
    game/lobby_screen.cpp
    game/lucky.cpp
    game/lucky_screen.cpp
    game/ad_screen.cpp
    game/hold_screen.cpp
    game/lucky_boxes.cpp
    game/wheel_screen.cpp
    game/match.cpp
    game/match_net.cpp
    game/match_watch.cpp
    game/match_help.cpp
    game/matchmaking.cpp
    game/net_play.cpp
    game/talk.cpp
    game/map_target.cpp
    game/match_follow.cpp
    game/talk_screen.cpp
    game/update_screen.cpp
    game/online.cpp
    game/online_screens.cpp
    game/play_online.cpp
    game/rank.cpp
    game/rank_screen.cpp
    game/save_data.cpp
    game/screens.cpp
    game/shop_screen.cpp
    game/skins_screen.cpp
    render/effects.cpp
    render/live_effects.cpp
    render/font.cpp
    render/mesh.cpp
    render/occlusion.cpp
    render/pictures.cpp
    render/scene_renderer.cpp
    render/scene_target.cpp
    render/shader_program.cpp
    render/textures.cpp
    render/ui_renderer.cpp
    scenes/gear.cpp
    scenes/guns.cpp
    scenes/hero.cpp
    scenes/hero_motion.cpp
    scenes/dances.cpp
    scenes/khmer.cpp
    scenes/lobby_scene.cpp
    scenes/props.cpp
    scenes/thumbnails.cpp
    scenes/vehicles.cpp
    scenes/doors.cpp
    scenes/magic.cpp
    ui/control_layout.cpp
    ui/match_controls.cpp
    ui/ui.cpp
    world/navigation.cpp
    world/player.cpp
    world/safe_zone.cpp
    world/vehicle.cpp
    world/map_plan.cpp
    world/world_map.cpp
    world/world_view.cpp)
target_include_directories(totoyo_game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(totoyo_game PRIVATE -Wall -Wextra)
# Gradle passes the app's version name, so it is written in one place only.
set(TOTOYO_VERSION "test" CACHE STRING "Version shown on the title screen")
target_compile_definitions(totoyo_game PRIVATE TOTOYO_VERSION="${TOTOYO_VERSION}")

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    # The iPhone app. scripts/build_ipa.sh puts the program, the files of the app and the icons together.
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 17)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
    # iPhones still have OpenGL ES 3.0, Apple only says that it will not get anything new.
    target_compile_definitions(totoyo_game PUBLIC GLES_SILENCE_DEPRECATION)
    target_include_directories(totoyo_game BEFORE PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/platform/ios/include)

    add_executable(totoyo
        platform/ios/ios_host.mm
        platform/ios/ios_main.mm
        platform/ios/ios_net.mm
        platform/ios/ios_sound.mm)
    set_target_properties(totoyo PROPERTIES MACOSX_BUNDLE OFF OUTPUT_NAME ToToYo)
    target_compile_definitions(totoyo PRIVATE TOTOYO_VERSION="${TOTOYO_VERSION}")
    target_compile_options(totoyo PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations -fobjc-arc)
    target_link_libraries(totoyo PRIVATE
        totoyo_game
        "-framework AudioToolbox"
        "-framework AVFoundation"
        "-framework CoreGraphics"
        "-framework Foundation"
        "-framework Network"
        "-framework OpenGLES"
        "-framework QuartzCore"
        "-framework UIKit")
elseif(ANDROID)
    set_target_properties(totoyo_game PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(totoyo_game PUBLIC GLESv3 log)

    find_package(game-activity REQUIRED CONFIG)

    add_library(totoyo SHARED
        platform/android_host.cpp
        platform/android_main.cpp
        platform/audio_input.cpp
        platform/audio_output.cpp
        platform/egl_window.cpp
        platform/guard.cpp)
    target_compile_options(totoyo PRIVATE -Wall -Wextra)
    target_link_libraries(totoyo PRIVATE
        totoyo_game
        game-activity::game-activity_static
        EGL
        aaudio
        dl
        android)
    # Java calls these two by name only. Without -u the linker would drop them.
    target_link_options(totoyo PRIVATE
        "-Wl,-u,Java_com_google_androidgamesdk_GameActivity_initializeNativeCode"
        "-Wl,-u,GameActivity_onCreate")
else()
    enable_testing()
    add_subdirectory(tests)
    # The game in a window on a Linux PC: cmake -DTOTOYO_PC=ON
    option(TOTOYO_PC "Build the PC version" OFF)
    if(TOTOYO_PC)
        find_package(X11 REQUIRED)
        find_package(Threads REQUIRED)
        add_executable(totoyo_pc platform/pc/pc_main.cpp)
        target_compile_options(totoyo_pc PRIVATE -Wall -Wextra)
        target_link_libraries(totoyo_pc PRIVATE totoyo_game ${EGL_LIBRARY} X11::X11 Threads::Threads)
    endif()
endif()
