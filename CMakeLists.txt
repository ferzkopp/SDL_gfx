cmake_minimum_required(VERSION 3.21)

# Single source of truth for the version: the macros in SDL_gfxPrimitives.h.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/SDL_gfxPrimitives.h" _sdlgfx_version_lines
     REGEX "^#define[ \t]+SDL_GFXPRIMITIVES_(MAJOR|MINOR|MICRO)[ \t]+[0-9]+")
foreach(_part MAJOR MINOR MICRO)
    string(REGEX REPLACE ".*SDL_GFXPRIMITIVES_${_part}[ \t]+([0-9]+).*" "\\1" _sdlgfx_${_part} "${_sdlgfx_version_lines}")
endforeach()

project(SDL_gfx
    VERSION ${_sdlgfx_MAJOR}.${_sdlgfx_MINOR}.${_sdlgfx_MICRO}
    DESCRIPTION "Graphics primitives, rotozoomer, framerate control, image filters and blitters for SDL 1.2"
    HOMEPAGE_URL "https://github.com/ferzkopp/SDL_gfx"
    LANGUAGES C)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(SDLGFX_SDL_REQUIRED_VERSION 1.2.0)

option(SDLGFX_SHARED  "Build the shared SDL_gfx library" ON)
option(SDLGFX_STATIC  "Build the static SDL_gfx library" OFF)
option(SDLGFX_INSTALL "Generate install rules" ${PROJECT_IS_TOP_LEVEL})
option(SDLGFX_DEMOS   "Build the interactive demo programs" ${PROJECT_IS_TOP_LEVEL})
option(SDLGFX_TESTS   "Build the automated tests (CTest)" ${PROJECT_IS_TOP_LEVEL})
option(SDLGFX_WERROR  "Treat compiler warnings as errors" OFF)
option(SDLGFX_ANALYZE "Run the MSVC code analyzer (/analyze) on the library sources" OFF)
option(SDLGFX_DOCS    "Add the 'docs' target (Doxygen HTML) if Doxygen is found" ${PROJECT_IS_TOP_LEVEL})

if(NOT SDLGFX_SHARED AND NOT SDLGFX_STATIC)
    message(FATAL_ERROR "Enable at least one of SDLGFX_SHARED or SDLGFX_STATIC")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

if(PROJECT_IS_TOP_LEVEL)
    # Executables and DLLs side by side so demos/tests run without PATH changes.
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
endif()
set(SDLGFX_RUNTIME_DIR "${PROJECT_BINARY_DIR}/bin")

# SDL 1.2 (classic SDL-1.2 or sdl12-compat) via CMake's FindSDL module, which provides SDL::SDL.
find_package(SDL ${SDLGFX_SDL_REQUIRED_VERSION} REQUIRED)
if(SDLMAIN_LIBRARY AND NOT TARGET SDL::SDLmain)
    add_library(SDL::SDLmain UNKNOWN IMPORTED)
    set_target_properties(SDL::SDLmain PROPERTIES IMPORTED_LOCATION "${SDLMAIN_LIBRARY}")
endif()

