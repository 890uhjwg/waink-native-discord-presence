cmake_minimum_required(VERSION 3.24)
project(waink_native_discord_presence VERSION 0.3.2 LANGUAGES CXX)

# One DLL with nothing beside it: the C runtime is linked in.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_options(/W4 /permissive- /utf-8 /EHsc)

# Reproducible: the same source and compiler give the same bytes, whoever builds it and wherever.
# /Brepro puts a hash of the contents where the build time would go; /emittoolversioninfo:no leaves
# out the "Rich" record of the tools; Release has no /DEBUG, so no debug-file path either. Nothing of
# the machine, the folder or the person that built it ends up in the DLL.
add_compile_options(/Brepro)
add_link_options(/Brepro /emittoolversioninfo:no)
set(CMAKE_STATIC_LINKER_FLAGS "${CMAKE_STATIC_LINKER_FLAGS} /Brepro")
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS
    NRP_VERSION="${PROJECT_VERSION}")

# What needs no game: tested on its own.
add_library(nrp_core STATIC
    src/config.cpp src/discord_ipc.cpp src/hook.cpp src/log.cpp src/missions.cpp
    src/pe_scan.cpp src/ini_edit.cpp src/places.cpp src/presence.cpp src/runners.cpp src/catalogue.cpp src/shorten.cpp src/vehicles.cpp src/weather_table.cpp)
target_include_directories(nrp_core PUBLIC src)

add_library(waink-native-discord-presence SHARED
    src/main.cpp src/engine.cpp src/game.cpp src/menu.cpp src/natives.cpp src/system.cpp src/tick.cpp src/weather.cpp)
target_link_libraries(waink-native-discord-presence PRIVATE nrp_core psapi version user32 gdi32)
set_target_properties(waink-native-discord-presence PROPERTIES PREFIX "" OUTPUT_NAME "waink-native-discord-presence")
# The sample settings beside the DLL, ready to copy together.
add_custom_command(TARGET waink-native-discord-presence POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/config/waink-native-discord-presence.ini
        $<TARGET_FILE_DIR:waink-native-discord-presence>/waink-native-discord-presence.ini)

enable_testing()

add_executable(unit_tests tests/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE nrp_core)
target_compile_definitions(unit_tests PRIVATE NRP_SAMPLE_INI=L"${CMAKE_CURRENT_SOURCE_DIR}/config/waink-native-discord-presence.ini")
add_test(NAME unit COMMAND unit_tests)

# The scanner, the lock finder, the detour's decoder and the engine table, on the title's exe read
# from disk: cmake -DNRP_GAME_EXE=<game folder>/game_scarlett_master.exe
add_executable(offline_scan tests/offline_scan.cpp)
target_link_libraries(offline_scan PRIVATE nrp_core)
set(NRP_GAME_EXE "" CACHE FILEPATH "The title's exe, for the offline test")
if(NRP_GAME_EXE)
    add_test(NAME offline COMMAND offline_scan "${NRP_GAME_EXE}")
endif()

# Sets a sample presence through the real Discord client for a few seconds, then clears it.
add_executable(presence_demo tools/presence_demo.cpp)
target_link_libraries(presence_demo PRIVATE nrp_core)

# Read-only look at a running game: the title's image, its natives, the pause flag and the player.
add_executable(inspect_game tools/inspect_game.cpp)
target_link_libraries(inspect_game PRIVATE nrp_core psapi)

# The in-game menu's panel drawn into an image, to see its layout without the game.
add_executable(menu_preview tools/menu_preview.cpp)
target_link_libraries(menu_preview PRIVATE nrp_core user32 gdi32)
