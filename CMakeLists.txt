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
add_library(chapter STATIC chapter/map.cc chapter/cards.cc chapter/bestiary.cc chapter/combat.cc
  chapter/events.cc chapter/run.cc chapter/advisor.cc chapter/replay.cc chapter/poison.cc
  chapter/poison_cards.cc chapter/poison_bridge.cc)
target_include_directories(chapter PUBLIC "${PROJECT_SOURCE_DIR}")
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
  add_executable(deck_game WIN32 view/main.cc view/battle_scene.cc view/ui_geometry.cc
    view/chapter_scene.cc view/adventure_art.cc view/chapter_art.cc view/chapter_save.cc
    view/presentation3d/world.cc view/presentation3d/visual_registry.cc)
  target_compile_definitions(deck_game PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(deck_game PRIVATE chapter course_solver cocos2d winmm shell32)
  add_custom_target(menu_art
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
  if(DECK_BUILD_GAME)
    add_executable(animation_quality tests/animation_quality.cc view/presentation3d/visual_registry.cc)
    target_compile_definitions(animation_quality PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_include_directories(animation_quality PRIVATE "${PROJECT_SOURCE_DIR}")
    target_compile_features(animation_quality PRIVATE cxx_std_17)
    target_link_libraries(animation_quality PRIVATE cocos2d)
    add_dependencies(animation_quality menu_art)
    add_test(NAME skeletal_playback COMMAND animation_quality)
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
