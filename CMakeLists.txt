cmake_minimum_required(VERSION 3.19 FATAL_ERROR)

project(Piccolo VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(BUILD_SHARED_LIBS OFF)

include(CMakeDependentOption)

# ---- Include guards ----
if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
  message(
    FATAL_ERROR
      "In-source builds not allowed. Please make a new directory (called a build directory) and run CMake from there."
  )
endif()

set(PICCOLO_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(CMAKE_INSTALL_PREFIX "${PICCOLO_ROOT_DIR}/bin")
set(BINARY_ROOT_DIR "${CMAKE_INSTALL_PREFIX}/")


set(default_game_dir "")
if(EXISTS "${PICCOLO_ROOT_DIR}/game/asset" AND EXISTS "${PICCOLO_ROOT_DIR}/game/configs")
    set(default_game_dir "${PICCOLO_ROOT_DIR}/game")
endif()
set(PICCOLO_GAME_DIR "${default_game_dir}" CACHE PATH "Optional game assets and editor configuration")
add_subdirectory(engine)

option(PICCOLO_BUILD_TESTS "Build Piccolo runtime tests" OFF)
if(PICCOLO_BUILD_TESTS)
    enable_testing()
    add_executable(PhysicsSmoke engine/source/test/physics_smoke.cpp)
    target_link_libraries(PhysicsSmoke PRIVATE PiccoloRuntime)
    add_test(NAME PhysicsSmoke COMMAND PhysicsSmoke)
    add_executable(AnimationSmoke engine/source/test/animation_smoke.cpp)
    target_link_libraries(AnimationSmoke PRIVATE PiccoloRuntime)
    add_test(NAME AnimationSmoke COMMAND AnimationSmoke)
endif()

if(PICCOLO_BUILD_TESTS AND PICCOLO_JOLT_METAL AND APPLE)
    set(jolt_tests "${CMAKE_CURRENT_SOURCE_DIR}/engine/3rdparty/JoltPhysics/UnitTests")
    set(jolt_shaders "${CMAKE_CURRENT_BINARY_DIR}/engine/3rdparty/JoltPhysics/Build/Jolt.metallib")
    set_source_files_properties("${jolt_shaders}" PROPERTIES GENERATED TRUE MACOSX_PACKAGE_LOCATION Resources/Jolt/Shaders)
    add_executable(JoltMetalSmoke MACOSX_BUNDLE "${jolt_tests}/UnitTestFramework.cpp"
                   "${jolt_tests}/Compute/ComputeTests.cpp" "${jolt_shaders}")
    target_include_directories(JoltMetalSmoke PRIVATE "${jolt_tests}")
    target_link_libraries(JoltMetalSmoke PRIVATE Jolt "-framework CoreFoundation")
    add_test(NAME JoltMetalSmoke COMMAND JoltMetalSmoke --test-case=TestComputeMTL)
endif()

if(PICCOLO_GAME_DIR AND EXISTS "${PICCOLO_GAME_DIR}/CMakeLists.txt")
    add_subdirectory("${PICCOLO_GAME_DIR}" game)
endif()
