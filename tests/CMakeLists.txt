include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(Catch2)

add_executable(kc_tests
    test_stack_arena.cpp
    test_memory_pool.cpp
    test_node_graph.cpp
    test_complete_tree.cpp
    test_heap.cpp
    test_topological_sort.cpp)

target_link_libraries(kc_tests PRIVATE kc::cpp Catch2::Catch2WithMain)

if(MSVC)
    target_compile_options(kc_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(kc_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

# MinGW: link the C++ runtime statically, so the exe doesn't pick up a mismatched
# libstdc++-6.dll from another MinGW install on PATH (e.g. the one in Git for Windows)
if(MINGW)
    target_link_options(kc_tests PRIVATE -static)
endif()

if(KC_SANITIZE)
    target_compile_options(kc_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(kc_tests PRIVATE -fsanitize=address,undefined)
endif()

include(Catch)
catch_discover_tests(kc_tests)
