find_package(Git REQUIRED)

set(PATCHES
    "${CMAKE_CURRENT_LIST_DIR}/open62541-numeric-listen-address.patch"
    "${CMAKE_CURRENT_LIST_DIR}/open62541-apple-arm64-float.patch"
)

# FetchContent may repeat the patch step on an existing checkout.
foreach(_patch IN LISTS PATCHES)
    execute_process(COMMAND ${GIT_EXECUTABLE} apply --reverse --check ${_patch}
                    RESULT_VARIABLE _applied OUTPUT_QUIET ERROR_QUIET)
    if(_applied EQUAL 0)
        continue()
    endif()
    execute_process(COMMAND ${GIT_EXECUTABLE} apply ${_patch} RESULT_VARIABLE _result)
    if(NOT _result EQUAL 0)
        message(FATAL_ERROR "Could not apply ${_patch}")
    endif()
endforeach()
