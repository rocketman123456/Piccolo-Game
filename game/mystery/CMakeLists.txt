add_custom_target(MysteryConfig
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/NarusakaMystery.ini" "${BINARY_ROOT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/asset" "${BINARY_ROOT_DIR}/asset"
    VERBATIM)
add_dependencies(MysteryConfig PiccoloAssets)
add_dependencies(PiccoloEditor MysteryConfig NarusakaConfig)
add_executable(NarusakaMystery source/main.cpp)
target_link_libraries(NarusakaMystery PRIVATE GameRuntime)
add_dependencies(NarusakaMystery MysteryConfig)
set_target_properties(NarusakaMystery PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<1:${BINARY_ROOT_DIR}>")

if(PICCOLO_BUILD_TESTS)
    add_executable(MysterySmoke tests/mystery_smoke.cpp)
    target_include_directories(MysterySmoke PRIVATE ../shared/tests)
    target_link_libraries(MysterySmoke PRIVATE GameRuntime)
    add_dependencies(MysterySmoke MysteryConfig)
    add_test(NAME MysterySmoke COMMAND MysterySmoke "${BINARY_ROOT_DIR}/NarusakaMystery.ini")
    if(PICCOLO_EDITOR_GPU_TESTS)
        add_test(NAME MysteryProjectSmoke COMMAND PiccoloEditor --project management --smoke-test --switch-project mystery)
        add_test(NAME ManagementProjectSmoke COMMAND PiccoloEditor --project mystery --smoke-test --switch-project management)
        set_tests_properties(MysteryProjectSmoke ManagementProjectSmoke PROPERTIES LABELS gpu TIMEOUT 90 RUN_SERIAL TRUE)
    endif()
endif()
