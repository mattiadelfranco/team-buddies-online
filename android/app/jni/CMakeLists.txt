# The game and the launcher as the libraries that SDL's Activity loads (libmain.so, liblauncher.so), with SDL built from its sources (SDL3_SOURCE).
cmake_minimum_required(VERSION 3.22)
project(TeamBuddies C CXX)

get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL3_SOURCE}" sdl EXCLUDE_FROM_ALL)

# the sources of one of the two programs (tools/sources.sh), and how both are compiled
function(add_program NAME PROGRAM)
    execute_process(COMMAND sh "${ROOT}/tools/sources.sh" ${PROGRAM} android OUTPUT_VARIABLE SOURCES RESULT_VARIABLE FAILED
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

    add_library(${NAME} SHARED ${SOURCES})
    target_compile_features(${NAME} PRIVATE cxx_std_17)
    target_include_directories(${NAME} PRIVATE "${ROOT}")
    target_compile_definitions(${NAME} PRIVATE NDEBUG TB_PLAYERS)
    # as build.sh and build_mac.sh, so that the rules come out the same; -fsigned-char: on Android's ARM a char has no sign by itself
    target_compile_options(${NAME} PRIVATE -O2 -fwrapv -fno-strict-aliasing -ffp-contract=off -fsigned-char
        -Wall -Wno-unknown-pragmas -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-label
        -Wno-sign-compare -Wno-vexing-parse)
    target_link_libraries(${NAME} PRIVATE SDL3::SDL3-shared log)
endfunction()

add_program(main game)

add_program(launcher launcher)
target_include_directories(launcher PRIVATE "${ROOT}/third_party/stb")
target_compile_definitions(launcher PRIVATE "TB_CHANGELOG=\"${ROOT}/CHANGELOG.md\"" "TB_FONT_DIR=\"${ROOT}/launcher/fonts\"")

# the game as a program without a window, in the package by a library's name
add_executable(headless headless.cpp)
set_target_properties(headless PROPERTIES OUTPUT_NAME libheadless.so LINK_FLAGS "-Wl,-rpath,'$ORIGIN'")
target_link_libraries(headless PRIVATE main SDL3::SDL3-shared)
