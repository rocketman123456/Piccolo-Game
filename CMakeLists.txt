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
    add_test(NAME MetaParserSmoke COMMAND "${CMAKE_COMMAND}"
             "-DPARSER=$<TARGET_FILE:PiccoloParser>" "-DCLANG=${PICCOLO_CLANGXX}"
             "-DENGINE=${PICCOLO_ROOT_DIR}/engine" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/meta-parser-smoke"
             -P "${PICCOLO_ROOT_DIR}/engine/source/test/meta_parser_smoke.cmake")

    function(piccolo_runtime_test name source)
        add_executable(${name} engine/source/test/${source} ${ARGN})
        target_link_libraries(${name} PRIVATE PiccoloRuntime)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    set(editor_edits engine/source/editor/source/scene_history.cpp engine/source/editor/source/object_edit.cpp
                     engine/source/editor/source/property_edit.cpp engine/source/editor/source/animation_edit.cpp)
    add_library(EditorTestEdits STATIC ${editor_edits})
    target_link_libraries(EditorTestEdits PUBLIC PiccoloRuntime)
    piccolo_runtime_test(EditorHistorySmoke editor_history_smoke.cpp)
    piccolo_runtime_test(EditorPropertySmoke editor_property_smoke.cpp)
    piccolo_runtime_test(ReflectionSmoke reflection_smoke.cpp)
    piccolo_runtime_test(EditorAssetsSmoke editor_assets_smoke.cpp engine/source/editor/source/editor_file_service.cpp)
    piccolo_runtime_test(RenderSceneSmoke render_scene_smoke.cpp)
    piccolo_runtime_test(RenderGraphSmoke render_graph_smoke.cpp)
    piccolo_runtime_test(WorldLayerSmoke world_layer_smoke.cpp)
    piccolo_runtime_test(CameraOcclusionSmoke camera_occlusion_smoke.cpp)
    piccolo_runtime_test(AudioSmoke audio_smoke.cpp)
    piccolo_runtime_test(AudioSourceSmoke audio_source_smoke.cpp)
    piccolo_runtime_test(LevelSmoke level_smoke.cpp)
    piccolo_runtime_test(PhysicsSmoke physics_smoke.cpp)
    piccolo_runtime_test(AnimationSmoke animation_smoke.cpp)
    foreach(target EditorHistorySmoke EditorPropertySmoke LevelSmoke AnimationSmoke)
        target_link_libraries(${target} PRIVATE EditorTestEdits)
    endforeach()
    option(PICCOLO_EDITOR_GPU_TESTS "Run windowed editor smoke test with CTest" OFF)
    if(PICCOLO_EDITOR_GPU_TESTS)
        set(editor_executable "${BINARY_ROOT_DIR}/PiccoloEditor${CMAKE_EXECUTABLE_SUFFIX}")
        option(PICCOLO_CHECK_SHADOWS "Require visible directional shadows in the editor's default scene" OFF)
        if(APPLE AND EXISTS "${PICCOLO_VULKAN_SDK}/share/vulkan/explicit_layer.d/VkLayer_screenshot.json")
            find_package(Python3 3.8 QUIET COMPONENTS Interpreter)
        endif()
        if(APPLE AND Python3_Interpreter_FOUND AND EXISTS "${PICCOLO_VULKAN_SDK}/share/vulkan/explicit_layer.d/VkLayer_screenshot.json")
            set(frame_checks "")
            if(PICCOLO_CHECK_SHADOWS)
                list(APPEND frame_checks --check-shadows)
            endif()
            add_test(NAME EditorSmoke COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_CURRENT_SOURCE_DIR}/engine/source/test/editor_frames.py" "${editor_executable}" ${frame_checks})
            add_test(NAME PointLightSmoke COMMAND "${Python3_EXECUTABLE}" -B
                     "${CMAKE_CURRENT_SOURCE_DIR}/engine/source/test/point_light_frames.py"
                     "${editor_executable}" "${CMAKE_CURRENT_SOURCE_DIR}/engine")
            set_tests_properties(PointLightSmoke PROPERTIES LABELS "gpu" TIMEOUT 300 RUN_SERIAL TRUE)
            add_test(NAME LevelSwitchSmoke COMMAND "${Python3_EXECUTABLE}" -B
                     "${CMAKE_CURRENT_SOURCE_DIR}/engine/source/test/level_frames.py"
                     "${editor_executable}" "${CMAKE_CURRENT_SOURCE_DIR}/engine")
            set_tests_properties(LevelSwitchSmoke PROPERTIES LABELS "gpu" TIMEOUT 100 RUN_SERIAL TRUE)
        else()
            if(PICCOLO_CHECK_SHADOWS)
                message(FATAL_ERROR "PICCOLO_CHECK_SHADOWS requires the macOS screenshot layer and Python 3.8+")
            endif()
            add_test(NAME EditorSmoke COMMAND "${editor_executable}" --smoke-test)
        endif()
        set_tests_properties(EditorSmoke PROPERTIES LABELS "gpu" TIMEOUT 90 RUN_SERIAL TRUE)
    endif()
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
