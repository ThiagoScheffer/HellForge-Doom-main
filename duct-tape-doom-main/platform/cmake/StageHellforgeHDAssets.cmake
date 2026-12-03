if(NOT DEFINED HF_HD_SOURCE_DIR OR NOT DEFINED HF_HD_DEST_DIR)
    message(FATAL_ERROR "Both asset source and destination are required")
endif()
file(MAKE_DIRECTORY "${HF_HD_DEST_DIR}")
file(LOCK "${HF_HD_DEST_DIR}/.stage.lock" GUARD PROCESS TIMEOUT 120)
foreach(name IN ITEMS phobos deimos megacity industrial inferno mars)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${HF_HD_SOURCE_DIR}/${name}.hdart" "${HF_HD_DEST_DIR}/${name}.hdart"
        RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Cannot stage ${name}.hdart: ${result}")
    endif()
endforeach()
