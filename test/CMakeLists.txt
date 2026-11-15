# Automated tests (CTest). Labels: package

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
