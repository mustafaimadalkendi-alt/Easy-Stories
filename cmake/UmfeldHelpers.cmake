# cmake/UmfeldHelpers.cmake

# Back-compat wrapper:
#   add_umfeld_libs()              # uses ${PROJECT_NAME}
# or add_umfeld_libs(<target>)     # explicit target
function(add_umfeld_libs)
    if (ARGC EQUAL 0)
        set(_tgt "${PROJECT_NAME}")
    else ()
        set(_tgt "${ARGV0}")
    endif ()

    # require installed targets
    if (NOT TARGET Umfeld::umfeld-lib OR NOT TARGET Umfeld::umfeld-lib-interface)
        message(FATAL_ERROR "Umfeld targets not found. Did you call find_package(Umfeld)?")
    endif ()

    set_target_properties(${_tgt} PROPERTIES POSITION_INDEPENDENT_CODE ON)

    # link usage requirements (includes/defs/frameworks propagate)
    target_link_libraries(${_tgt} PRIVATE
            Umfeld::umfeld-lib-interface
            Umfeld::umfeld-lib
    )

    # optional: copy ./data to build dir (kept for parity with your in-tree flow)
    get_target_property(_src_dir ${_tgt} SOURCE_DIR)
    if (EXISTS "${_src_dir}/data")
        set(_dst "${CMAKE_CURRENT_BINARY_DIR}/data")
        add_custom_command(
                TARGET ${_tgt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory "${_src_dir}/data" "${_dst}"
                COMMENT "Copying data folder to output directory"
        )
    endif ()
endfunction()