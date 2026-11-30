cmake_minimum_required(VERSION 3.22.1)

project(MednafenAndroid LANGUAGES C CXX)

if(NOT DEFINED SDL2_SOURCE_DIR OR NOT EXISTS "${SDL2_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "SDL2_SOURCE_DIR must point to the SDL2 source tree")
endif()

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)

add_subdirectory("${SDL2_SOURCE_DIR}" SDL2)
add_subdirectory(src)
