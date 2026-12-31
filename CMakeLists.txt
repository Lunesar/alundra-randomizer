cmake_minimum_required(VERSION 3.21)

project(alundra-randomizer VERSION 1.5.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_definitions(RELEASE="${PROJECT_VERSION}")
add_compile_definitions(MAJOR_RELEASE=${PROJECT_VERSION_MAJOR}${PROJECT_VERSION_MINOR})

if(DEBUG)
    add_compile_definitions(DEBUG)
endif()

# add_subdirectory(extlibs/landstalker_lib landstalker_lib)
include_directories("extlibs/")

macro(WRAPPED_DEPENDENCY)
    message(STATUS "Defining wrapped dependency for ${CMAKE_CURRENT_SOURCE_DIR}/${ARGV1}")
    add_custom_command(
            OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/${ARGV1}.hxx"
                   "${CMAKE_CURRENT_SOURCE_DIR}/${ARGV1}.cpp"
            COMMAND "${CMAKE_COMMAND}"
            ARGS -DINPUT_FILE="${ARGV1}" -DVARIABLE_NAME="${ARGV2}" -DPROCESS_TYPE="${ARGV0}" -P "wrap_file.cmake"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${ARGV1}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/wrap_file.cmake"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
endmacro()

# Wrap JSON model files and assets into automated .hxx headers
wrapped_dependency(TEXT   src/model/data/world_node.json     WORLD_NODES_JSON)
wrapped_dependency(TEXT   src/model/data/world_path.json     WORLD_PATHS_JSON)
wrapped_dependency(TEXT   src/model/data/world_region.json   WORLD_REGIONS_JSON)
wrapped_dependency(TEXT   src/game/data/item.json            ITEMS_JSON)
wrapped_dependency(TEXT   src/model/data/item_source.json    ITEM_SOURCES_JSON)
wrapped_dependency(TEXT   src/model/data/hint_source.json    HINT_SOURCES_JSON)
wrapped_dependency(RAW    src/assets/patched_balance.bin     PATCHED_BALANCE)

set(SOURCES
        # --- Auto-generated dependencies ----------------------------------------
        "src/game/data/item.json.hxx"
        "src/game/data/item.json.cpp"
        "src/model/data/world_node.json.hxx"
        "src/model/data/world_node.json.cpp"
        "src/model/data/world_path.json.hxx"
        "src/model/data/world_path.json.cpp"
        "src/model/data/item_source.json.hxx"
        "src/model/data/item_source.json.cpp"
        "src/model/data/hint_source.json.hxx"
        "src/model/data/hint_source.json.cpp"
        "src/model/data/world_region.json.hxx"
        "src/model/data/world_region.json.cpp"
        "src/assets/patched_balance.bin.hxx"
        "src/assets/patched_balance.bin.cpp"

        # --- Constants ----------------------------------------
        "src/constants/item_codes.hpp"
        "src/constants/flags.hpp"
        "src/constants/map_codes.hpp"

        # --- I/O ----------------------------------------
        "src/io/graphviz_writer.cpp"
        "src/io/io.hpp"
        "src/io/model_writer.cpp"
        "src/io/placement_seed_map.hpp"
        "src/io/placement_seed_map.cpp"
        "src/io/spoiler_writer.cpp"

        # --- Game model ----------------------------------------
        "src/game/item.hpp"
        "src/game/item.cpp"
        "src/game/game_data.hpp"
        "src/game/game_data.cpp"
        "src/game/room_strings.hpp"
        "src/game/room_strings.cpp"

        # --- Logic model ----------------------------------------
        "src/model/item_source.hpp"
        "src/model/item_source.cpp"
        "src/model/world_node.hpp"
        "src/model/world_node.cpp"
        "src/model/world_path.hpp"
        "src/model/world_path.cpp"
        "src/model/world_region.hpp"
        "src/model/world_region.cpp"
        "src/model/hint_source.hpp"
        "src/model/hint_source.cpp"
        "src/model/randomizer_world.hpp"
        "src/model/randomizer_world.cpp"

        # --- Patches ----------------------------------------
        "src/patches/patch_new_game.hpp"
        "src/patches/patch_fix_map_inconsistencies.hpp"
        "src/patches/patch_fairy_pond.hpp"
        "src/patches/patch_fairy_pond.cpp"
        "src/patches/patch_dream_chest_flags.hpp"
        "src/patches/patch_dream_chest_flags.cpp"
        "src/patches/patch_tarn_manor.hpp"
        "src/patches/patch_tarn_manor.cpp"
        "src/patches/patch_shopsanity.hpp"
        "src/patches/patch_shopsanity.cpp"
        "src/patches/patch_original_game_balance.hpp"
        "src/patches/patch_neutralize_map_variant_changes.hpp"
        "src/patches/patch_neutralize_flags.hpp"
        "src/patches/patch_change_flag_checks.hpp"
        "src/patches/patch_allow_using_consumables_while_full.hpp"
        "src/patches/patch_remove_useless_cephas.hpp"
        "src/patches/patch_remove_cutscenes.hpp"
        "src/patches/patch_softlock_entrances.hpp"
        "src/patches/patch_softlock_entrances.cpp"
        "src/patches/patch_magyscar_pit.hpp"
        "src/patches/patch_magyscar_pit.cpp"
        "src/patches/patch_a3_behind_merman_warp.hpp"
        "src/patches/patch_a3_behind_merman_warp.cpp"
        "src/patches/yes_no_warp_script.hpp"
        "src/patches/patch_yes_no_resume.hpp"
        "src/patches/patch_yes_no_resume.cpp"
        "src/patches/patch_dreams.hpp"
        "src/patches/patch_dreams.cpp"
        "src/patches/patch_set_king_snow_death_count.hpp"
        "src/patches/patch_remove_items_fanfare.hpp"
        "src/patches/patch_fix_wrong_map_transitions.hpp"
        "src/patches/patch_fix_item_names_in_textboxes.hpp"
        "src/patches/patch_split_boots_effects.hpp"
        "src/patches/patch_apply_item_sources.hpp"
        "src/patches/patch_apply_item_sources.cpp"
        "src/patches/patch_apply_hint_text.hpp"
        "src/patches/patch_apply_shops_text.hpp"
        "src/patches/patch_remove_nava_instances.hpp"
        "src/patches/patch_progressive_items.hpp"
        "src/patches/patch_remove_videos.hpp"
        "src/patches/patch_edit_credits.hpp"
        "src/patches/patch_apply_items_info.hpp"
        "src/patches/patch_edit_global_strings.hpp"
        "src/patches/patch_adapt_blue_chest.hpp"
        "src/patches/patch_set_casino_win_count.hpp"
        "src/patches/patch_gameplay_shoulder_equipment.hpp"
        "src/patches/patch_gameplay_shoulder_equipment.cpp"

        "src/patches/game_patch.hpp"
        "src/patches/patches.hpp"
        "src/patches/patches.cpp"
        "src/patches/slot_block.hpp"
        "src/patches/slot_block.cpp"

        # --- Tools ----------------------------------------
        "src/tools/argument_dictionary.hpp"
        "src/tools/base64.hpp"
        "src/tools/base64.cpp"
        "src/tools/binary_file.hpp"
        "src/tools/binary_file.cpp"
        "src/tools/bitstream_reader.hpp"
        "src/tools/bitstream_reader.cpp"
        "src/tools/bitstream_writer.hpp"
        "src/tools/byte_array.hpp"
        "src/tools/byte_array.cpp"
        "src/tools/exception.hpp"
        "src/tools/json.hpp"
        "src/tools/json_fwd.hpp"
        "src/tools/mips_tools.hpp"
        "src/tools/mips_tools.cpp"
        "src/tools/textbox_formatter.hpp"
        "src/tools/textbox_formatter.cpp"
        "src/tools/stringtools.hpp"
        "src/tools/vectools.hpp"
        "src/tools/json_tools.hpp"
        "src/tools/psx_exe_file.hpp"
        "src/tools/process.hpp"
        "src/tools/process.cpp"
        "src/tools/flag.hpp"
        "src/tools/sha1.hpp"

        # --- Project root ----------------------------------------
        "src/personal_settings.hpp"
        "src/personal_settings.cpp"
        "src/randomizer_options.hpp"
        "src/randomizer_options.cpp"
        "src/world_shuffler.hpp"
        "src/world_shuffler.cpp"
        "src/world_solver.hpp"
        "src/world_solver.cpp"
        )

add_library(randomizer STATIC ${SOURCES})

add_executable(alundra-randomizer src/main.cpp)
target_link_libraries(alundra-randomizer PRIVATE randomizer)

add_executable(placement_remote_test tests/placement_remote_test.cpp)
target_link_libraries(placement_remote_test PRIVATE randomizer)
target_compile_definitions(placement_remote_test PRIVATE
        "PLACEMENT_MULTIWORLD_FORMAT_FIXTURE=\"${CMAKE_SOURCE_DIR}/tests/fixtures/placement_multiworld_format.json\"")

foreach(test IN ITEMS
        skip_meia_puzzles_option_test
        progressive_logic_test
        shop_throw_test
        shop_capacity_test
        shoulder_equipment_option_test
        shopsanity_option_test
        dreamsanity_option_test
        permalink_test
        process_test
        softlock_entrance_test
        dreams_test
        data_integrity_test)
    add_executable(${test} tests/${test}.cpp)
    target_link_libraries(${test} PRIVATE randomizer)
endforeach()
target_compile_definitions(data_integrity_test PRIVATE
        "MODEL_DATA_DIR=\"${CMAKE_SOURCE_DIR}/src/model/data\"")
