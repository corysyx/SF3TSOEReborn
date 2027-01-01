# Tests that run on their own: no game files, no ReXGlue SDK.
#
#   cmake -S tests/host -B out/host -G Ninja
#   cmake --build out/host
#   ctest --test-dir out/host --output-on-failure

cmake_minimum_required(VERSION 3.25)
project(sf3tsoereborn_host_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()
set(REPO_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

# add_host_test(<name> <sources>...): one test program, run by ctest.
function(add_host_test name)
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE ${REPO_SRC})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# Two PCs that play each other over a bad line: what each shows of both players
add_subdirectory(two_pcs)

# Dip switch rules (Track B)
add_host_test(match_rules_test match_rules_test.cpp ${REPO_SRC}/rules/match_rules.cpp)
add_host_test(custom_combo_test custom_combo_test.cpp ${REPO_SRC}/rules/custom_combo.cpp)
add_host_test(combo_finish_look_test combo_finish_look_test.cpp)
add_host_test(button_release_test button_release_test.cpp ${REPO_SRC}/moves/button_release.cpp)
add_host_test(full_gauge_test full_gauge_test.cpp ${REPO_SRC}/rules/full_gauge.cpp ${REPO_SRC}/rules/gauge_numbers.cpp ${REPO_SRC}/rules/custom_combo.cpp)
add_host_test(demo_test demo_test.cpp ${REPO_SRC}/demo/scenes.cpp ${REPO_SRC}/moves/move_list.cpp ${REPO_SRC}/moves/new_moves.cpp ${REPO_SRC}/moves/versions.cpp ${REPO_SRC}/colours/redrawn.cpp ${REPO_SRC}/colours/fighter_picture.cpp)
add_host_test(pads_test pads_test.cpp ${REPO_SRC}/menu/pads.cpp)
add_host_test(plates_test plates_test.cpp ${REPO_SRC}/moves/plates.cpp ${REPO_SRC}/moves/move_list.cpp ${REPO_SRC}/moves/new_moves.cpp
              ${REPO_SRC}/moves/versions.cpp ${REPO_SRC}/colours/redrawn.cpp ${REPO_SRC}/colours/fighter_picture.cpp ${REPO_SRC}/colours/colour_set.cpp)
add_host_test(move_edit_test move_edit_test.cpp ${REPO_SRC}/moves/versions.cpp ${REPO_SRC}/moves/move_editor.cpp ${REPO_SRC}/moves/move_list.cpp
              ${REPO_SRC}/moves/new_moves.cpp ${REPO_SRC}/colours/colour_editor.cpp ${REPO_SRC}/colours/colour_set.cpp
              ${REPO_SRC}/colours/fighter_picture.cpp ${REPO_SRC}/colours/projectiles.cpp ${REPO_SRC}/colours/tints.cpp ${REPO_SRC}/colours/redrawn.cpp)
add_host_test(new_moves_test new_moves_test.cpp ${REPO_SRC}/moves/new_moves.cpp ${REPO_SRC}/colours/colour_set.cpp ${REPO_SRC}/colours/projectiles.cpp ${REPO_SRC}/moves/versions.cpp ${REPO_SRC}/moves/move_list.cpp ${REPO_SRC}/colours/redrawn.cpp ${REPO_SRC}/colours/fighter_picture.cpp)

# Online call log (Track A)
add_host_test(live_log_test live_log_test.cpp ${REPO_SRC}/online/live_log.cpp)
add_host_test(live_signal_test live_signal_test.cpp)
add_host_test(live_player_test live_player_test.cpp)
add_host_test(live_session_test live_session_test.cpp ${REPO_SRC}/online/live_session.cpp)
add_host_test(session_folder_test session_folder_test.cpp ${REPO_SRC}/online/session_folder.cpp
              ${REPO_SRC}/online/live_session.cpp)
add_host_test(link_wire_test link_wire_test.cpp ${REPO_SRC}/online/link_wire.cpp ${REPO_SRC}/online/join_code.cpp)
find_package(Threads REQUIRED)
add_host_test(live_socket_test live_socket_test.cpp ${REPO_SRC}/online/live_socket.cpp)
target_link_libraries(live_socket_test PRIVATE Threads::Threads)
add_host_test(link_test link_test.cpp ${REPO_SRC}/online/link.cpp ${REPO_SRC}/online/link_wire.cpp
              ${REPO_SRC}/online/join_code.cpp ${REPO_SRC}/online/live_socket.cpp)
target_link_libraries(link_test PRIVATE Threads::Threads)
if(WIN32)
    target_link_libraries(live_socket_test PRIVATE ws2_32)
    target_link_libraries(link_test PRIVATE ws2_32)
endif()

# Fast graphics card
add_host_test(graphics_card_test graphics_card_test.cpp)

# Fighter colours (Track B)
add_host_test(pick_look_test pick_look_test.cpp ${REPO_SRC}/colours/pick_look.cpp ${REPO_SRC}/colours/colour_set.cpp ${REPO_SRC}/moves/plates.cpp
              ${REPO_SRC}/moves/move_list.cpp ${REPO_SRC}/moves/new_moves.cpp ${REPO_SRC}/moves/versions.cpp ${REPO_SRC}/colours/redrawn.cpp ${REPO_SRC}/colours/fighter_picture.cpp)
# The real hooks of the colour menu and the plates around a model of the game's select screen: it waits, and a press counts once
add_host_test(select_waits_test select_waits_test.cpp ${REPO_SRC}/colours/pick_look_hook.cpp ${REPO_SRC}/colours/pick_look.cpp ${REPO_SRC}/colours/colour_set.cpp
              ${REPO_SRC}/moves/plates_hook.cpp ${REPO_SRC}/moves/plates.cpp)
target_include_directories(select_waits_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stand_in)
# The hook itself, with stand_in/ in place of the toolkit's headers
add_host_test(first_match_test first_match_test.cpp ${REPO_SRC}/colours/colour_hook.cpp ${REPO_SRC}/colours/colour_set.cpp ${REPO_SRC}/colours/projectiles.cpp)
target_include_directories(first_match_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stand_in)
add_host_test(keep_file_test keep_file_test.cpp)
add_host_test(version_note_test version_note_test.cpp ${REPO_SRC}/online/meeting.cpp)
add_host_test(colour_set_test colour_set_test.cpp ${REPO_SRC}/colours/colour_set.cpp)
add_host_test(colour_editor_test colour_editor_test.cpp ${REPO_SRC}/colours/colour_editor.cpp
              ${REPO_SRC}/colours/colour_set.cpp ${REPO_SRC}/colours/fighter_picture.cpp ${REPO_SRC}/colours/life_bars.cpp
              ${REPO_SRC}/colours/menu_row.cpp ${REPO_SRC}/colours/projectiles.cpp ${REPO_SRC}/colours/tints.cpp
              ${REPO_SRC}/lobby/game_font.cpp ${REPO_SRC}/lobby/switch_menu.cpp ${REPO_SRC}/rules/match_rules.cpp)

add_host_test(projectiles_test projectiles_test.cpp ${REPO_SRC}/colours/colour_editor.cpp ${REPO_SRC}/colours/colour_set.cpp
              ${REPO_SRC}/colours/fighter_picture.cpp ${REPO_SRC}/colours/projectiles.cpp ${REPO_SRC}/colours/tints.cpp)

# The host's switch menu in the lobby (Track A)
add_host_test(switch_menu_test switch_menu_test.cpp ${REPO_SRC}/lobby/switch_menu.cpp ${REPO_SRC}/rules/match_rules.cpp)
add_host_test(game_font_test game_font_test.cpp ${REPO_SRC}/lobby/game_font.cpp)

# The Esc menu's controller (Track A)
add_host_test(menu_pad_test menu_pad_test.cpp ${REPO_SRC}/menu/menu_pad.cpp)
add_host_test(clean_pictures_test clean_pictures_test.cpp)
add_host_test(stage_choice_test stage_choice_test.cpp ${REPO_SRC}/menu/stage_choice.cpp ${REPO_SRC}/menu/stage_plate.cpp ${REPO_SRC}/menu/red_moon.cpp)
if(EXISTS ${REPO_SRC}/menu/old_stages_list.cpp)
    target_sources(stage_choice_test PRIVATE ${REPO_SRC}/menu/old_stages_list.cpp)
endif()
# The page's hooks themselves, with stand_in/ in place of the toolkit's headers
add_host_test(stage_hook_test stage_hook_test.cpp ${REPO_SRC}/menu/stage_plate_hook.cpp ${REPO_SRC}/menu/stage_choice.cpp ${REPO_SRC}/menu/stage_plate.cpp)
target_include_directories(stage_hook_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stand_in)
add_host_test(hd_progress_test hd_progress_test.cpp ${REPO_SRC}/menu/hd_progress.cpp)
add_host_test(hd_files_test hd_files_test.cpp ${REPO_SRC}/menu/hd_files.cpp)
# HD pictures of over 2 MB on Vulkan. The second one has stand_in/ in place of the toolkit's pool.
add_host_test(large_pictures_test large_pictures_test.cpp ${REPO_SRC}/video/large_pictures.cpp)
add_host_test(large_pictures_pool_test large_pictures_pool_test.cpp ${REPO_SRC}/video/large_pictures_pool.cpp ${REPO_SRC}/video/large_pictures.cpp)
target_include_directories(large_pictures_pool_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stand_in)
target_compile_definitions(large_pictures_pool_test PRIVATE REX_HAS_VULKAN=1)
# Every state that a player's folders can be in, also with leftovers of older versions: what the menu says of each, and that
# "Delete HD pictures and start again" gets out of it
add_host_test(hd_states_test hd_states_test.cpp ${REPO_SRC}/menu/hd_files.cpp ${REPO_SRC}/menu/hd_progress.cpp)
# Not a test: says what the game would say of a game folder, and deletes as the button does. For checks of scripts/hd_menus.py in real folders.
add_executable(hd_state hd_state.cpp ${REPO_SRC}/menu/hd_files.cpp ${REPO_SRC}/menu/hd_progress.cpp)
target_include_directories(hd_state PRIVATE ${REPO_SRC})
add_host_test(button_icons_test button_icons_test.cpp ${REPO_SRC}/menu/button_icons.cpp ${REPO_SRC}/colours/menu_row.cpp
              ${REPO_SRC}/lobby/game_font.cpp)

# Finding friends without codes (Track A). tests/meeting runs it against the real server code.
add_host_test(meeting_test meeting_test.cpp ${REPO_SRC}/online/meeting.cpp ${REPO_SRC}/online/meeting_socket.cpp)
if(WIN32)
    target_link_libraries(meeting_test PRIVATE winhttp)
endif()

# The CRT filters (Track A)
add_host_test(crt_filter_test crt_filter_test.cpp ${REPO_SRC}/video/filter_row.cpp ${REPO_SRC}/lobby/game_font.cpp)

# Add-ons, and the game's screens without what a PC has no use for (Track A)
add_host_test(dlc_files_test dlc_files_test.cpp ${REPO_SRC}/menu/dlc_files.cpp)
add_host_test(music_choice_test music_choice_test.cpp ${REPO_SRC}/menu/music_choice.cpp ${REPO_SRC}/menu/music_setups.cpp ${REPO_SRC}/menu/music_lists.cpp ${REPO_SRC}/menu/music_length.cpp ${REPO_SRC}/menu/plain_song.cpp ${REPO_SRC}/menu/game_sets.cpp ${REPO_SRC}/menu/xma_pieces.cpp ${REPO_SRC}/menu/dlc_files.cpp
              ${REPO_SRC}/menu/old_music.cpp)
add_host_test(music_match_test music_match_test.cpp ${REPO_SRC}/menu/music_match.cpp ${REPO_SRC}/menu/music_choice.cpp ${REPO_SRC}/menu/music_setups.cpp ${REPO_SRC}/menu/music_lists.cpp ${REPO_SRC}/menu/music_length.cpp
              ${REPO_SRC}/menu/plain_song.cpp ${REPO_SRC}/menu/game_sets.cpp ${REPO_SRC}/menu/xma_pieces.cpp ${REPO_SRC}/menu/dlc_files.cpp ${REPO_SRC}/menu/old_music.cpp)
add_host_test(music_rewind_test music_rewind_test.cpp ${REPO_SRC}/menu/music_rewind.cpp)
add_host_test(music_setups_test music_setups_test.cpp ${REPO_SRC}/menu/music_setups.cpp ${REPO_SRC}/menu/music_match.cpp ${REPO_SRC}/menu/music_choice.cpp ${REPO_SRC}/menu/music_lists.cpp ${REPO_SRC}/menu/music_length.cpp
              ${REPO_SRC}/menu/plain_song.cpp ${REPO_SRC}/menu/game_sets.cpp ${REPO_SRC}/menu/xma_pieces.cpp ${REPO_SRC}/menu/dlc_files.cpp ${REPO_SRC}/menu/old_music.cpp)
# What a player's saved music must survive: the update, crashes between the writes, damaged files, an older version in between
add_host_test(setups_break_test setups_break_test.cpp ${REPO_SRC}/menu/music_setups.cpp ${REPO_SRC}/menu/music_match.cpp ${REPO_SRC}/menu/music_choice.cpp ${REPO_SRC}/menu/music_lists.cpp
              ${REPO_SRC}/menu/music_length.cpp ${REPO_SRC}/menu/plain_song.cpp ${REPO_SRC}/menu/game_sets.cpp ${REPO_SRC}/menu/xma_pieces.cpp ${REPO_SRC}/menu/dlc_files.cpp ${REPO_SRC}/menu/old_music.cpp)
add_host_test(old_music_test old_music_test.cpp ${REPO_SRC}/menu/old_music.cpp ${REPO_SRC}/menu/plain_song.cpp ${REPO_SRC}/menu/music_length.cpp ${REPO_SRC}/menu/dlc_files.cpp)
add_host_test(xma_pieces_test xma_pieces_test.cpp ${REPO_SRC}/menu/xma_pieces.cpp ${REPO_SRC}/menu/game_sets.cpp ${REPO_SRC}/menu/music_length.cpp ${REPO_SRC}/menu/plain_song.cpp
              ${REPO_SRC}/menu/dlc_files.cpp)
add_host_test(plain_song_test plain_song_test.cpp ${REPO_SRC}/menu/plain_song.cpp ${REPO_SRC}/menu/music_length.cpp ${REPO_SRC}/menu/dlc_files.cpp)
add_host_test(old_stages_test old_stages_test.cpp ${REPO_SRC}/menu/old_stages.cpp ${REPO_SRC}/menu/old_stages_list.cpp ${REPO_SRC}/menu/old_stages_moving.cpp
              ${REPO_SRC}/menu/old_stages_moving_ng.cpp ${REPO_SRC}/menu/old_stages_moving_2i.cpp ${REPO_SRC}/menu/old_stage_file.cpp ${REPO_SRC}/lobby/game_font.cpp)
# To look at made stages: no test
add_executable(old_stage_look old_stage_look.cpp ${REPO_SRC}/menu/old_stage_file.cpp ${REPO_SRC}/lobby/game_font.cpp)
target_include_directories(old_stage_look PRIVATE ${REPO_SRC})
add_host_test(old_stage_file_test old_stage_file_test.cpp ${REPO_SRC}/menu/old_stage_file.cpp)
add_host_test(tidy_screens_test tidy_screens_test.cpp ${REPO_SRC}/menu/tidy_screens.cpp ${REPO_SRC}/menu/menu_pages.cpp ${REPO_SRC}/menu/menu_pad.cpp
              ${REPO_SRC}/colours/menu_row.cpp ${REPO_SRC}/lobby/game_font.cpp)
# The new name on the title screen
add_host_test(title_name_test title_name_test.cpp ${REPO_SRC}/menu/title_name.cpp ${REPO_SRC}/menu/button_icons.cpp ${REPO_SRC}/colours/menu_row.cpp
              ${REPO_SRC}/lobby/game_font.cpp)
add_host_test(old_stage_moving_test old_stage_moving_test.cpp ${REPO_SRC}/menu/old_stage_moving_file.cpp ${REPO_SRC}/lobby/game_font.cpp)
