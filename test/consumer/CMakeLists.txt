cmake_minimum_required(VERSION 3.21)
project(sdlgfx_consumer LANGUAGES C)

find_package(SDL_gfx REQUIRED CONFIG)

add_executable(consumer main.c)
target_link_libraries(consumer PRIVATE SDL_gfx::SDL_gfx)
if(SDLMAIN_LIBRARY)
    target_link_libraries(consumer PRIVATE "${SDLMAIN_LIBRARY}")
endif()
