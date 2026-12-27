# Included at the project root so existing executable paths and test working directories stay stable.
add_test(NAME MetaParserSmoke COMMAND "${CMAKE_COMMAND}"
         "-DPARSER=$<TARGET_FILE:PiccoloParser>" "-DCLANG=${PICCOLO_CLANGXX}"
         "-DENGINE=${PICCOLO_ROOT_DIR}/engine" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/meta-parser-smoke"
         -P "${CMAKE_CURRENT_LIST_DIR}/meta_parser_smoke.cmake")

function(piccolo_runtime_test name source)
    add_executable(${name} "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${source}" ${ARGN})
    target_link_libraries(${name} PRIVATE PiccoloRuntime)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

piccolo_runtime_test(ReflectionSmoke reflection_smoke.cpp)
piccolo_runtime_test(RenderSceneSmoke render_scene_smoke.cpp)
piccolo_runtime_test(RenderGraphSmoke render_graph_smoke.cpp)
piccolo_runtime_test(WorldLayerSmoke world_layer_smoke.cpp)
piccolo_runtime_test(CameraOcclusionSmoke camera_occlusion_smoke.cpp)
piccolo_runtime_test(AudioSmoke audio_smoke.cpp)
piccolo_runtime_test(AudioSourceSmoke audio_source_smoke.cpp)
piccolo_runtime_test(PhysicsSmoke physics_smoke.cpp)
piccolo_runtime_test(StorySmoke story_smoke.cpp)
piccolo_runtime_test(TimelineSmoke timeline_smoke.cpp)
piccolo_runtime_test(UIDocumentSmoke ui_document_smoke.cpp)
piccolo_runtime_test(RoutineSmoke routine_smoke.cpp)
piccolo_runtime_test(StorySavesSmoke story_saves_smoke.cpp)

set(editor_source "${PICCOLO_ROOT_DIR}/engine/source/editor/source")
add_library(EditorTestEdits STATIC "${editor_source}/scene_history.cpp" "${editor_source}/object_edit.cpp"
            "${editor_source}/property_edit.cpp" "${editor_source}/animation_edit.cpp"
            "${editor_source}/asset_reload.cpp" "${editor_source}/component_edit.cpp")
target_link_libraries(EditorTestEdits PUBLIC PiccoloRuntime)
piccolo_runtime_test(EditorHistorySmoke editor_history_smoke.cpp)
piccolo_runtime_test(EditorPropertySmoke editor_property_smoke.cpp "${editor_source}/property_panel.cpp"
                     "${editor_source}/rule_fields.cpp" "${editor_source}/rule_graph.cpp" "${editor_source}/component_panel.cpp"
                     "${editor_source}/asset_picker.cpp" "${editor_source}/editor_file_service.cpp")
piccolo_runtime_test(LevelSmoke level_smoke.cpp)
piccolo_runtime_test(AnimationSmoke animation_smoke.cpp "${editor_source}/animation_machine_panel.cpp")
foreach(target EditorHistorySmoke EditorPropertySmoke LevelSmoke AnimationSmoke)
    target_link_libraries(${target} PRIVATE EditorTestEdits)
endforeach()
piccolo_runtime_test(EditorAssetsSmoke editor_assets_smoke.cpp "${editor_source}/editor_file_service.cpp"
                     "${editor_source}/asset_browser.cpp")
target_link_libraries(EditorAssetsSmoke PRIVATE stb)
target_sources(RenderGraphSmoke PRIVATE "${editor_source}/render_graph_viewer.cpp")
piccolo_runtime_test(PrefabEditorSmoke prefab_editor_smoke.cpp "${editor_source}/prefab_draft.cpp"
                     "${editor_source}/story_editor_document.cpp" "${editor_source}/asset_reload.cpp")
piccolo_runtime_test(MaterialEditorSmoke material_editor_smoke.cpp "${editor_source}/material_preview.cpp"
                     "${editor_source}/story_editor_document.cpp" "${editor_source}/material_editor.cpp"
                     "${editor_source}/story_editor_widgets.cpp" "${editor_source}/asset_picker.cpp"
                     "${editor_source}/editor_file_service.cpp")
