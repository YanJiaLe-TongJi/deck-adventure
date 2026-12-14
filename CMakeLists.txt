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

add_library(battle_core STATIC core/battle.cc)
target_include_directories(battle_core PUBLIC "${PROJECT_SOURCE_DIR}")
target_compile_features(battle_core PUBLIC cxx_std_17)
if(MSVC)
  target_compile_options(battle_core PUBLIC /utf-8)
endif()
include(CTest)
if(BUILD_TESTING)
  add_executable(core_tests core/tests.cc)
  target_link_libraries(core_tests PRIVATE battle_core)
  add_test(NAME battle_rules COMMAND core_tests)
endif()
