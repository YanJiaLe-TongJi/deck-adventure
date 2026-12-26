cmake_minimum_required(VERSION 3.20)
project(DeckAdventure VERSION 0.2.0 LANGUAGES C CXX)

# Some localized MSVC installations lack the English messages CMake probes for.
# Read the actual compiler prefix using the Windows ANSI code page.
if(MSVC AND CMAKE_GENERATOR STREQUAL "Ninja")
  set(probe_dir "${CMAKE_BINARY_DIR}/CMakeFiles/deck-include-probe")
  file(MAKE_DIRECTORY "${probe_dir}")
  file(WRITE "${probe_dir}/deck_probe.h" "")
  file(WRITE "${probe_dir}/probe.cc" "#include \"deck_probe.h\"\n")
  execute_process(COMMAND "${CMAKE_CXX_COMPILER}" /nologo /showIncludes /EP probe.cc
    WORKING_DIRECTORY "${probe_dir}" OUTPUT_QUIET ERROR_VARIABLE include_report ENCODING ANSI)
  if(include_report MATCHES "([^\r\n]+: +)[A-Za-z]:[^\r\n]*deck_probe[.]h")
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "${CMAKE_MATCH_1}")
  endif()
endif()

option(DECK_BUILD_GAME "Build the Windows Cocos2d-x client" OFF)
if(DECK_BUILD_GAME)
  if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The Cocos2d-x 4.0 Windows dependencies require an x86 MSVC toolchain.")
  endif()
  set(COCOS2DX_ROOT_PATH "${PROJECT_SOURCE_DIR}/third_party/cocos2d-x" CACHE PATH "Cocos2d-x 4.0 SDK")
  if(NOT EXISTS "${COCOS2DX_ROOT_PATH}/cocos/CMakeLists.txt")
    message(FATAL_ERROR "Run python tools/prepare_sdk.py to prepare Cocos2d-x.")
  endif()
  list(PREPEND CMAKE_MODULE_PATH "${COCOS2DX_ROOT_PATH}/cmake/Modules")
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
  set(BUILD_EDITOR_COCOSTUDIO OFF CACHE BOOL "")
  set(BUILD_EDITOR_SPINE OFF CACHE BOOL "")
  include(CocosBuildSet)
  add_subdirectory("${COCOS2DX_ROOT_PATH}/cocos" cocos-engine EXCLUDE_FROM_ALL)
  # Express the 4.0 SDK's precompiled-header dependency to parallel generators.
  set_property(TARGET cocos2d PROPERTY COMPILE_FLAGS "")
  set_property(TARGET cocos2d PROPERTY INTERFACE_SOURCES "")
  set_source_files_properties("${COCOS2DX_ROOT_PATH}/cocos/precheader.cpp"
    TARGET_DIRECTORY cocos2d PROPERTIES COMPILE_FLAGS "")
  target_precompile_headers(cocos2d PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:${COCOS2DX_ROOT_PATH}/cocos/precheader.h>")
endif()

add_library(battle_core STATIC core/battle.cc)
target_include_directories(battle_core PUBLIC "${PROJECT_SOURCE_DIR}")
target_compile_features(battle_core PUBLIC cxx_std_17)
if(MSVC)
  target_compile_options(battle_core PUBLIC /utf-8)
endif()
foreach(map_name chapter1_map chapter1_legacy chapter1_streets_v4 chapter1_town chapter1_town_v5 chapter2_canyon chapter3_forge chapter3_forge_legacy)
  set(chapter_map_file "${PROJECT_SOURCE_DIR}/assets/maps/${map_name}.json")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${chapter_map_file}")
  file(READ "${chapter_map_file}" CHAPTER_MAP_JSON)
  # V5 contains the dense 3-D survey. Keep each line a separate literal on MSVC.
  if(map_name STREQUAL "chapter1_town_v5")
    string(REPLACE "\n" "\n)CHAPTER_MAP\",\nR\"CHAPTER_MAP(" CHAPTER_MAP_JSON "${CHAPTER_MAP_JSON}")
  else()
    string(REPLACE "\n" "\n)CHAPTER_MAP\"\nR\"CHAPTER_MAP(" CHAPTER_MAP_JSON "${CHAPTER_MAP_JSON}")
  endif()
  configure_file(core/exploration/chapter_map_data.inc.in "generated/${map_name}.inc" @ONLY)
endforeach()
add_library(exploration_core STATIC core/exploration/exploration.cc core/exploration/chapter_map.cc)
target_include_directories(exploration_core PUBLIC "${PROJECT_SOURCE_DIR}" PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_features(exploration_core PUBLIC cxx_std_17)
if(MSVC)
  target_compile_options(exploration_core PUBLIC /utf-8)
endif()
add_library(chapter STATIC chapter/map.cc chapter/cards.cc chapter/bestiary.cc chapter/combat.cc chapter/valley.cc chapter/town.cc
  chapter/events.cc chapter/run.cc chapter/advisor.cc chapter/replay.cc)
target_include_directories(chapter PUBLIC "${PROJECT_SOURCE_DIR}" PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(chapter PUBLIC exploration_core)
target_compile_features(chapter PUBLIC cxx_std_17)
if(MSVC)
  target_compile_options(chapter PUBLIC /utf-8)
endif()
add_executable(deck_act1 chapter/main.cc)
target_link_libraries(deck_act1 PRIVATE chapter)

# The cooperative room uses the same campaign library on Windows and on a
# headless Internet host. No Cocos2d-x or Python headers are needed here.
add_library(coop_rules STATIC coop/rules/session.cc)
target_link_libraries(coop_rules PUBLIC chapter)
add_executable(deck_coop_engine coop/engine/main.cc)
target_link_libraries(deck_coop_engine PRIVATE coop_rules)

add_library(course_solver STATIC solver/solver.cc)
target_link_libraries(course_solver PUBLIC battle_core)
add_executable(deck_solver solver/main.cc)
target_link_libraries(deck_solver PRIVATE course_solver)
if(MINGW)
  target_link_options(deck_solver PRIVATE -municode)
  target_link_options(deck_act1 PRIVATE -municode)
endif()

set(TOWN_SURVEY_ASSETS "${PROJECT_SOURCE_DIR}/../第一章河谷镇合模验收版/Assets"
    CACHE PATH "TownWalk acceptance Assets directory for surveyed staging validation")
set(CANYON_SURVEY_ASSETS "${PROJECT_SOURCE_DIR}/../第二章雪岭冰关合模验收版/Assets"
    CACHE PATH "Glacier Canyon acceptance Assets directory")
set(FORGE_SURVEY_ASSETS "${PROJECT_SOURCE_DIR}/../第三章矮人熔炉地窟合模验收版/Assets"
    CACHE PATH "Forge Depths acceptance Assets directory")
foreach(chapter_name TOWN CANYON FORGE)
  string(TOLOWER "${chapter_name}" lower)
  get_filename_component(${lower}_package "${${chapter_name}_SURVEY_ASSETS}/.." ABSOLUTE)
endforeach()

# Generate from the same source for the live renderer and the headless byte comparison.
foreach(shader lens.vert lens.frag canyon_lens.frag winter.vert winter.frag market.vert market.frag
               chapter_field.frag forge_atmosphere.vert forge_atmosphere.frag)
  set(shader_path "${PROJECT_SOURCE_DIR}/scene/chapter1/Assets/${shader}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_path}")
  string(REPLACE "." "_" shader_var "${shader}")
  file(READ "${shader_path}" ${shader_var})
  # MSVC 19.44 limits each literal to 16 KiB. Concatenate adjacent raw
  # literals at line boundaries, preserving the shader source byte for byte.
  string(REPLACE "\n" "\n)GLSL\"\nR\"GLSL(" ${shader_var} "${${shader_var}}")
endforeach()
configure_file(scene/chapter1/Source/runtime/canyon_shaders.h.in generated/canyon_shaders.h @ONLY)

if(DECK_BUILD_GAME)
  add_library(deck_hd2d STATIC view/ui_geometry.cc view/hd2d/render_support.cc
    view/hd2d/pixel_standee_node.cc view/hd2d/terrain_stage.cc view/hd2d/hd2d_post_process_pass.cc
    view/hd2d/hd2d_scene_base.cc view/hd2d/presentation_data.cc view/hd2d/landmark_stage.cc
    view/hd2d/block_stage.cc view/hd2d/town_stage.cc)
  target_compile_definitions(deck_hd2d PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(deck_hd2d PUBLIC battle_core exploration_core cocos2d)
  add_executable(deck_game WIN32 view/main.cc view/battle_scene.cc view/hd2d/preview.cc
    view/chapter_scene.cc view/adventure_art.cc view/chapter_art.cc view/chapter_save.cc
    view/presentation3d/world.cc view/presentation3d/visual_registry.cc view/presentation3d/diorama_map_scene_3d.cc)
  target_compile_definitions(deck_game PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(deck_game PRIVATE chapter course_solver deck_hd2d winmm shell32)
  add_custom_target(menu_art
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${PROJECT_SOURCE_DIR}/assets/hd2d"
      "$<TARGET_FILE_DIR:deck_game>/Resources/hd2d"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PROJECT_SOURCE_DIR}/art/hd2d/HD2D_Ch1_DioramaMap.png"
      "$<TARGET_FILE_DIR:deck_game>/Resources/hd2d/locations/overview.png"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${PROJECT_SOURCE_DIR}/assets/maps"
      "$<TARGET_FILE_DIR:deck_game>/Resources/maps"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${PROJECT_SOURCE_DIR}/assets/3d"
      "$<TARGET_FILE_DIR:deck_game>/Resources/3d"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${PROJECT_SOURCE_DIR}/assets/adventure"
      "$<TARGET_FILE_DIR:deck_game>/Resources/adventure"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:deck_game>/Resources/menu"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      "${PROJECT_SOURCE_DIR}/assets/menu/spire.png" "${PROJECT_SOURCE_DIR}/assets/menu/select.wav"
      "$<TARGET_FILE_DIR:deck_game>/Resources/menu"
    VERBATIM)
  add_dependencies(deck_game menu_art)
  cocos_copy_target_dll(deck_game)
  enable_language(RC)
  # Use the generated include directory so rc.exe sees ASCII resource paths.
  set(town_ao_files)
  foreach(asset receiver_ao.png receiver_ao.json receiver_ao_original.png receiver_ao_original.json)
    list(APPEND town_ao_files "${CMAKE_CURRENT_BINARY_DIR}/generated/${asset}")
    configure_file("scene/chapter1/Assets/town/${asset}" "generated/${asset}" COPYONLY)
  endforeach()
  configure_file(assets/adventure/cards.png generated/cards.png COPYONLY)
  list(APPEND town_ao_files "${CMAKE_CURRENT_BINARY_DIR}/generated/cards.png")
  set_source_files_properties(scene/chapter1/Source/runtime/town_receiver.rc PROPERTIES
    OBJECT_DEPENDS "${town_ao_files}")
  include(scene/battle2d/resources.cmake)
  add_executable(town_walk WIN32 "${duel_rc}" scene/chapter1/Source/runtime/demo.cc
    scene/chapter1/Source/runtime/town_receiver.rc)
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/chapter-packages.txt"
    "${town_package}\n${canyon_package}\n${forge_package}\n")
  # The identical launchers use the executable stem for their defaults.
  foreach(launcher GlacierWalk ForgeWalk DeckAdventure DeckAdventure_三章完整试玩版 BattlePreview RewardPreview PotionPreview)
    add_custom_command(TARGET town_walk POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:town_walk>"
        "$<TARGET_FILE_DIR:town_walk>/${launcher}${CMAKE_EXECUTABLE_SUFFIX}" VERBATIM)
  endforeach()
  target_include_directories(town_walk PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
  set_target_properties(town_walk PROPERTIES OUTPUT_NAME TownWalk)
  target_compile_definitions(town_walk PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(town_walk PRIVATE chapter cocos2d winmm shell32)
  target_link_options(town_walk PRIVATE /NODEFAULTLIB:LIBCMT)
  cocos_copy_target_dll(town_walk)
  configure_file(scene/chapter1/Assets/traveler_zipline.png Resources/Assets/traveler_zipline.png COPYONLY)
  configure_file(scene/chapter1/Assets/fire_strip.png Resources/Assets/fire_strip.png COPYONLY)
endif()

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_executable(deck_lan_engine EXCLUDE_FROM_ALL coop/engine/main.cc)
  target_compile_definitions(deck_lan_engine PRIVATE DECK_LAN_NATIVE)
  target_link_libraries(deck_lan_engine PRIVATE coop_rules)
  if(DECK_BUILD_GAME)
    set(lan_src "${PROJECT_SOURCE_DIR}/coop/lan/native")
    set(town_runtime "${PROJECT_SOURCE_DIR}/scene/chapter1/Source/runtime")
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/lan_encounter.h"
      COMMAND "${Python3_EXECUTABLE}" "${lan_src}/adapt.py" "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS "${lan_src}/adapt.py" "${town_runtime}/encounter.h"
        "${town_runtime}/battle_rewards.h" "${town_runtime}/battle_vitals.h" "${town_runtime}/battle_inspector.h"
        "${town_runtime}/battle_hand.h"
      VERBATIM)
    add_executable(deck_lan_battle WIN32 EXCLUDE_FROM_ALL "${duel_rc}"
      "${lan_src}/main.cc" "${CMAKE_CURRENT_BINARY_DIR}/lan_encounter.h"
      "${town_runtime}/town_receiver.rc")
    target_include_directories(deck_lan_battle PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
      "${CMAKE_CURRENT_BINARY_DIR}/generated" "${town_runtime}" "${PROJECT_SOURCE_DIR}")
    target_compile_definitions(deck_lan_battle PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(deck_lan_battle PRIVATE chapter cocos2d winmm shell32)
    target_link_options(deck_lan_battle PRIVATE /NODEFAULTLIB:LIBCMT)
    cocos_copy_target_dll(deck_lan_battle)
  endif()
endif()
if(Python3_Interpreter_FOUND)
  add_executable(wiki_catalog tools/wiki_catalog.cc)
  target_link_libraries(wiki_catalog PRIVATE chapter battle_core)
  set(wiki_page "${CMAKE_CURRENT_BINARY_DIR}/wiki.html")
  add_custom_command(OUTPUT "${wiki_page}"
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/generate_wiki.py"
      "$<TARGET_FILE:wiki_catalog>" "${wiki_page}"
    DEPENDS wiki_catalog tools/generate_wiki.py tools/wiki/template.html tools/wiki/app.js tools/wiki/style.css tools/wiki/rules.json
      assets/illustrations/spire.svg
    VERBATIM)
  add_custom_target(game_wiki ALL DEPENDS "${wiki_page}")
  add_custom_target(update_wiki COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${wiki_page}" "${PROJECT_SOURCE_DIR}/docs/wiki.html" DEPENDS game_wiki VERBATIM)
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(coop_rules_tests coop/rules/session_test.cc)
  target_link_libraries(coop_rules_tests PRIVATE coop_rules)
  add_test(NAME coop_rules COMMAND coop_rules_tests)
  if(Python3_Interpreter_FOUND)
    add_test(NAME coop_protocol COMMAND "${Python3_EXECUTABLE}"
      "${PROJECT_SOURCE_DIR}/coop/engine/test_protocol.py" "$<TARGET_FILE:deck_coop_engine>")
    add_test(NAME coop_gateway COMMAND "${Python3_EXECUTABLE}"
      "${PROJECT_SOURCE_DIR}/coop/server/test_gateway.py" "$<TARGET_FILE:deck_coop_engine>")
    add_test(NAME coop_lan_transport COMMAND "${CMAKE_COMMAND}" -E env
      "DECK_COOP_ENGINE=$<TARGET_FILE:deck_coop_engine>"
      "${Python3_EXECUTABLE}" -B -m unittest coop.lan.net.test_transport)
    set_tests_properties(coop_lan_transport PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    add_test(NAME coop_lan_desktops COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/coop/lan/acceptance/smoke.py" "$<TARGET_FILE:deck_coop_engine>")
    set_tests_properties(coop_protocol coop_gateway coop_lan_transport coop_lan_desktops PROPERTIES TIMEOUT 120)
  endif()
  add_executable(surface_speed_tests tests/surface_speed_test.cc)
  target_link_libraries(surface_speed_tests PRIVATE exploration_core)
  add_test(NAME surface_speed_3d COMMAND surface_speed_tests)
  add_executable(minecart_traversal_tests tests/minecart_traversal_test.cc)
  target_link_libraries(minecart_traversal_tests PRIVATE exploration_core)
  add_test(NAME minecart_traversal COMMAND minecart_traversal_tests)
  if(EXISTS "${FORGE_SURVEY_ASSETS}/anim/minecart_lines.json")
    add_test(NAME minecart_forge_manifest COMMAND minecart_traversal_tests .)
    set_tests_properties(minecart_forge_manifest PROPERTIES WORKING_DIRECTORY "${FORGE_SURVEY_ASSETS}")
  endif()
  add_executable(kinetic_props_tests tests/kinetic_props_test.cc)
  target_link_libraries(kinetic_props_tests PRIVATE exploration_core)
  add_test(NAME kinetic_props COMMAND kinetic_props_tests)
  if(EXISTS "${CANYON_SURVEY_ASSETS}/anim/kinetic_props.json")
    add_test(NAME kinetic_props_canyon_manifest COMMAND kinetic_props_tests .)
    set_tests_properties(kinetic_props_canyon_manifest PROPERTIES WORKING_DIRECTORY "${CANYON_SURVEY_ASSETS}")
  endif()
  add_executable(runtime_refinement_tests tests/runtime_refinement_test.cc)
  target_include_directories(runtime_refinement_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
  target_link_libraries(runtime_refinement_tests PRIVATE chapter)
  add_test(NAME town_survey_validation COMMAND runtime_refinement_tests manifest)
  add_test(NAME town_surface_preflight COMMAND runtime_refinement_tests terrain)
  add_test(NAME battle_intent_layout COMMAND runtime_refinement_tests intents)
  add_executable(battle_hand_tests tests/battle_hand_test.cc)
  target_link_libraries(battle_hand_tests PRIVATE chapter)
  add_test(NAME battle_hand_motion COMMAND battle_hand_tests)
  add_executable(battle_positions_tests tests/battle_positions_test.cc)
  target_link_libraries(battle_positions_tests PRIVATE exploration_core)
  add_test(NAME battle_positions COMMAND battle_positions_tests)
  if(EXISTS "${TOWN_SURVEY_ASSETS}/chapter.json" AND EXISTS "${TOWN_SURVEY_ASSETS}/nodes/town/walk.bin")
    add_test(NAME town_survey_navigation COMMAND runtime_refinement_tests town)
    set_tests_properties(town_survey_navigation PROPERTIES WORKING_DIRECTORY "${TOWN_SURVEY_ASSETS}")
  endif()
  add_test(NAME runtime_lights_and_visibility COMMAND runtime_refinement_tests view)
  add_test(NAME forge_materials_and_routes COMMAND runtime_refinement_tests forge)
  add_test(NAME forge_atmosphere_contracts COMMAND runtime_refinement_tests atmosphere)
  add_test(NAME embedded_shader_sources COMMAND runtime_refinement_tests shaders)
  add_test(NAME town_ao_coverage COMMAND runtime_refinement_tests ao)
  set_tests_properties(embedded_shader_sources town_ao_coverage PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/scene/chapter1/Assets")
  add_executable(campaign_integrity_tests tests/campaign_integrity_test.cc view/chapter_save.cc)
  target_link_libraries(campaign_integrity_tests PRIVATE chapter)
  add_test(NAME campaign_save_integrity COMMAND campaign_integrity_tests)
  add_test(NAME campaign_v6_write COMMAND campaign_integrity_tests write)
  add_test(NAME campaign_v6_restore COMMAND campaign_integrity_tests read)
  set_tests_properties(campaign_v6_write PROPERTIES FIXTURES_SETUP v6_recordings)
  set_tests_properties(campaign_v6_restore PROPERTIES FIXTURES_REQUIRED v6_recordings)
  add_test(NAME forge_exhaustive_blockades COMMAND campaign_integrity_tests blockades)
  add_test(NAME campaign_advisor_reachability COMMAND campaign_integrity_tests rules)
  add_test(NAME mesh_batch_integrity COMMAND campaign_integrity_tests mesh)
  add_executable(exploration_tests tests/exploration_test.cc)
  target_link_libraries(exploration_tests PRIVATE exploration_core)
  add_test(NAME exploration_rules COMMAND exploration_tests assets/maps/chapter1_map.json)
  set_tests_properties(exploration_rules PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
  add_executable(chunk_streamer_tests tests/chunk_streamer_test.cc)
  target_link_libraries(chunk_streamer_tests PRIVATE exploration_core)
  add_test(NAME canyon_chunk_streaming COMMAND chunk_streamer_tests tests/fixtures/canyon_chunks_manifest.json)
  set_tests_properties(canyon_chunk_streaming PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
  add_executable(exploration_client_tests tests/exploration_client_test.cc)
  target_link_libraries(exploration_client_tests PRIVATE chapter)
  add_test(NAME exploration_client_motion COMMAND exploration_client_tests)
  add_test(NAME canyon_continuous_navigation COMMAND exploration_client_tests --nav)
  add_executable(traversal_plan_tests tests/traversal_plan_test.cc)
  target_link_libraries(traversal_plan_tests PRIVATE chapter)
  add_test(NAME chapter_profile_and_portal_latch COMMAND traversal_plan_tests)
  foreach(pack TOWN CANYON FORGE)
    if((EXISTS "${${pack}_SURVEY_ASSETS}/chunks/chunks_manifest.json" OR
        EXISTS "${${pack}_SURVEY_ASSETS}/chunks/chunks.json") AND
       EXISTS "${${pack}_SURVEY_ASSETS}/nav/walk.bin")
      string(TOLOWER "${pack}" name)
      add_test(NAME ${name}_traversal_preflight COMMAND traversal_plan_tests ${name})
      set_tests_properties(${name}_traversal_preflight PROPERTIES
        WORKING_DIRECTORY "${${pack}_SURVEY_ASSETS}")
    endif()
  endforeach()
  if(EXISTS "${CANYON_SURVEY_ASSETS}/chunks/chunks_manifest.json")
    add_test(NAME canyon_exported_obj COMMAND exploration_client_tests --export)
    add_test(NAME canyon_exported_navigation COMMAND exploration_client_tests --export-nav-audit)
    set_tests_properties(canyon_exported_obj canyon_exported_navigation
      PROPERTIES WORKING_DIRECTORY "${CANYON_SURVEY_ASSETS}")
    if(EXISTS "${CANYON_SURVEY_ASSETS}/nav/walk.bin" AND
       EXISTS "${CANYON_SURVEY_ASSETS}/nav/height.bin" AND EXISTS "${CANYON_SURVEY_ASSETS}/nav/region.bin")
      add_test(NAME canyon_baked_navigation COMMAND exploration_client_tests --baked-nav-audit)
      set_tests_properties(canyon_baked_navigation PROPERTIES WORKING_DIRECTORY "${CANYON_SURVEY_ASSETS}")
    endif()
  endif()
  add_executable(valley_campaign_tests tests/valley_campaign_test.cc)
  target_link_libraries(valley_campaign_tests PRIVATE chapter)
  add_test(NAME valley_campaign COMMAND valley_campaign_tests)
  add_executable(town_campaign_tests tests/town_campaign_test.cc)
  target_link_libraries(town_campaign_tests PRIVATE chapter)
  add_test(NAME town_campaign COMMAND town_campaign_tests)
  add_executable(town_overview_tests tests/town_overview_test.cc)
  target_link_libraries(town_overview_tests PRIVATE chapter)
  add_test(NAME town_overview_layout COMMAND town_overview_tests)
  add_executable(town_blockade_obj_tests tests/town_blockade_obj_test.cc)
  target_include_directories(town_blockade_obj_tests PRIVATE "${PROJECT_SOURCE_DIR}")
  target_compile_features(town_blockade_obj_tests PRIVATE cxx_std_17)
  add_test(NAME town_blockade_obj COMMAND town_blockade_obj_tests)
  if(Python3_Interpreter_FOUND AND EXISTS "${TOWN_SURVEY_ASSETS}/nodes/town/region.bin")
    add_test(NAME town_staging_survey COMMAND "${Python3_EXECUTABLE}"
      "${PROJECT_SOURCE_DIR}/tools/generate_town_staging.py" "${TOWN_SURVEY_ASSETS}")
    execute_process(COMMAND "${Python3_EXECUTABLE}" -c "import numpy"
      RESULT_VARIABLE town_numpy OUTPUT_QUIET ERROR_QUIET)
    if(town_numpy EQUAL 0 AND EXISTS "${TOWN_SURVEY_ASSETS}/nodes/town/stage.mesh")
      add_test(NAME town_staging_sightlines COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tools/generate_town_staging.py" "${TOWN_SURVEY_ASSETS}" --visibility)
    endif()
  endif()
  if(DECK_BUILD_GAME)
    if(EXISTS "${TOWN_SURVEY_ASSETS}/anim/transition_anchors.json" AND
       EXISTS "${CANYON_SURVEY_ASSETS}/anim/transition_doors.json" AND
       EXISTS "${FORGE_SURVEY_ASSETS}/anim/minecart_lines.json")
      add_test(NAME native_title_menu COMMAND town_walk --seed 3
        --menu-checks "${CMAKE_CURRENT_BINARY_DIR}/title-menu")
      set_tests_properties(native_title_menu PROPERTIES RUN_SERIAL TRUE TIMEOUT 120)
      add_test(NAME unified_native_demo COMMAND "$<TARGET_FILE_DIR:town_walk>/DeckAdventure_三章完整试玩版.exe"
        --seed 3 --unified-checks "${PROJECT_SOURCE_DIR}/out/runtime-review/screens/unified-demo")
      add_test(NAME unified_native_shortcuts COMMAND town_walk --seed 3
        --shortcut-checks "${CMAKE_CURRENT_BINARY_DIR}/unified-shortcuts")
      add_test(NAME battle_ui_native COMMAND town_walk --seed 3
        --battle-ui-checks "${CMAKE_CURRENT_BINARY_DIR}/battle-ui-checks")
      set_tests_properties(battle_ui_native PROPERTIES RUN_SERIAL TRUE TIMEOUT 180)
      add_test(NAME unified_native_campaign COMMAND town_walk --demo --combat --seed 3
        --journey-checks "${CMAKE_CURRENT_BINARY_DIR}/unified-campaign")
      add_test(NAME town_v5_native_streaming COMMAND town_walk --chapter 1 --seed 3
        --perf-checks "${CMAKE_CURRENT_BINARY_DIR}/town-v5-native-streaming")
      set_tests_properties(unified_native_demo unified_native_shortcuts unified_native_campaign town_v5_native_streaming
        PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE)
    endif()
    if(EXISTS "${FORGE_SURVEY_ASSETS}/chunks/chunks_manifest.json" AND EXISTS "${FORGE_SURVEY_ASSETS}/nav/walk.bin")
      add_test(NAME forge_native_scenic COMMAND town_walk --chapter 3 --seed 3 --assets "${forge_package}"
        --portal-checks "${CMAKE_CURRENT_BINARY_DIR}/forge-native-scenic")
      add_test(NAME forge_native_combat COMMAND town_walk --chapter 3 --combat --seed 15 --assets "${forge_package}"
        --portal-checks "${CMAKE_CURRENT_BINARY_DIR}/forge-native-combat")
      add_test(NAME forge_native_streaming COMMAND town_walk --chapter 3 --seed 3 --assets "${forge_package}"
        --perf-checks "${CMAKE_CURRENT_BINARY_DIR}/forge-native-streaming")
      add_test(NAME forge_native_atmosphere COMMAND town_walk --chapter 3 --seed 3 --assets "${forge_package}"
        --atmosphere-checks "${CMAKE_CURRENT_BINARY_DIR}/forge-native-atmosphere")
      add_test(NAME forge_native_kinetics COMMAND town_walk --chapter 3 --seed 3 --assets "${forge_package}"
        --kinetic-checks "${CMAKE_CURRENT_BINARY_DIR}/forge-native-kinetics")
      add_test(NAME forge_native_autodetect
        COMMAND "$<TARGET_FILE_DIR:town_walk>/ForgeWalk${CMAKE_EXECUTABLE_SUFFIX}"
        --seed 15 --combat --portal-checks "${CMAKE_CURRENT_BINARY_DIR}/forge-native-autodetect")
      add_test(NAME forge_native_campaign COMMAND town_walk --chapter 3 --combat --seed 16 --assets "${forge_package}"
        --campaign-checks "${CMAKE_CURRENT_BINARY_DIR}/forge-native-campaign")
      set_tests_properties(forge_native_scenic forge_native_combat forge_native_streaming forge_native_atmosphere
        forge_native_autodetect forge_native_campaign forge_native_kinetics
        PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
    endif()
    if(EXISTS "${CANYON_SURVEY_ASSETS}/chunks/chunks_manifest.json")
      add_test(NAME canyon_native_client COMMAND town_walk --chapter 2 --seed 3 --assets "${canyon_package}"
        --live-checks "${CMAKE_CURRENT_BINARY_DIR}/canyon-native-client")
      add_test(NAME canyon_native_streaming COMMAND town_walk --chapter 2 --seed 3 --assets "${canyon_package}"
        --perf-checks "${CMAKE_CURRENT_BINARY_DIR}/canyon-native-streaming")
      if(EXISTS "${CANYON_SURVEY_ASSETS}/anim/kinetic_props.json")
        add_test(NAME canyon_native_kinetics COMMAND town_walk --chapter 2 --seed 3 --assets "${canyon_package}"
          --kinetic-checks "${CMAKE_CURRENT_BINARY_DIR}/canyon-native-kinetics")
        set_tests_properties(canyon_native_kinetics PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE)
      endif()
      set_tests_properties(canyon_native_client canyon_native_streaming PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
      add_test(NAME canyon_native_zipline_lower COMMAND town_walk --chapter 2 --seed 3 --assets "${canyon_package}"
        --zipline-launch 11 --zipline-checks "${CMAKE_CURRENT_BINARY_DIR}/canyon-native-zipline-lower")
      add_test(NAME canyon_native_zipline_upper COMMAND town_walk --chapter 2 --seed 0 --assets "${canyon_package}"
        --zipline-launch 16 --zipline-checks "${CMAKE_CURRENT_BINARY_DIR}/canyon-native-zipline-upper")
      set_tests_properties(canyon_native_zipline_lower canyon_native_zipline_upper
        PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    endif()
    if(EXISTS "${TOWN_SURVEY_ASSETS}/nodes/town/stage.mesh")
      add_test(NAME town_native_rules COMMAND town_walk --seed 3 --assets "${town_package}"
        --rules-checks "${CMAKE_CURRENT_BINARY_DIR}/town-native-rules")
      add_test(NAME town_native_roads COMMAND town_walk --chapter 1 --seed 3 --assets "${town_package}"
        --road-checks "${CMAKE_CURRENT_BINARY_DIR}/town-native-roads")
      add_test(NAME town_native_seams COMMAND town_walk --chapter 1 --seed 3 --assets "${town_package}"
       --seam-checks "${CMAKE_CURRENT_BINARY_DIR}/town-native-seams")
      set_tests_properties(town_native_rules town_native_roads town_native_seams PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
    endif()
    add_executable(town_overview_mouse_tests tests/town_overview_mouse_test.cc)
    target_compile_definitions(town_overview_mouse_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(town_overview_mouse_tests PRIVATE "${PROJECT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/generated")
    target_compile_features(town_overview_mouse_tests PRIVATE cxx_std_17)
    target_compile_options(town_overview_mouse_tests PRIVATE /utf-8)
    target_link_libraries(town_overview_mouse_tests PRIVATE cocos2d)
    add_test(NAME town_overview_native_mouse COMMAND town_overview_mouse_tests)
    add_executable(animation_quality tests/animation_quality.cc view/presentation3d/visual_registry.cc)
    target_compile_definitions(animation_quality PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(animation_quality PRIVATE "${PROJECT_SOURCE_DIR}")
    target_compile_features(animation_quality PRIVATE cxx_std_17)
    target_link_libraries(animation_quality PRIVATE cocos2d)
    add_dependencies(animation_quality menu_art)
    add_test(NAME skeletal_playback COMMAND animation_quality)
    add_executable(lens_gl_test tests/lens_gl_test.cc)
    target_compile_definitions(lens_gl_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(lens_gl_test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
    target_link_libraries(lens_gl_test PRIVATE chapter cocos2d)
    add_test(NAME lens_native_depth_and_bokeh COMMAND lens_gl_test)
    add_test(NAME forge_native_materials COMMAND lens_gl_test --forge-materials)
    add_executable(world_pass_gl_test tests/world_pass_gl_test.cc)
    target_compile_definitions(world_pass_gl_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(world_pass_gl_test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
    target_link_libraries(world_pass_gl_test PRIVATE chapter cocos2d)
    add_test(NAME world_pass_native_lifetime COMMAND world_pass_gl_test)
    add_executable(hd2d_frame_test tests/hd2d_frame_test.cc)
    target_compile_definitions(hd2d_frame_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(hd2d_frame_test PRIVATE deck_hd2d)
    add_dependencies(hd2d_frame_test menu_art)
    add_test(NAME hd2d_framebuffer COMMAND hd2d_frame_test)
    add_executable(landmark_stage_test tests/landmark_stage_test.cc)
    target_compile_definitions(landmark_stage_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(landmark_stage_test PRIVATE deck_hd2d)
    add_dependencies(landmark_stage_test menu_art)
    add_test(NAME landmark_stage COMMAND landmark_stage_test)
  endif()
  add_executable(duel_animation_tests coop/lan/scene/formation_test.cc)
  target_include_directories(duel_animation_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME duel_formation_and_motion COMMAND duel_animation_tests)
  add_executable(chapter_tests tests/chapter_test.cc)
  target_link_libraries(chapter_tests PRIVATE chapter)
  add_test(NAME first_act COMMAND chapter_tests)
  add_executable(core_tests core/tests.cc)
  target_link_libraries(core_tests PRIVATE battle_core)
  add_test(NAME battle_rules COMMAND core_tests)
  add_executable(solver_tests tests/solver_test.cc)
  target_link_libraries(solver_tests PRIVATE course_solver)
  add_test(NAME solver_replay COMMAND solver_tests)
  if(Python3_Interpreter_FOUND)
    add_test(NAME wiki_is_current COMMAND "${CMAKE_COMMAND}" -E compare_files
      "${wiki_page}" "${PROJECT_SOURCE_DIR}/docs/wiki.html")
    add_test(NAME python_solver_backend
      COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/solver_backend_test.py" "$<TARGET_FILE:deck_solver>")
  endif()
endif()
