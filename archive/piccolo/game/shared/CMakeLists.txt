add_library(GameRuntime STATIC source/game_runtime.cpp source/gameplay.cpp source/play_feature.cpp source/game_controls.cpp source/game_text.cpp source/launcher.cpp source/street_demo.cpp source/street_map.cpp
                               source/inventory.cpp source/item_catalog.cpp
                               source/story_session.cpp source/story_hud.cpp source/appearance_watch.cpp source/resident_route.cpp
                               source/room.cpp source/room_placement.cpp source/room_templates.cpp source/room_runtime.cpp
                               source/room_interaction.cpp source/room_decor.cpp source/room_actor.cpp source/room_navigation.cpp
                               source/house.cpp source/house_panel.cpp source/building_structure.cpp
                               source/room_transform.cpp source/room_snapping.cpp source/finish_tools.cpp source/storey_tools.cpp
                               source/construction_view.cpp source/group_tools.cpp
                               source/building_edit.cpp source/building_blueprint.cpp source/building_topology.cpp source/building_finish.cpp
                               source/room_construction.cpp source/room_build_ui.cpp)
target_include_directories(GameRuntime PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/source")
target_link_libraries(GameRuntime PUBLIC PiccoloRuntime)

set(game_config "${BINARY_ROOT_DIR}/Narusaka.ini")
add_custom_target(NarusakaConfig
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${BINARY_ROOT_DIR}/PiccoloEditor.ini" "${game_config}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/configs/deployment/NarusakaNight.ini" "${BINARY_ROOT_DIR}"
    BYPRODUCTS "${game_config}" "${BINARY_ROOT_DIR}/NarusakaNight.ini"
    VERBATIM)
add_dependencies(NarusakaConfig PiccoloAssets)
target_compile_definitions(PiccoloEditor PRIVATE PICCOLO_GAME_RUNTIME PICCOLO_GAME_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}")
add_library(GameAssetEditors STATIC source/editor_job.cpp source/mesh_preview.cpp
            source/person_editor.cpp source/person_fields.cpp source/person_preview.cpp
            source/building_editor.cpp source/building_preview.cpp source/item_editor.cpp source/room_editor.cpp source/room_panel.cpp)
target_link_libraries(GameAssetEditors PUBLIC GameRuntime)
target_include_directories(GameAssetEditors PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/source")
target_link_libraries(PiccoloEditor GameRuntime GameAssetEditors)
find_package(Python3 3.9 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    target_compile_definitions(GameAssetEditors PRIVATE PICCOLO_ASSET_PYTHON="${Python3_EXECUTABLE}")
endif()

if(PICCOLO_BUILD_TESTS)
    add_executable(GameplaySmoke tests/gameplay_smoke.cpp)
    target_link_libraries(GameplaySmoke PRIVATE GameRuntime)
    add_test(NAME GameplaySmoke COMMAND GameplaySmoke "${CMAKE_CURRENT_SOURCE_DIR}/asset")
    # The original daytime fixtures exercise the port, not the startup map.
    set(game_config "${BINARY_ROOT_DIR}/NarusakaStreet.ini")
    add_executable(BuildingTopologySmoke tests/building_topology_smoke.cpp tests/structure_cases.cpp
                   tests/incremental_cases.cpp tests/snapping_cases.cpp tests/finish_cases.cpp
                   tests/storey_tools_cases.cpp tests/construction_view_cases.cpp tests/group_cases.cpp)
    target_link_libraries(BuildingTopologySmoke PRIVATE GameRuntime)
    add_dependencies(BuildingTopologySmoke NarusakaConfig)
    add_test(NAME BuildingTopologySmoke COMMAND BuildingTopologySmoke "${game_config}")
    add_executable(RoomSmoke tests/room_smoke.cpp)
    target_link_libraries(RoomSmoke PRIVATE GameAssetEditors)
    add_dependencies(RoomSmoke NarusakaConfig)
    foreach(scene Street Night Market MarketNight)
        add_test(NAME Room${scene}Smoke COMMAND RoomSmoke "${BINARY_ROOT_DIR}/Narusaka${scene}.ini")
    endforeach()
    if(Python3_Interpreter_FOUND)
        add_test(NAME CharacterAssetSmoke COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/character_asset_test.py")
        add_test(NAME PrefabSmoke COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/prefab_test.py")
        add_executable(PersonEditorSmoke tests/person_editor_smoke.cpp)
        target_link_libraries(PersonEditorSmoke PRIVATE GameAssetEditors)
        add_executable(BuildingEditorSmoke tests/building_editor_smoke.cpp)
        target_link_libraries(BuildingEditorSmoke PRIVATE GameAssetEditors)
        add_test(NAME BuildingEditorSmoke COMMAND BuildingEditorSmoke "${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME BuildingAssetSmoke COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/building_asset_test.py")
        add_test(NAME PersonEditorSmoke COMMAND PersonEditorSmoke "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    add_executable(WorldOverlaySmoke tests/world_overlay_smoke.cpp)
    target_link_libraries(WorldOverlaySmoke PRIVATE GameRuntime)
    add_dependencies(WorldOverlaySmoke NarusakaConfig)
    add_test(NAME WorldOverlaySmoke COMMAND WorldOverlaySmoke "${game_config}")
    add_test(NAME MarketOverlaySmoke COMMAND WorldOverlaySmoke "${BINARY_ROOT_DIR}/NarusakaMarketNight.ini")

    add_executable(MarketSmoke tests/market_smoke.cpp)
    target_link_libraries(MarketSmoke PRIVATE GameRuntime)
    add_dependencies(MarketSmoke NarusakaConfig)
    add_test(NAME MarketSmoke COMMAND MarketSmoke "${BINARY_ROOT_DIR}/NarusakaMarket.ini" day)
    add_test(NAME NightMarketSmoke COMMAND MarketSmoke "${BINARY_ROOT_DIR}/NarusakaMarketNight.ini" night)

    add_executable(MinimapSmoke tests/minimap_smoke.cpp)
    target_link_libraries(MinimapSmoke PRIVATE GameRuntime)
    add_dependencies(MinimapSmoke NarusakaConfig)
    add_test(NAME MinimapSmoke COMMAND MinimapSmoke "${game_config}")
    add_test(NAME NightMinimapSmoke COMMAND MinimapSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini")

    add_executable(BuildingSmoke tests/building_smoke.cpp)
    target_link_libraries(BuildingSmoke PRIVATE PiccoloRuntime)
    add_dependencies(BuildingSmoke NarusakaConfig)
    add_test(NAME BuildingSmoke COMMAND BuildingSmoke "${game_config}" 1 2 3 4 5)
    add_test(NAME NightBuildingSmoke COMMAND BuildingSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini" 1 2 3 4 5)
    add_test(NAME MarketBuildingSmoke COMMAND BuildingSmoke "${BINARY_ROOT_DIR}/NarusakaMarket.ini" 1 2 3 4)
    add_test(NAME NightMarketBuildingSmoke COMMAND BuildingSmoke "${BINARY_ROOT_DIR}/NarusakaMarketNight.ini" 1 2 3 4)

    add_executable(BuildingWalkSmoke tests/building_walk_smoke.cpp)
    target_link_libraries(BuildingWalkSmoke PRIVATE GameRuntime)
    add_dependencies(BuildingWalkSmoke NarusakaConfig)
    foreach(scene NarusakaStreet NarusakaNight NarusakaMarket NarusakaMarketNight)
        add_test(NAME ${scene}BuildingWalkSmoke COMMAND BuildingWalkSmoke "${BINARY_ROOT_DIR}/${scene}.ini")
    endforeach()
    add_executable(InventorySmoke tests/inventory_smoke.cpp)
    target_link_libraries(InventorySmoke PRIVATE ManagementFeature)
    add_test(NAME InventorySmoke COMMAND InventorySmoke "${CMAKE_CURRENT_SOURCE_DIR}/asset/items.json")
    add_executable(LandmarkSmoke tests/landmark_smoke.cpp)
    target_link_libraries(LandmarkSmoke PRIVATE GameRuntime)
    add_dependencies(LandmarkSmoke NarusakaConfig)
    add_test(NAME LandmarkSmoke COMMAND LandmarkSmoke "${game_config}")
    add_test(NAME NightLandmarkSmoke COMMAND LandmarkSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini")
    add_executable(DistrictSmoke tests/district_smoke.cpp)
    target_link_libraries(DistrictSmoke PRIVATE PiccoloRuntime)
    add_dependencies(DistrictSmoke NarusakaConfig)
    add_test(NAME DistrictSmoke COMMAND DistrictSmoke "${game_config}")
    add_test(NAME NightDistrictSmoke COMMAND DistrictSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini")

    add_executable(StorySessionSmoke tests/story_session_smoke.cpp)
    target_link_libraries(StorySessionSmoke PRIVATE GameRuntime)
    add_dependencies(StorySessionSmoke NarusakaConfig)
    add_test(NAME StorySessionSmoke COMMAND StorySessionSmoke "${game_config}")
    add_test(NAME NightStorySessionSmoke COMMAND StorySessionSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini")

    add_executable(ResidentSmoke tests/resident_smoke.cpp)
    target_link_libraries(ResidentSmoke PRIVATE GameRuntime)
    add_dependencies(ResidentSmoke NarusakaConfig)
    add_test(NAME ResidentSmoke COMMAND ResidentSmoke "${game_config}")
    add_test(NAME NightResidentSmoke COMMAND ResidentSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini")

    add_executable(StreetSmoke tests/street_smoke.cpp)
    target_link_libraries(StreetSmoke PRIVATE GameRuntime)
    add_dependencies(StreetSmoke NarusakaConfig)
    add_test(NAME StreetSmoke COMMAND StreetSmoke "${game_config}")

    add_executable(FootstepSmoke tests/footstep_smoke.cpp)
    target_link_libraries(FootstepSmoke PRIVATE PiccoloRuntime)
    add_dependencies(FootstepSmoke NarusakaConfig)
    add_test(NAME FootstepSmoke COMMAND FootstepSmoke "${game_config}")
    add_test(NAME NightFootstepSmoke COMMAND FootstepSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini")

    add_executable(PianoSmoke tests/piano_smoke.cpp)
    target_link_libraries(PianoSmoke PRIVATE PiccoloRuntime)
    add_dependencies(PianoSmoke NarusakaConfig)
    add_test(NAME PianoSmoke COMMAND PianoSmoke "${game_config}")
    add_test(NAME NightPianoSmoke COMMAND PianoSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini" --night)

    add_executable(WallCameraSmoke tests/wall_camera_smoke.cpp)
    target_link_libraries(WallCameraSmoke PRIVATE PiccoloRuntime)
    add_dependencies(WallCameraSmoke NarusakaConfig)
    add_test(NAME WallCameraSmoke COMMAND WallCameraSmoke "${game_config}")

    add_executable(RenderSmoke tests/render_smoke.cpp)
    target_link_libraries(RenderSmoke PRIVATE ManagementFeature)
    add_dependencies(RenderSmoke NarusakaConfig)
    option(NARUSAKA_GPU_TESTS "Run windowed Vulkan tests with CTest" OFF)
    if(NARUSAKA_GPU_TESTS)
        add_test(NAME KitayamaRenderSmoke COMMAND RenderSmoke "${BINARY_ROOT_DIR}/Narusaka.ini" --kitayama)
        add_test(NAME GamepadRenderSmoke COMMAND RenderSmoke "${BINARY_ROOT_DIR}/Narusaka.ini" --controls)
        add_test(NAME RenderSmoke COMMAND RenderSmoke "${game_config}")
        add_test(NAME NightRenderSmoke COMMAND RenderSmoke "${BINARY_ROOT_DIR}/NarusakaNight.ini")
        add_test(NAME MarketRenderSmoke COMMAND RenderSmoke "${BINARY_ROOT_DIR}/NarusakaMarket.ini" --market)
        add_test(NAME NightMarketRenderSmoke COMMAND RenderSmoke "${BINARY_ROOT_DIR}/NarusakaMarketNight.ini" --market)
        add_test(NAME MarketTimesSmoke COMMAND RenderSmoke "${BINARY_ROOT_DIR}/NarusakaMarket.ini" --market-times)
        add_test(NAME NightMarketTimesSmoke COMMAND RenderSmoke "${BINARY_ROOT_DIR}/NarusakaMarketNight.ini" --market-times)
        set_tests_properties(GamepadRenderSmoke KitayamaRenderSmoke RenderSmoke NightRenderSmoke MarketRenderSmoke NightMarketRenderSmoke
                             MarketTimesSmoke NightMarketTimesSmoke
                             PROPERTIES LABELS "gpu" TIMEOUT 90 RUN_SERIAL TRUE)
    endif()
endif()