target_link_libraries(MaterialEditorSmoke PRIVATE stb)
foreach(target PrefabEditorSmoke MaterialEditorSmoke)
    target_compile_definitions(${target} PRIVATE PICCOLO_GAME_SOURCE="project")
endforeach()
file(GLOB story_editor_sources CONFIGURE_DEPENDS "${editor_source}/story_editor*.cpp" "${editor_source}/data_table*.cpp")
piccolo_runtime_test(StoryEditorSmoke story_editor_smoke.cpp ${story_editor_sources} "${editor_source}/editor_widgets.cpp"
                     "${editor_source}/editor_registry.cpp"
                     "${editor_source}/asset_picker.cpp" "${editor_source}/editor_file_service.cpp")
target_compile_definitions(StoryEditorSmoke PRIVATE PICCOLO_GAME_SOURCE="project")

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
                 "${CMAKE_CURRENT_LIST_DIR}/editor_frames.py" "${editor_executable}" ${frame_checks})
        add_test(NAME PointLightSmoke COMMAND "${Python3_EXECUTABLE}" -B
                 "${CMAKE_CURRENT_LIST_DIR}/point_light_frames.py" "${editor_executable}" "${PICCOLO_ROOT_DIR}/engine")
        set_tests_properties(PointLightSmoke PROPERTIES LABELS "gpu" TIMEOUT 300 RUN_SERIAL TRUE)
        add_test(NAME LevelSwitchSmoke COMMAND "${Python3_EXECUTABLE}" -B
                 "${CMAKE_CURRENT_LIST_DIR}/level_frames.py" "${editor_executable}" "${PICCOLO_ROOT_DIR}/engine")
        set_tests_properties(LevelSwitchSmoke PROPERTIES LABELS "gpu" TIMEOUT 100 RUN_SERIAL TRUE)
    else()
        if(PICCOLO_CHECK_SHADOWS)
            message(FATAL_ERROR "PICCOLO_CHECK_SHADOWS requires the macOS screenshot layer and Python 3.8+")
        endif()
        add_test(NAME EditorSmoke COMMAND "${editor_executable}" --smoke-test)
        set_tests_properties(EditorSmoke PROPERTIES
            ENVIRONMENT "VK_LAYER_VALIDATE_SYNC=1"
            FAIL_REGULAR_EXPRESSION "Vulkan validation error:;VUID-;SYNC-HAZARD-;Hazard detected;failed to set up debug messenger")
        option(PICCOLO_REQUIRE_VALIDATION "Fail the direct Debug editor smoke test if Vulkan validation is unavailable" OFF)
        if(PICCOLO_REQUIRE_VALIDATION)
            set_property(TEST EditorSmoke APPEND PROPERTY FAIL_REGULAR_EXPRESSION "Vulkan validation layers unavailable")
        endif()
    endif()
    set_tests_properties(EditorSmoke PROPERTIES LABELS "gpu" TIMEOUT 90 RUN_SERIAL TRUE)
endif()

if(PICCOLO_JOLT_METAL AND APPLE)
    set(jolt_tests "${PICCOLO_ROOT_DIR}/engine/3rdparty/JoltPhysics/UnitTests")
    set(jolt_shaders "${CMAKE_CURRENT_BINARY_DIR}/engine/3rdparty/JoltPhysics/Build/Jolt.metallib")
    set_source_files_properties("${jolt_shaders}" PROPERTIES GENERATED TRUE MACOSX_PACKAGE_LOCATION Resources/Jolt/Shaders)
    add_executable(JoltMetalSmoke MACOSX_BUNDLE "${jolt_tests}/UnitTestFramework.cpp"
                   "${jolt_tests}/Compute/ComputeTests.cpp" "${jolt_shaders}")
    target_include_directories(JoltMetalSmoke PRIVATE "${jolt_tests}")
    target_link_libraries(JoltMetalSmoke PRIVATE Jolt "-framework CoreFoundation")
    add_test(NAME JoltMetalSmoke COMMAND JoltMetalSmoke --test-case=TestComputeMTL)
endif()
