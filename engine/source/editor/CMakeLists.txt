set(TARGET_NAME PiccoloEditor)

file(GLOB EDITOR_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/include/*.h)
file(GLOB EDITOR_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp)
file(GLOB EDITOR_RESOURCE CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/resource/PiccoloEditor.rc)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${EDITOR_HEADERS} ${EDITOR_SOURCES} ${EDITOR_RESOURCE})

add_executable(${TARGET_NAME} ${EDITOR_HEADERS} ${EDITOR_SOURCES} ${EDITOR_RESOURCE})

add_compile_definitions("PICCOLO_ROOT_DIR=${BINARY_ROOT_DIR}")

target_include_directories(
  ${TARGET_NAME} 
  PUBLIC $<BUILD_INTERFACE:${THIRD_PARTY_DIR}/stb>
)

set_target_properties(${TARGET_NAME} PROPERTIES CXX_STANDARD 17 OUTPUT_NAME "PiccoloEditor")
set_target_properties(${TARGET_NAME} PROPERTIES FOLDER "Engine")

target_compile_options(${TARGET_NAME} PUBLIC "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/WX->")

target_link_libraries(${TARGET_NAME} PiccoloRuntime)

set(config_root "${ENGINE_ROOT_DIR}")
if(PICCOLO_GAME_DIR)
  set(config_root "${PICCOLO_GAME_DIR}")
endif()

target_compile_definitions(${TARGET_NAME} PRIVATE PICCOLO_AUTHORING_ROOT="${config_root}" PICCOLO_ENGINE_ASSETS="${ENGINE_ROOT_DIR}/asset")

# Run even when only content changed. Publish game files after shared resources.
add_custom_target(PiccoloAssets
  COMMAND ${CMAKE_COMMAND} -E make_directory "${BINARY_ROOT_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resource" "${BINARY_ROOT_DIR}/resource"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${THIRD_PARTY_DIR}/imgui/misc/fonts/Roboto-Medium.ttf" "${BINARY_ROOT_DIR}/resource"
  VERBATIM)
if(PICCOLO_GAME_DIR)
  # Level-specific environments are associated through sibling deployment configs.
  file(GLOB level_configs CONFIGURE_DEPENDS "${config_root}/${DEPLOY_CONFIG_DIR}/*.ini")
  foreach(config IN LISTS level_configs)
    file(STRINGS "${config}" world REGEX "^DefaultWorld=.")
    if(world)
      add_custom_command(TARGET PiccoloAssets POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${config}" "${BINARY_ROOT_DIR}" VERBATIM)
    endif()
  endforeach()
  add_custom_command(TARGET PiccoloAssets POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DENGINE_ASSETS=${ENGINE_ROOT_DIR}/asset -DOUTPUT=${BINARY_ROOT_DIR}/asset
            -P "${CMAKE_CURRENT_SOURCE_DIR}/publish_shared_assets.cmake"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PICCOLO_GAME_DIR}/asset" "${BINARY_ROOT_DIR}/asset"
    VERBATIM)
else()
  add_custom_command(TARGET PiccoloAssets POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${ENGINE_ROOT_DIR}/asset" "${BINARY_ROOT_DIR}/asset"
    VERBATIM)
endif()
add_custom_command(TARGET PiccoloAssets POST_BUILD
  COMMAND ${CMAKE_COMMAND} "-DSOURCE=${config_root}" "-DOUTPUT=${BINARY_ROOT_DIR}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/seed_asset_catalog.cmake"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${config_root}/${DEPLOY_CONFIG_DIR}/${TARGET_NAME}.ini" "${BINARY_ROOT_DIR}"
  VERBATIM)
add_dependencies(${TARGET_NAME} PiccoloAssets)
set(PICCOLO_EDITOR_HEADS "${EDITOR_HEADERS}" PARENT_SCOPE)

if(CMAKE_GENERATOR STREQUAL "Xcode")
  # Xcode signs after POST_BUILD. Sign the deployed executable in place.
  set_target_properties(${TARGET_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<1:${BINARY_ROOT_DIR}>")
  return()
endif()

add_custom_command(TARGET PiccoloAssets POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET_NAME}>"
  COMMAND ${CMAKE_COMMAND} "-DINPUT=${config_root}/${DEVELOP_CONFIG_DIR}/${TARGET_NAME}.ini"
          "-DOUTPUT_DIR=$<TARGET_FILE_DIR:${TARGET_NAME}>" "-DASSET_ROOT=${BINARY_ROOT_DIR}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/configure_editor.cmake"
  VERBATIM)

set(POST_BUILD_COMMANDS
  COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:${TARGET_NAME}>" "${BINARY_ROOT_DIR}"
)

if(ENABLE_PHYSICS_DEBUG_RENDERER)
  set(POST_BUILD_COMMANDS ${POST_BUILD_COMMANDS}
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${BINARY_ROOT_DIR}/${JOLT_ASSET_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${ENGINE_ROOT_DIR}/${JOLT_ASSET_DIR}" "${BINARY_ROOT_DIR}/${JOLT_ASSET_DIR}"
)
endif()

add_custom_command(TARGET ${TARGET_NAME} POST_BUILD ${POST_BUILD_COMMANDS})