# Files that demos and tests need next to their executables: SDL runtime DLLs (Windows), sample
# images and fonts. Copied by a single target to avoid parallel copies of the same files.
file(GLOB SDLGFX_TEST_DATA CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/test/data/*.bmp"
    "${PROJECT_SOURCE_DIR}/Fonts/*.fnt")
set(_sdlgfx_runtime_files ${SDLGFX_TEST_DATA})
if(WIN32)
    # SDL.dll next to SDL.lib's install prefix (bin/); sdl12-compat additionally needs SDL2.dll.
    get_filename_component(_sdlgfx_sdl_prefix "${SDL_INCLUDE_DIR}" DIRECTORY)
    get_filename_component(_sdlgfx_sdl_prefix "${_sdlgfx_sdl_prefix}" DIRECTORY)
    file(GLOB _sdlgfx_sdl_dlls "${_sdlgfx_sdl_prefix}/bin/SDL.dll" "${_sdlgfx_sdl_prefix}/bin/SDL2.dll")
    list(APPEND _sdlgfx_runtime_files ${_sdlgfx_sdl_dlls})
endif()
add_custom_target(sdlgfx_runtime
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SDLGFX_RUNTIME_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${_sdlgfx_runtime_files} "${SDLGFX_RUNTIME_DIR}"
    COMMENT "Copying SDL runtime, sample images and fonts to ${SDLGFX_RUNTIME_DIR}"
    VERBATIM)

set(SDLGFX_PUBLIC_HEADERS
    SDL_framerate.h
    SDL_gfxBlitFunc.h
    SDL_gfxPrimitives.h
    SDL_gfxPrimitives_font.h
    SDL_imageFilter.h
    SDL_rotozoom.h)
set(SDLGFX_SOURCES
    SDL_framerate.c
    SDL_gfxBlitFunc.c
    SDL_gfxPrimitives.c
    SDL_imageFilter.c
    SDL_rotozoom.c)

# Warning and hardening flags shared by the library, tests and demos.
add_library(sdlgfx_build_flags INTERFACE)
if(MSVC)
    target_compile_options(sdlgfx_build_flags INTERFACE /W4 /sdl /guard:cf $<$<BOOL:${SDLGFX_WERROR}>:/WX>)
    target_link_options(sdlgfx_build_flags INTERFACE /guard:cf)
    target_compile_definitions(sdlgfx_build_flags INTERFACE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(sdlgfx_build_flags INTERFACE
        -Wall -Wextra -Wshadow -Wpointer-arith -Wstrict-prototypes
        -fstack-protector-strong
        $<$<NOT:$<CONFIG:Debug>>:-U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2>
        $<$<BOOL:${SDLGFX_WERROR}>:-Werror>)
endif()

set(SDLGFX_TARGETS)

function(sdlgfx_configure_library target)
    target_sources(${target} PRIVATE ${SDLGFX_SOURCES} ${SDLGFX_PUBLIC_HEADERS})
    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/SDL>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
    target_link_libraries(${target}
        PUBLIC SDL::SDL
        PRIVATE $<BUILD_INTERFACE:sdlgfx_build_flags>)
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    set_target_properties(${target} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    if(MSVC AND SDLGFX_ANALYZE)
        target_compile_options(${target} PRIVATE /analyze /analyze:external-)
    endif()
endfunction()

if(SDLGFX_SHARED)
    add_library(SDL_gfx SHARED)
    sdlgfx_configure_library(SDL_gfx)
    target_compile_definitions(SDL_gfx PRIVATE DLL_EXPORT INTERFACE LIBSDL_GFX_DLL_IMPORT)
    set_target_properties(SDL_gfx PROPERTIES EXPORT_NAME SDL_gfx RUNTIME_OUTPUT_DIRECTORY "${SDLGFX_RUNTIME_DIR}")
    if((UNIX AND NOT APPLE) OR MINGW)
        # Same SONAME as the former libtool build: libSDL_gfx.so.16. 2.0.27 used -version-info 25:1:9 (file
        # version 16.9.1); 2.0.28 changes no interfaces, so only the revision increases (25:2:9 -> 16.9.2).
        set_target_properties(SDL_gfx PROPERTIES SOVERSION 16 VERSION 16.9.2)
    endif()
    add_library(SDL_gfx::SDL_gfx ALIAS SDL_gfx)
    list(APPEND SDLGFX_TARGETS SDL_gfx)
endif()

if(SDLGFX_STATIC)
    add_library(SDL_gfx-static STATIC)
    sdlgfx_configure_library(SDL_gfx-static)
    # Avoid a name clash with the DLL import library on Windows.
    set_target_properties(SDL_gfx-static PROPERTIES
        OUTPUT_NAME $<IF:$<BOOL:${MSVC}>,SDL_gfx-static,SDL_gfx>
        EXPORT_NAME SDL_gfx-static
        POSITION_INDEPENDENT_CODE ON)
    add_library(SDL_gfx::SDL_gfx-static ALIAS SDL_gfx-static)
    list(APPEND SDLGFX_TARGETS SDL_gfx-static)
endif()

if(SDLGFX_DEMOS)
    add_subdirectory(demo)
endif()

if(SDLGFX_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()

# API documentation: cmake --build --preset <preset> --target docs -> <build>/docs/html (not installed).
# Doxygen warnings (e.g. undocumented public symbols) fail the target.
if(SDLGFX_DOCS)
    find_package(Doxygen OPTIONAL_COMPONENTS dot)
    if(DOXYGEN_FOUND)
        set(SDLGFX_DOCS_OUTPUT "${PROJECT_BINARY_DIR}/docs")
        if(TARGET Doxygen::dot)
            set(SDLGFX_DOCS_HAVE_DOT YES)
            get_filename_component(SDLGFX_DOCS_DOT_PATH "${DOXYGEN_DOT_EXECUTABLE}" DIRECTORY)
        else()
            set(SDLGFX_DOCS_HAVE_DOT NO)
            set(SDLGFX_DOCS_DOT_PATH "")
        endif()
        configure_file(docs/Doxyfile.in "${PROJECT_BINARY_DIR}/Doxyfile" @ONLY)
        add_custom_target(docs
            COMMAND Doxygen::doxygen "${PROJECT_BINARY_DIR}/Doxyfile"
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            COMMENT "Generating API documentation in ${SDLGFX_DOCS_OUTPUT}/html"
            VERBATIM)
    else()
        message(STATUS "Doxygen not found: no 'docs' target")
    endif()
endif()

if(SDLGFX_INSTALL)
    set(SDLGFX_CMAKE_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/SDL_gfx")

    install(TARGETS ${SDLGFX_TARGETS} EXPORT SDL_gfxTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(FILES ${SDLGFX_PUBLIC_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/SDL)
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/SDL_gfx)
    if(MSVC AND SDLGFX_SHARED)
        install(FILES $<TARGET_PDB_FILE:SDL_gfx> DESTINATION ${CMAKE_INSTALL_BINDIR} OPTIONAL)
    endif()

    install(EXPORT SDL_gfxTargets NAMESPACE SDL_gfx:: DESTINATION ${SDLGFX_CMAKE_DIR})
    configure_package_config_file(cmake/SDL_gfxConfig.cmake.in
        "${PROJECT_BINARY_DIR}/SDL_gfxConfig.cmake"
        INSTALL_DESTINATION ${SDLGFX_CMAKE_DIR})
    write_basic_package_version_file("${PROJECT_BINARY_DIR}/SDL_gfxConfigVersion.cmake"
        COMPATIBILITY SameMajorVersion)
    install(FILES
        "${PROJECT_BINARY_DIR}/SDL_gfxConfig.cmake"
        "${PROJECT_BINARY_DIR}/SDL_gfxConfigVersion.cmake"
        DESTINATION ${SDLGFX_CMAKE_DIR})

    set(SDLGFX_PC_LIB SDL_gfx)
    if(NOT SDLGFX_SHARED AND MSVC)
        set(SDLGFX_PC_LIB SDL_gfx-static)
    endif()
    configure_file(cmake/SDL_gfx.pc.in "${PROJECT_BINARY_DIR}/SDL_gfx.pc" @ONLY)
    install(FILES "${PROJECT_BINARY_DIR}/SDL_gfx.pc" DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endif()
