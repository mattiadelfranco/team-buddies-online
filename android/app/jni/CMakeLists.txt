# The game as the library that SDL's Activity loads (libmain.so), with SDL built from its sources (SDL3_SOURCE).
cmake_minimum_required(VERSION 3.22)
project(TeamBuddies C CXX)

get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL3_SOURCE}" sdl EXCLUDE_FROM_ALL)

execute_process(COMMAND sh "${ROOT}/tools/sources.sh" game sdl OUTPUT_VARIABLE SOURCES RESULT_VARIABLE FAILED
                OUTPUT_STRIP_TRAILING_WHITESPACE)
if(FAILED)
    message(FATAL_ERROR "tools/sources.sh failed")
endif()
string(REPLACE "\n" ";" SOURCES "${SOURCES}")
list(TRANSFORM SOURCES PREPEND "${ROOT}/")
# a file that comes or goes changes its folder: the list is asked again
set(FOLDERS ${SOURCES})
list(TRANSFORM FOLDERS REPLACE "/[^/]*$" "")
list(REMOVE_DUPLICATES FOLDERS)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${FOLDERS})

add_library(main SHARED ${SOURCES})
target_compile_features(main PRIVATE cxx_std_17)
target_include_directories(main PRIVATE "${ROOT}")
target_compile_definitions(main PRIVATE NDEBUG TB_PLAYERS)
# as build.sh and build_mac.sh, so that the rules come out the same; -fsigned-char: on Android's ARM a char has no sign by itself
target_compile_options(main PRIVATE -O2 -fwrapv -fno-strict-aliasing -ffp-contract=off -fsigned-char
    -Wall -Wno-unknown-pragmas -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-label
    -Wno-sign-compare -Wno-vexing-parse)
target_link_libraries(main PRIVATE SDL3::SDL3-shared log)
