# sf3tsoereborn - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(sf3tsoereborn LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(generated/rexglue.cmake)

# Project version: the nearest reachable `vX.Y.Z` git tag, not an exact
# match -- a dev build sitting on commits after v1.2.2 already contains
# everything v1.2.2 did, so it should still satisfy a mod's
# `game_version >= 1.2.0` (see sf3tsoereborn_app.h's OnPreSetup and
# docs/making-mods.md). Falls back to "0.0.0" if git or a reachable tag is
# unavailable (e.g. a shallow/--depth=1 checkout with no tags fetched); the
# SDK already treats an unparsable/absent game_version as "can't verify,
# don't block" for any mod that declares the constraint.
find_package(Git QUIET)
set(SF3TSOEREBORN_VERSION "0.0.0")
if(GIT_EXECUTABLE)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0 --match "v[0-9]*.[0-9]*.[0-9]*"
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE SF3TSOEREBORN_GIT_TAG
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE SF3TSOEREBORN_GIT_TAG_RC)
    if(SF3TSOEREBORN_GIT_TAG_RC EQUAL 0 AND SF3TSOEREBORN_GIT_TAG MATCHES "^v([0-9]+\\.[0-9]+\\.[0-9]+)$")
        set(SF3TSOEREBORN_VERSION "${CMAKE_MATCH_1}")
    endif()
endif()
configure_file(
    ${CMAKE_SOURCE_DIR}/src/version.generated.h.in
    ${CMAKE_SOURCE_DIR}/src/version.generated.h
    @ONLY
)

# Embedded window icon: extracted directly from assets/default.xex (already a
# required codegen input) so no extra asset needs to be checked in or fetched.
# src/icon.generated.h is a gitignored build artifact regenerated whenever the
# XEX or the generator script changes.
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(SF3TSOEREBORN_ICON_HEADER ${CMAKE_SOURCE_DIR}/src/icon.generated.h)
set(SF3TSOEREBORN_ICON_ICO ${CMAKE_SOURCE_DIR}/src/icon.generated.ico)
add_custom_command(
    OUTPUT ${SF3TSOEREBORN_ICON_HEADER} ${SF3TSOEREBORN_ICON_ICO}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/gen-icon.py
    DEPENDS
        ${CMAKE_SOURCE_DIR}/scripts/gen-icon.py
        ${CMAKE_SOURCE_DIR}/assets/default.xex
    COMMENT "Generating src/icon.generated.h and src/icon.generated.ico"
    VERBATIM
)

# On Windows, also embed the same icon as the .exe's own resource (Explorer,
# taskbar before the window opens, Alt-Tab), separate from the in-window icon
# applied at runtime via Window::SetIcon (see sf3tsoereborn_app.h). The .rc
# needs an absolute path to the .ico since it's not necessarily emitted next
# to it in an out-of-source build.
# The program's file name, the same on every system (scripts/game_name.py has it too). The target, the project and the
# name given to the toolkit stay sf3tsoereborn: the settings file and the logs are named after that one.
set(SF3TSOEREBORN_FILE_NAME "USF3-Online")

if(WIN32)
    set(SF3TSOEREBORN_ICON_ICO_PATH ${SF3TSOEREBORN_ICON_ICO})
    # What Task Manager, the firewall's question and Properties show comes from the version block in the .rc
    string(REPLACE "." "," SF3TSOEREBORN_VERSION_COMMAS "${SF3TSOEREBORN_VERSION},0")
    set(SF3TSOEREBORN_ICON_RC ${CMAKE_SOURCE_DIR}/src/sf3tsoereborn.generated.rc)
    configure_file(
        ${CMAKE_SOURCE_DIR}/src/sf3tsoereborn.rc.in
        ${SF3TSOEREBORN_ICON_RC}
        @ONLY
    )
    # rc.exe needs icon.generated.ico to exist by the time it compiles this
    # .rc; configure_file only stamped the path into it above, it doesn't
    # establish a build-order dependency on the custom command that (re)writes
    # the .ico itself.
    set_source_files_properties(${SF3TSOEREBORN_ICON_RC} PROPERTIES OBJECT_DEPENDS ${SF3TSOEREBORN_ICON_ICO})
endif()

