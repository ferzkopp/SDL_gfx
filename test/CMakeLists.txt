# Automated tests (CTest). Labels: unit, golden, timing (excluded by the presets), package

# --- gfxtests: suites built on a small self-contained harness (gfxtest.h; SDL 1.2 has no SDL_test) ---
set(SDLGFX_TEST_LIB SDL_gfx::SDL_gfx)
if(NOT TARGET SDL_gfx::SDL_gfx)
    set(SDLGFX_TEST_LIB SDL_gfx::SDL_gfx-static)
endif()

set(SDLGFX_GOLDEN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/golden/sdl1")
set(SDLGFX_FAILED_DIR "${CMAKE_CURRENT_BINARY_DIR}/failed")
file(MAKE_DIRECTORY "${SDLGFX_FAILED_DIR}")

add_executable(gfxtests
    testsuites.c
    gfxtest.c
    gfxtest.h
    test_primitives.c
    test_rotozoom.c
    test_imagefilter.c
    test_framerate.c
    test_blitfunc.c)
target_link_libraries(gfxtests PRIVATE ${SDLGFX_TEST_LIB} sdlgfx_build_flags)
if(TARGET SDL::SDLmain)
    target_link_libraries(gfxtests PRIVATE SDL::SDLmain)
endif()
if(UNIX)
    target_link_libraries(gfxtests PRIVATE m)
endif()
target_compile_definitions(gfxtests PRIVATE
    GFXTEST_GOLDEN_DIR="${SDLGFX_GOLDEN_DIR}"
    GFXTEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    GFXTEST_FONT_DIR="${PROJECT_SOURCE_DIR}/Fonts")
set_target_properties(gfxtests PROPERTIES C_STANDARD 99 FOLDER test RUNTIME_OUTPUT_DIRECTORY "${SDLGFX_RUNTIME_DIR}")
add_dependencies(gfxtests sdlgfx_runtime)

foreach(suite Primitives Rotozoom ImageFilter Framerate FramerateTiming BlitFunc)
    add_test(NAME ${suite} COMMAND gfxtests --filter ${suite} --output-dir "${SDLGFX_FAILED_DIR}"
        WORKING_DIRECTORY "${SDLGFX_FAILED_DIR}")
    set_tests_properties(${suite} PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy"
        TIMEOUT 120)
endforeach()
set_tests_properties(Primitives Rotozoom PROPERTIES LABELS "golden;unit")
set_tests_properties(ImageFilter Framerate BlitFunc PROPERTIES LABELS unit)
set_tests_properties(FramerateTiming PROPERTIES LABELS timing RUN_SERIAL TRUE)

# Regenerate the golden images and checksums from the current code:
#   cmake --build --preset win-debug --target gfxtests_generate_golden
add_custom_target(gfxtests_generate_golden
    COMMAND gfxtests --generate --golden-dir "${SDLGFX_GOLDEN_DIR}"
    DEPENDS gfxtests
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    COMMENT "Writing golden images to ${SDLGFX_GOLDEN_DIR}"
    VERBATIM)

# --- Package test: install into a scratch prefix, then build and run a find_package() consumer.
if(SDLGFX_INSTALL)
    get_filename_component(_sdl_prefix "${SDL_INCLUDE_DIR}" DIRECTORY)
    get_filename_component(_sdl_prefix "${_sdl_prefix}" DIRECTORY)
    add_test(NAME package.find_package
        COMMAND ${CMAKE_COMMAND}
            -DBUILD_DIR=${PROJECT_BINARY_DIR}
            -DCONFIG=$<CONFIG>
            -DPREFIX=${CMAKE_CURRENT_BINARY_DIR}/package-prefix
            -DCONSUMER_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/consumer
            -DCONSUMER_BINARY=${CMAKE_CURRENT_BINARY_DIR}/consumer-build
            -DGENERATOR=${CMAKE_GENERATOR}
            -DC_COMPILER=${CMAKE_C_COMPILER}
            -DSDL_PREFIX=${_sdl_prefix}
            -DRUNTIME_DIR=${SDLGFX_RUNTIME_DIR}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/consumer/run_consumer_test.cmake)
    set_tests_properties(package.find_package PROPERTIES LABELS package TIMEOUT 300)
endif()
