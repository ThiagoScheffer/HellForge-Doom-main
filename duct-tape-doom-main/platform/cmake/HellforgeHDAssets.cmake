# Include after declaring the executable targets; call once for each consumer.
function(hellforge_stage_hd_assets target)
    if(NOT TARGET "${target}")
        message(FATAL_ERROR "Unknown HELLFORGE target: ${target}")
    endif()
    get_target_property(bundle "${target}" MACOSX_BUNDLE)
    if(APPLE AND bundle)
        set(destination "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Resources/assets/hellforge_hd")
    else()
        set(destination "$<TARGET_FILE_DIR:${target}>/assets/hellforge_hd")
    endif()
    add_custom_command(TARGET "${target}" POST_BUILD
        COMMAND "${CMAKE_COMMAND}"
            "-DHF_HD_SOURCE_DIR=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../assets/hellforge_hd"
            "-DHF_HD_DEST_DIR=${destination}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/StageHellforgeHDAssets.cmake"
        VERBATIM)
endfunction()
