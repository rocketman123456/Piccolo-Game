
set(TARGET_NAME PiccoloRuntime)

set(JSON_INCLUDE ${THIRD_PARTY_DIR}/json11)

add_library(json11 ${JSON_INCLUDE}/json11.cpp)
set_target_properties(json11 PROPERTIES FOLDER "ThirdParty/json11")

file(GLOB_RECURSE HEADER_FILES CONFIGURE_DEPENDS "*.h")
file(GLOB_RECURSE SOURCE_FILES CONFIGURE_DEPENDS "*.cpp")

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${HEADER_FILES} ${SOURCE_FILES})
add_library(${TARGET_NAME} ${HEADER_FILES} ${SOURCE_FILES})
set_target_properties(${TARGET_NAME} PROPERTIES FOLDER "Engine")

# being a cross-platform target, we enforce standards conformance on MSVC
target_compile_options(${TARGET_NAME} PUBLIC "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/permissive->")
target_compile_options(${TARGET_NAME} PUBLIC "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/WX->")

target_link_libraries(${TARGET_NAME}
    PUBLIC spdlog::spdlog EnTT::EnTT
    PRIVATE tinyobjloader stb PiccoloMiniaudio
    PUBLIC glfw imgui Jolt lua_static sol2 ${vulkan_lib}
    PRIVATE $<BUILD_INTERFACE:json11>)

if(ENABLE_PHYSICS_DEBUG_RENDERER)
  add_compile_definitions(ENABLE_PHYSICS_DEBUG_RENDERER)
  target_link_libraries(${TARGET_NAME} PUBLIC TestFramework d3d12.lib shcore.lib)
endif()

add_dependencies(${TARGET_NAME} ${SHADER_COMPILE_TARGET})
target_include_directories(${TARGET_NAME} PUBLIC
    $<BUILD_INTERFACE:${vulkan_include}>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/engine/shader/generated/cpp>
    $<BUILD_INTERFACE:${ENGINE_ROOT_DIR}/source>
    $<BUILD_INTERFACE:${JSON_INCLUDE}>
    $<BUILD_INTERFACE:${THIRD_PARTY_DIR}/vulkanmemoryallocator/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include/${TARGET_NAME}-${PROJECT_VERSION}>)

# Reflection entry points are collected by source/precompile/precompile.cmake.
set(PICCOLO_RUNTIME_HEADS "${HEADER_FILES}" PARENT_SCOPE)
