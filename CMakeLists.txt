cmake_minimum_required(VERSION 3.21)

project(kc_cpp
    VERSION 0.1.0
    DESCRIPTION "Header-only C++20 data structures and allocators"
    LANGUAGES CXX)

# Write build/compile_commands.json so clangd (Zed, VS Code, ...) knows the include
# paths and flags for every file in tests/ and examples/. Only for our own builds,
# a project that uses kc-cpp decides this for itself.
if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

# ---- Library ---------------------------------------------------------------
# Header-only, so it's an INTERFACE target: nothing is compiled, consumers just
# get the include path and the C++20 requirement.
add_library(kc_cpp INTERFACE)
add_library(kc::cpp ALIAS kc_cpp)

target_include_directories(kc_cpp INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(kc_cpp INTERFACE cxx_std_20)

# ---- Tests and examples ----------------------------------------------------
# Only built when kc-cpp is the top-level project, so a project that uses it
# (e.g. via add_subdirectory) doesn't build our tests or download Catch2.
option(KC_BUILD_TESTS    "Build kc-cpp tests"    ${PROJECT_IS_TOP_LEVEL})
option(KC_BUILD_EXAMPLES "Build kc-cpp examples" ${PROJECT_IS_TOP_LEVEL})
option(KC_SANITIZE       "Build tests with AddressSanitizer + UBSan (GCC/Clang, not MinGW)" OFF)

if(KC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(KC_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