# Sources
set(SF3TSOEREBORN_SOURCES
    src/main.cpp
    src/settings.cpp
    src/graphics_card.cpp
    src/colours/colour_editor.cpp
    src/colours/colour_editor_draw.cpp
    src/colours/colour_hook.cpp
    src/colours/colour_screen.cpp
    src/colours/colour_set.cpp
    src/colours/fighter_picture.cpp
    src/colours/life_bars.cpp
    src/colours/menu_row.cpp
    src/colours/pack_looks.cpp
    src/colours/pick_look.cpp
    src/colours/pick_look_draw.cpp
    src/colours/pick_look_hook.cpp
    src/colours/projectile_hook.cpp
    src/colours/redrawn.cpp
    src/demo/demo_hook.cpp
    src/demo/scenes.cpp
    src/colours/projectiles.cpp
    src/colours/tints.cpp
    src/lobby/game_font.cpp
    src/lobby/lobby_overlay.cpp
    src/lobby/lobby_rules.cpp
    src/lobby/switch_menu.cpp
    src/lobby/switch_menu_draw.cpp
    src/menu/add_ons_hook.cpp
    src/menu/controls_page_hook.cpp
    src/menu/button_icons.cpp
    src/menu/clean_pictures.cpp
    src/menu/dlc_files.cpp
    src/menu/dlc_install.cpp
    src/menu/hd_files.cpp
    src/menu/hd_pictures.cpp
    src/menu/hd_progress.cpp
    src/menu/menu_pad.cpp
    src/menu/menu_pages.cpp
    src/menu/game_sets.cpp
    src/menu/old_stage_file.cpp
    src/menu/old_stage_moving_file.cpp
    src/menu/old_stage_moving_here.cpp
    src/menu/old_stages.cpp
    src/menu/old_stages_here.cpp
    src/menu/old_stages_list.cpp
    src/menu/old_stages_moving.cpp
    src/menu/old_stages_moving_2i.cpp
    src/menu/old_stages_moving_ng.cpp
    src/menu/old_stages_hook.cpp
    src/menu/stage_choice.cpp
    src/menu/stage_plate.cpp
    src/menu/stage_plate_hook.cpp
    src/menu/music_choice.cpp
    src/menu/music_draw.cpp
    src/menu/music_length.cpp
    src/menu/music_lists.cpp
    src/menu/music_match.cpp
    src/menu/music_rewind.cpp
    src/menu/music_rewind_hook.cpp
    src/menu/music_screen.cpp
    src/menu/music_setups.cpp
    src/menu/pad_players.cpp
    src/menu/plain_song.cpp
    src/menu/xma_pieces.cpp
    src/menu/old_music.cpp
    src/menu/red_moon.cpp
    src/menu/pads.cpp
    src/menu/stats_overlay.cpp
    src/menu/tidy_screens.cpp
    src/menu/title_name.cpp
    src/video/crt_filter.cpp
    src/video/filter_row.cpp
    src/video/large_pictures.cpp
    src/video/large_pictures_pool.cpp
    src/video/window_mode.cpp
    src/moves/button_release.cpp
    src/moves/button_release_hook.cpp
    src/moves/move_editor.cpp
    src/moves/move_editor_draw.cpp
    src/moves/move_list.cpp
    src/moves/move_screen.cpp
    src/moves/new_moves.cpp
    src/moves/new_moves_hook.cpp
    src/moves/plates.cpp
    src/moves/versions.cpp
    src/moves/plates_hook.cpp
    src/rules/match_rules.cpp
    src/rules/rules_hook.cpp
    src/rules/custom_combo.cpp
    src/rules/combo_finish_look.cpp
    src/rules/full_gauge.cpp
    src/rules/gauge_numbers.cpp
    src/xbox_live.cpp
    src/online/join_code.cpp
    src/online/link.cpp
    src/online/link_wire.cpp
    src/online/live_answers.cpp
    src/online/live_intercept.cpp
    src/online/live_log.cpp
    src/online/live_session.cpp
    src/online/live_socket.cpp
    src/online/lobby_ping.cpp
    src/online/meeting.cpp
    src/online/meeting_place.cpp
    src/online/meeting_socket.cpp
    src/online/play_online.cpp
    src/online/play_online_menu.cpp
    src/online/router.cpp
    src/online/session_folder.cpp
    ${SF3TSOEREBORN_ICON_HEADER}
)

if(WIN32)
    add_executable(sf3tsoereborn WIN32 ${SF3TSOEREBORN_SOURCES} ${SF3TSOEREBORN_ICON_RC})
else()
    add_executable(sf3tsoereborn ${SF3TSOEREBORN_SOURCES})
    set_target_properties(sf3tsoereborn PROPERTIES
        BUILD_RPATH "$ORIGIN"
        INSTALL_RPATH "$ORIGIN"
        ENABLE_EXPORTS ON
    )
endif()

set_target_properties(sf3tsoereborn PROPERTIES OUTPUT_NAME "${SF3TSOEREBORN_FILE_NAME}")

rexglue_setup_target(sf3tsoereborn)

# miniupnpc (BSD-3, see third_party/README.md) opens a port on the home router while hosting online. It is C, so the C
# compiler that belongs to our clang++ is used, not whatever else is installed.
if(NOT CMAKE_C_COMPILER AND CMAKE_CXX_COMPILER MATCHES "clang")
    string(REGEX REPLACE "clang\\+\\+([^/\\\\]*)$" "clang\\1" CMAKE_C_COMPILER "${CMAKE_CXX_COMPILER}")
endif()
enable_language(C)
file(GLOB MINIUPNPC_SOURCES ${CMAKE_SOURCE_DIR}/third_party/miniupnpc/src/*.c)
add_library(miniupnpc STATIC ${MINIUPNPC_SOURCES})
target_include_directories(miniupnpc PUBLIC ${CMAKE_SOURCE_DIR}/third_party/miniupnpc/include
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party/miniupnpc ${CMAKE_SOURCE_DIR}/third_party/miniupnpc/src)
target_compile_definitions(miniupnpc PUBLIC MINIUPNP_STATICLIB)
if(WIN32)
    target_compile_definitions(miniupnpc PRIVATE _WIN32_WINNT=0x0601 _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(miniupnpc PUBLIC ws2_32 iphlpapi)
endif()
target_link_libraries(sf3tsoereborn PRIVATE miniupnpc)
if(WIN32)
    target_link_libraries(sf3tsoereborn PRIVATE winhttp)  # src/online/meeting_socket.cpp
endif()

# Title-update builds: the achievements bridge hooks the game's XAM thunks by
# their hardcoded vanilla guest addresses (sub_825D8028 etc.). The title update
# relocates the whole image, so those addresses don't exist in the patched image
# and codegen never emits the matching sub_* bodies. -DSF3TSOEREBORN_TU=ON compiles
# those hooks out (the achievements overlay is simply inert in TU builds); the
# regular build leaves it OFF and keeps the feature. Set by scripts/build.py --tu.
option(SF3TSOEREBORN_TU "Build for a baked-in title update (disables vanilla-address hooks)" OFF)
if(SF3TSOEREBORN_TU)
    target_compile_definitions(sf3tsoereborn PRIVATE SF3TSOEREBORN_TU=1)
endif()
