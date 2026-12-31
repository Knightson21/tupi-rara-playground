cmake_minimum_required(VERSION 3.16)
project(TupiRaraPlayground VERSION 2.32.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile commands for IDE support
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Fetch Raylib 5.5 automatically via CMake FetchContent
include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(raylib)

# Source files
set(SOURCES
    src/main.cpp
    src/core/AudioManager.cpp
    src/core/Customization.cpp
    src/core/InputManager.cpp
    src/core/SaveManager.cpp
    src/core/SceneManager.cpp
    src/core/SettingsManager.cpp
    src/core/PlayerBot.cpp
    src/core/ParticleSystem.cpp
    src/core/WorldEnvironment.cpp
    src/graphics/CharacterRenderer.cpp
    src/graphics/CowRenderer.cpp
    src/graphics/HomeInteriorRenderer.cpp
    src/graphics/PlaygroundMapRenderer.cpp
    src/graphics/UIHelper.cpp
    src/graphics/ZombieEnvArt.cpp
    src/graphics/ZombiePlantArt.cpp
    src/graphics/ZombieEnemyArt.cpp
    src/graphics/ZombieUiArt.cpp
    src/games/adusapi/AduSapiLogic.cpp
    src/games/mostwanted/MostWantedLogic.cpp
    src/games/labirin/LabirinLogic.cpp
    src/games/duel/DuelLogic.cpp
    src/games/duel/DuelPBR.cpp
    src/games/duel/DuelAnimation.cpp
    src/games/duel/DuelArena.cpp
    src/games/duel/DuelSDFSculpt.cpp
    src/games/duel/DuelGearMesh.cpp
    src/games/bola/BolaLogic.cpp
    src/games/rumah/HomeDecorLogic.cpp
    src/games/zombie/ZombieLogic.cpp
    src/games/sport/SportLogic.cpp
    src/games/adventure/AdventureLogic.cpp
    src/scenes/MainMenuScene.cpp
    src/scenes/HubScene.cpp
    src/scenes/AduSapiScene.cpp
    src/scenes/MostWantedScene.cpp
    src/scenes/LabirinScene.cpp
    src/scenes/DuelScene.cpp
    src/scenes/BolaScene.cpp
    src/scenes/RumahScene.cpp
    src/scenes/ZombieScene.cpp
    src/scenes/SportScene.cpp
    src/scenes/AdventureScene.cpp
    src/scenes/AdventureRender3D.cpp
)

add_executable(${PROJECT_NAME} ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${raylib_SOURCE_DIR}/src/external/glfw/include
)

target_link_libraries(${PROJECT_NAME} PRIVATE raylib)

# Platform-specific settings for native Windows (.exe) and Linux builds
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE winmm gdi32 opengl32)
    if(MINGW)
        # Static link C/C++ runtime so the resulting .exe is standalone on Windows
        target_link_options(${PROJECT_NAME} PRIVATE -static -static-libgcc -static-libstdc++)
        if(CMAKE_BUILD_TYPE STREQUAL "Release")
            target_link_options(${PROJECT_NAME} PRIVATE -mwindows)
        endif()
    elseif(MSVC)
        target_compile_options(${PROJECT_NAME} PRIVATE /W4 /utf-8)
        target_link_options(${PROJECT_NAME} PRIVATE
            $<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup>
        )
    endif()
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Output binary name
set_target_properties(${PROJECT_NAME} PROPERTIES
    OUTPUT_NAME "TupiRaraPlayground"
)

# Unit tests for core mini-game logic (built on host targets)
if(NOT CMAKE_CROSSCOMPILING)
    enable_testing()

    add_executable(test_adu_sapi
        tests/test_adu_sapi.cpp
        src/games/adusapi/AduSapiLogic.cpp
    )
    target_include_directories(test_adu_sapi PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_adu_sapi PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME AduSapiPhysicsTests COMMAND test_adu_sapi)

    add_executable(test_mostwanted
        tests/test_mostwanted.cpp
        src/games/mostwanted/MostWantedLogic.cpp
    )
    target_include_directories(test_mostwanted PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_mostwanted PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME MostWantedSurvivorTests COMMAND test_mostwanted)

    add_executable(test_labirin
        tests/test_labirin.cpp
        src/games/labirin/LabirinLogic.cpp
    )
    target_include_directories(test_labirin PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_labirin PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME LabirinPuzzleTests COMMAND test_labirin)

    add_executable(test_duel
        tests/test_duel.cpp
        src/games/duel/DuelLogic.cpp
    )
    target_include_directories(test_duel PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_duel PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME DuelFightingTests COMMAND test_duel)

    add_executable(test_duel_anim
        tests/test_duel_anim.cpp
        src/games/duel/DuelLogic.cpp
        src/games/duel/DuelAnimation.cpp
    )
    target_include_directories(test_duel_anim PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_duel_anim PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME DuelAnimationTests COMMAND test_duel_anim)

    add_executable(test_bola
        tests/test_bola.cpp
        src/games/bola/BolaLogic.cpp
    )
    target_include_directories(test_bola PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_bola PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME BolaSoccerTests COMMAND test_bola)

    add_executable(test_zombie
        tests/test_zombie.cpp
        src/games/zombie/ZombieLogic.cpp
    )
    target_include_directories(test_zombie PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_zombie PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ZombieCoopTests COMMAND test_zombie)

    add_executable(test_save
        tests/test_save.cpp
        src/core/SaveManager.cpp
        src/core/Customization.cpp
        src/games/rumah/HomeDecorLogic.cpp
    )
    target_include_directories(test_save PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_save PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME SaveManagerTests COMMAND test_save)

    add_executable(test_input_ps
        tests/test_input_ps.cpp
        src/core/InputManager.cpp
    )
    target_include_directories(test_input_ps PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src/external/glfw/include
    )
    target_link_libraries(test_input_ps PRIVATE raylib)
    if(NOT WIN32)
        target_compile_options(test_input_ps PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME PlayStationInputTests COMMAND test_input_ps)

    add_executable(test_sport
        tests/test_sport.cpp
        src/games/sport/SportLogic.cpp
    )
    target_include_directories(test_sport PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_sport PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME SportWiiGamesTests COMMAND test_sport)

    add_executable(test_adventure
        tests/test_adventure.cpp
        src/games/adventure/AdventureLogic.cpp
    )
    target_include_directories(test_adventure PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_adventure PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME LegoAdventureTests COMMAND test_adventure)

    add_executable(test_player_bot
        tests/test_player_bot.cpp
        src/core/PlayerBot.cpp
        src/core/SettingsManager.cpp
        src/games/adusapi/AduSapiLogic.cpp
    )
    target_include_directories(test_player_bot PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_player_bot PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME PlayerBotTests COMMAND test_player_bot)

    add_executable(test_world_env
        tests/test_world_env.cpp
        src/core/WorldEnvironment.cpp
    )
    target_include_directories(test_world_env PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_world_env PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME WorldEnvironmentTests COMMAND test_world_env)

    add_executable(test_home_decor
        tests/test_home_decor.cpp
        src/games/rumah/HomeDecorLogic.cpp
        src/core/SaveManager.cpp
        src/core/Customization.cpp
    )
    target_include_directories(test_home_decor PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${raylib_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_compile_options(test_home_decor PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME HomeDecorTests COMMAND test_home_decor)
endif()
