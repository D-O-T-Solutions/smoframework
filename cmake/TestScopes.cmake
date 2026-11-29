# Dependencies have already configured their nested test directories when fetched.
# Label each processed directory explicitly; labeling only its parent is not
# sufficient for nested tests on all supported CMake/CTest versions.
function(smo_label_upstream_tests directory)
    set_property(DIRECTORY "${directory}" APPEND PROPERTY LABELS upstream)
    get_property(test_subdirectories DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(test_subdirectory IN LISTS test_subdirectories)
        smo_label_upstream_tests("${test_subdirectory}")
    endforeach()
endfunction()
