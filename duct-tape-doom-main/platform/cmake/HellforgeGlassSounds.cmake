# Include from the parent CMakeLists.txt, after the audio consumer target exists.
# The source include is checked in for normal builds; this target refreshes it
# before compilation, including additions/removals of OGG files. Python writes
# only when contents change, avoiding recompiles on unchanged palettes.
function(hellforge_embed_glass_sounds target)
    if(NOT TARGET "${target}")
        message(FATAL_ERROR "Unknown HELLFORGE audio target: ${target}")
    endif()
    if(NOT TARGET hellforge_glass_sound_bank)
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        get_filename_component(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../.." ABSOLUTE)
        add_custom_target(hellforge_glass_sound_bank
            COMMAND "${Python3_EXECUTABLE}" "${root}/tools/pack_glass_sounds.py"
            BYPRODUCTS "${root}/platform/glass_sounds_data.inc"
            COMMENT "Refreshing embedded HELLFORGE glass OGG palette"
            VERBATIM)
    endif()
    add_dependencies("${target}" hellforge_glass_sound_bank)
endfunction()
