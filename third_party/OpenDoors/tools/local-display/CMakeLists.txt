cmake_minimum_required(VERSION 3.22)

set(console_source "${PROJECT_SOURCE_DIR}/third_party/st_console")
set(BUILD_TESTING OFF)
set(ST_CONSOLE_TEST OFF)
set(ST_CONSOLE_OPENGL OFF)
set(ST_CONSOLE_SLANG OFF)
set(ST_CONSOLE_CURSES OFF)
if(WIN32)
    set(ST_CONSOLE_SDL OFF)
endif()
if(APPLE AND (NOT DEFINED ST_CONSOLE_SDL OR ST_CONSOLE_SDL STREQUAL "AUTO"))
    find_path(OPENDOORS_SDL2_HEADERS SDL.h PATH_SUFFIXES SDL2)
    if(OPENDOORS_SDL2_HEADERS)
        set(ST_CONSOLE_SDL ON)
    endif()
endif()
if(UNIX)
    foreach(dependency IN ITEMS WAYLAND XKBCOMMON X11 XINERAMA XRANDR XRENDER TERMINFO)
        set(ST_DEP_${dependency}_SOURCE INSTALLED)
        set(ST_DEP_${dependency}_LINKAGE RUNTIME)
    endforeach()
endif()
include("${console_source}/cmake/SynctermCStandard.cmake")
add_subdirectory("${console_source}/src/console"
    "${CMAKE_CURRENT_BINARY_DIR}/console" EXCLUDE_FROM_ALL)

set(console_targets st_console st_codepage st_pixels st_time st_unicode_grapheme
    st_unicode_normalization st_unicode_text st_unicode_width st_utf8
    syncterm_array_list syncterm_dynamic_library syncterm_event syncterm_io_error
    syncterm_string_compat syncterm_threads)
if(WIN32)
    list(APPEND console_targets st_windows_utf)
endif()
set_target_properties(${console_targets} PROPERTIES POSITION_INDEPENDENT_CODE ON
    C_VISIBILITY_PRESET hidden OBJC_VISIBILITY_PRESET hidden)
set(OD_CONSOLE_TARGETS "${console_targets}" PARENT_SCOPE)
set(console_includes "${console_source}" "${console_source}/src/console"
    "${console_source}/src/input/controller" "${console_source}/src/graphics/pixels"
    "${console_source}/src/text/codepage")
set(OD_CONSOLE_INCLUDES "${console_includes}" PARENT_SCOPE)

get_target_property(have_quartz st_console SYNCTERM_CONFIG_ST_CONSOLE_HAVE_QUARTZ)
get_target_property(have_sdl st_console SYNCTERM_CONFIG_ST_CONSOLE_HAVE_SDL)
if(UNIX AND (have_quartz OR have_sdl))
    add_executable(opendoors-local-display local_display.c
        "${PROJECT_SOURCE_DIR}/src/ODDisplayConsole.c")
    set_target_properties(opendoors-local-display PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    target_compile_features(opendoors-local-display PRIVATE c_std_17)
    target_include_directories(opendoors-local-display PRIVATE
        "${PROJECT_SOURCE_DIR}/src" "${PROJECT_SOURCE_DIR}/include" ${console_includes})
    target_link_libraries(opendoors-local-display PRIVATE st_console st_codepage)
    if(have_quartz)
        target_compile_definitions(opendoors-local-display PRIVATE OD_DISPLAY_QUARTZ=1)
    endif()
    if(have_sdl)
        target_compile_definitions(opendoors-local-display PRIVATE OD_DISPLAY_SDL=1)
    endif()
    if(OD_HAVE_SPAWN_CLOSEFROM)
        target_compile_definitions(opendoors-local-display PRIVATE OD_HAVE_SPAWN_CLOSEFROM=1)
    endif()
    install(TARGETS opendoors-local-display RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
install(FILES "${console_source}/LICENSE"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/opendoors" RENAME LICENSE.SyncTERM)
install(FILES "${console_source}/src/text/unicode_text/LICENSE.UNICODE"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/opendoors")
