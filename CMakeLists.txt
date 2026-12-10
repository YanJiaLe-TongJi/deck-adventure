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
foreach(map_name chapter1_map chapter1_legacy chapter1_streets_v4 chapter1_town chapter2_canyon)
  set(chapter_map_file "${PROJECT_SOURCE_DIR}/assets/maps/${map_name}.json")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${chapter_map_file}")
  file(READ "${chapter_map_file}" CHAPTER_MAP_JSON)
  string(REPLACE "\n" "\n)CHAPTER_MAP\"\nR\"CHAPTER_MAP(" CHAPTER_MAP_JSON "${CHAPTER_MAP_JSON}")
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

add_library(course_solver STATIC solver/solver.cc)
target_link_libraries(course_solver PUBLIC battle_core)
add_executable(deck_solver solver/main.cc)
target_link_libraries(deck_solver PRIVATE course_solver)
if(MINGW)
  target_link_options(deck_solver PRIVATE -municode)
  target_link_options(deck_act1 PRIVATE -municode)
endif()

if(DECK_BUILD_GAME)
  add_library(deck_hd2d STATIC view/ui_geometry.cc view/hd2d/render_support.cc
    view/hd2d/pixel_standee_node.cc view/hd2d/terrain_stage.cc view/hd2d/hd2d_post_process_pass.cc
    view/hd2d/hd2d_scene_base.cc view/hd2d/presentation_data.cc view/hd2d/landmark_stage.cc
    view/hd2d/town_stage.cc)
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
  add_executable(town_walk WIN32 scene/chapter1/Source/runtime/demo.cc)
  foreach(shader lens.vert canyon_lens.frag winter.vert winter.frag market.frag)
    set(shader_path "${PROJECT_SOURCE_DIR}/scene/chapter1/Assets/${shader}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_path}")
    string(REPLACE "." "_" shader_var "${shader}")
    file(READ "${shader_path}" ${shader_var})
  endforeach()
  configure_file(scene/chapter1/Source/runtime/canyon_shaders.h.in generated/canyon_shaders.h @ONLY)
  target_include_directories(town_walk PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
  set_target_properties(town_walk PROPERTIES OUTPUT_NAME TownWalk)
  target_compile_definitions(town_walk PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(town_walk PRIVATE chapter cocos2d winmm shell32)
  target_link_options(town_walk PRIVATE /NODEFAULTLIB:LIBCMT)
  cocos_copy_target_dll(town_walk)
  configure_file(scene/chapter1/Assets/traveler_zipline.png Resources/Assets/traveler_zipline.png COPYONLY)
endif()

find_package(Python3 COMPONENTS Interpreter)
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
  set(CANYON_SURVEY_ASSETS "${PROJECT_SOURCE_DIR}/../第二章雪岭冰关合模验收版/Assets"
      CACHE PATH "Glacier Canyon acceptance Assets directory")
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
  set(TOWN_SURVEY_ASSETS "${PROJECT_SOURCE_DIR}/../第一章河谷镇合模验收版/Assets"
      CACHE PATH "TownWalk acceptance Assets directory for surveyed staging validation")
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
    if(EXISTS "${CANYON_SURVEY_ASSETS}/chunks/chunks_manifest.json")
      get_filename_component(canyon_package "${CANYON_SURVEY_ASSETS}" DIRECTORY)
      add_test(NAME canyon_native_client COMMAND town_walk --chapter 2 --seed 3 --assets "${canyon_package}"
        --live-checks "${CMAKE_CURRENT_BINARY_DIR}/canyon-native-client")
      set_tests_properties(canyon_native_client PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
      add_test(NAME canyon_native_zipline_lower COMMAND town_walk --chapter 2 --seed 3 --assets "${canyon_package}"
        --zipline-launch 11 --zipline-checks "${CMAKE_CURRENT_BINARY_DIR}/canyon-native-zipline-lower")
      add_test(NAME canyon_native_zipline_upper COMMAND town_walk --chapter 2 --seed 0 --assets "${canyon_package}"
        --zipline-launch 16 --zipline-checks "${CMAKE_CURRENT_BINARY_DIR}/canyon-native-zipline-upper")
      set_tests_properties(canyon_native_zipline_lower canyon_native_zipline_upper
        PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    endif()
    if(EXISTS "${TOWN_SURVEY_ASSETS}/nodes/town/stage.mesh")
      get_filename_component(town_package "${TOWN_SURVEY_ASSETS}" DIRECTORY)
      add_test(NAME town_native_rules COMMAND town_walk --seed 3 --assets "${town_package}"
        --rules-checks "${CMAKE_CURRENT_BINARY_DIR}/town-native-rules")
      set_tests_properties(town_native_rules PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
    endif()
    add_executable(town_overview_mouse_tests tests/town_overview_mouse_test.cc)
    target_compile_definitions(town_overview_mouse_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(town_overview_mouse_tests PRIVATE "${PROJECT_SOURCE_DIR}")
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
    add_executable(hd2d_frame_test tests/hd2d_frame_test.cc)
    target_compile_definitions(hd2d_frame_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(hd2d_frame_test PRIVATE deck_hd2d)
    add_dependencies(hd2d_frame_test menu_art)
    add_test(NAME hd2d_framebuffer COMMAND hd2d_frame_test)
  endif()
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
