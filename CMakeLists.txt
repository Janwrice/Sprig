cmake_minimum_required(VERSION 3.21)
project(Zhitou VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
option(ZHITOU_BUILD_TESTS "Build the gallery tests" OFF)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/EUI-NEO/CMakeLists.txt")
    message(FATAL_ERROR "Run git submodule update --init --recursive first.")
endif()

if(WIN32)
    enable_language(RC)
    set(CMAKE_DISABLE_FIND_PACKAGE_CURL TRUE)
    if(MINGW)
        string(APPEND CMAKE_RC_FLAGS " --use-temp-file")
    endif()
endif()
if(MSVC)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
endif()

set(EUI_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(EUI_DEPS_MODE bundled CACHE STRING "" FORCE)
set(EUI_RENDER_BACKEND opengl CACHE STRING "" FORCE)
set(EUI_WINDOW_BACKEND glfw CACHE STRING "" FORCE)
set(EUI_ENABLE_TRAY OFF CACHE BOOL "" FORCE)
set(EUI_ENABLE_MARKDOWN OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/EUI-NEO EXCLUDE_FROM_ALL)

# Our SVGs are compiled into the application. No EUI demo assets are needed.
set_property(GLOBAL PROPERTY EUI_NEO_APP_ASSETS_DIR "")
set_property(GLOBAL PROPERTY EUI_NEO_APP_ICON_RESOURCE "")

add_library(zhitou_core STATIC src/library.cpp src/cache.cpp)
target_include_directories(zhitou_core PUBLIC src)
if(WIN32)
    target_compile_definitions(zhitou_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

add_library(zhitou_decode STATIC src/decode.cpp)
target_include_directories(zhitou_decode PUBLIC src)
if(WIN32)
    target_compile_definitions(zhitou_decode PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(zhitou_decode PRIVATE windowscodecs ole32 uuid)
else()
    target_link_libraries(zhitou_decode PRIVATE eui::neo)
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    assets/mark.svg assets/postcards.svg)
file(READ assets/mark.svg ZHITOU_MARK)
file(READ assets/postcards.svg ZHITOU_ART)
configure_file(assets/embedded.hpp.in generated/embedded.hpp @ONLY)

add_executable(zhitou src/main.cpp src/gallery.cpp src/browser.cpp src/viewer.cpp
                      src/images.cpp src/ui.cpp)
target_include_directories(zhitou PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
if(WIN32)
    include(cmake/Notices.cmake)
    target_sources(zhitou PRIVATE assets/zhitou.rc)
    target_include_directories(zhitou PRIVATE assets)
    if(MSVC)
        target_sources(zhitou PRIVATE assets/zhitou.manifest)
    else()
        set_source_files_properties(assets/zhitou.rc PROPERTIES COMPILE_DEFINITIONS ZHITOU_RC_MANIFEST)
    endif()
    set_source_files_properties(assets/zhitou.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/zhitou.ico;${CMAKE_CURRENT_SOURCE_DIR}/assets/zhitou.manifest;${notices_path}")
endif()
target_link_libraries(zhitou PRIVATE zhitou_core zhitou_decode)
eui_neo_configure_app(zhitou)

# Keep intermediate paths ASCII for MinGW Makefiles and name the portable
# application at install time, independently of the generator's code page.
install(PROGRAMS "$<TARGET_FILE:zhitou>" DESTINATION .
        RENAME "枝头${CMAKE_EXECUTABLE_SUFFIX}")

if(ZHITOU_BUILD_TESTS)
    enable_testing()
    add_executable(library_test tests/library_test.cpp)
    target_link_libraries(library_test PRIVATE zhitou_core)
    add_test(NAME library COMMAND library_test)
    add_executable(navigation_test tests/navigation_test.cpp)
    target_include_directories(navigation_test PRIVATE src)
    target_link_libraries(navigation_test PRIVATE eui::neo)
    add_test(NAME navigation COMMAND navigation_test)

    add_executable(cache_process tests/cache_process.cpp)
    target_link_libraries(cache_process PRIVATE zhitou_core)
    set_target_properties(cache_process PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/tests/$<CONFIG>/cache-probe")
    add_test(NAME cache_write COMMAND cache_process write)
    add_test(NAME cache_reopen COMMAND cache_process read)
    set_tests_properties(cache_write PROPERTIES FIXTURES_SETUP sidecar)
    set_tests_properties(cache_reopen PROPERTIES FIXTURES_REQUIRED sidecar
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/tests")

    add_executable(decode_test tests/decode_test.cpp)
    target_link_libraries(decode_test PRIVATE zhitou_decode)
    add_test(NAME decode COMMAND decode_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    if(WIN32)
        # Exercise the macOS/Linux stb_image path on Windows too.
        add_executable(portable_test tests/decode_test.cpp src/decode.cpp)
        target_include_directories(portable_test PRIVATE src)
        target_compile_definitions(portable_test PRIVATE ZHITOU_TEST_PORTABLE_DECODER)
        target_link_libraries(portable_test PRIVATE eui::neo)
        add_test(NAME portable_decoder COMMAND portable_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    endif()
endif()
