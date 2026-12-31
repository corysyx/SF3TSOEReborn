# Two PCs that play each other: tests/host/two_pcs. Also on its own: cmake -S tests/host/two_pcs -B <folder>
cmake_minimum_required(VERSION 3.25)
project(sf3tsoereborn_two_pcs LANGUAGES CXX)
if(WIN32)  # each PC is a process of its own, made with fork()
    return()
endif()
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(SF3_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../../src CACHE PATH "The src folder that is tested; another tree's to compare")
set(SRC ${SF3_SRC})
enable_testing()
find_package(Threads REQUIRED)
add_executable(two_pcs_test two_pcs_test.cpp pc.cpp pc_sockets.cpp
    ${SRC}/colours/colour_hook.cpp ${SRC}/colours/pick_look_hook.cpp ${SRC}/colours/projectile_hook.cpp ${SRC}/colours/pack_looks.cpp
    ${SRC}/colours/pick_look.cpp ${SRC}/colours/colour_set.cpp ${SRC}/colours/projectiles.cpp ${SRC}/colours/fighter_picture.cpp ${SRC}/colours/redrawn.cpp
    ${SRC}/moves/versions.cpp ${SRC}/moves/new_moves.cpp ${SRC}/moves/move_list.cpp ${SRC}/moves/plates.cpp
    ${SRC}/online/play_online.cpp ${SRC}/online/link.cpp ${SRC}/online/link_wire.cpp ${SRC}/online/join_code.cpp ${SRC}/online/live_session.cpp
    ${SRC}/online/meeting.cpp ${SRC}/online/meeting_place.cpp ${SRC}/online/meeting_socket.cpp)
target_include_directories(two_pcs_test PRIVATE stand_in ${SRC})
target_link_libraries(two_pcs_test PRIVATE Threads::Threads)
add_test(NAME two_pcs_test COMMAND two_pcs_test)
