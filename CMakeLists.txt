cmake_minimum_required(VERSION 3.19 FATAL_ERROR)

project(Piccolo VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BUILD_SHARED_LIBS OFF)

# ---- Include guards ----
if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
  message(
    FATAL_ERROR
      "In-source builds not allowed. Please make a new directory (called a build directory) and run CMake from there."
  )
endif()

set(PICCOLO_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(CMAKE_INSTALL_PREFIX "${PICCOLO_ROOT_DIR}/bin")
set(PICCOLO_OUTPUT_DIR "${CMAKE_INSTALL_PREFIX}" CACHE PATH "Deployment directory for editor, game and editable assets")
set(BINARY_ROOT_DIR "${PICCOLO_OUTPUT_DIR}/")


set(default_game_dir "")
if(EXISTS "${PICCOLO_ROOT_DIR}/game/shared/asset" AND EXISTS "${PICCOLO_ROOT_DIR}/game/shared/configs")
    set(default_game_dir "${PICCOLO_ROOT_DIR}/game")
endif()
set(PICCOLO_GAME_DIR "${default_game_dir}" CACHE PATH "Optional game assets and editor configuration")
set(PICCOLO_ASSET_PROJECT "${PICCOLO_GAME_DIR}")
if(PICCOLO_GAME_DIR AND EXISTS "${PICCOLO_GAME_DIR}/shared/asset" AND EXISTS "${PICCOLO_GAME_DIR}/shared/configs")
    set(PICCOLO_ASSET_PROJECT "${PICCOLO_GAME_DIR}/shared")
endif()
add_subdirectory(engine)

option(PICCOLO_BUILD_TESTS "Build Piccolo runtime tests" OFF)
if(PICCOLO_BUILD_TESTS)
    enable_testing()
    include(engine/source/test/tests.cmake)
endif()

if(PICCOLO_GAME_DIR AND EXISTS "${PICCOLO_GAME_DIR}/CMakeLists.txt")
    add_subdirectory("${PICCOLO_GAME_DIR}" game)
endif()
