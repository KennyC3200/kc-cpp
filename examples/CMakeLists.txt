foreach(example heap_basics complete_tree_print topological_sort)
    add_executable(${example} ${example}.cpp)
    target_link_libraries(${example} PRIVATE kc::cpp)

    # MinGW: link the C++ runtime statically (see tests/CMakeLists.txt)
    if(MINGW)
        target_link_options(${example} PRIVATE -static)
    endif()
endforeach()
