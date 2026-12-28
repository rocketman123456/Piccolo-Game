set(third_party_folder "ThirdParty")

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# https://github.com/mackron/miniaudio/releases/tag/0.11.23
add_library(PiccoloMiniaudio STATIC miniaudio-0.11.23/miniaudio.c)
target_include_directories(PiccoloMiniaudio SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/miniaudio-0.11.23")
# Report a missing physical backend instead of playing into a silent null device.
target_compile_definitions(PiccoloMiniaudio PUBLIC MA_NO_NULL)
set_target_properties(PiccoloMiniaudio PROPERTIES FOLDER "${third_party_folder}/miniaudio")
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(PiccoloMiniaudio PRIVATE Threads::Threads ${CMAKE_DL_LIBS} m)
endif()

# Vendored C++17 headers, including the upstream MIT license.
if(NOT TARGET EnTT::EnTT)
    add_library(EnTT INTERFACE)
    add_library(EnTT::EnTT ALIAS EnTT)
    target_include_directories(EnTT SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/entt-3.15.0/src")
    target_compile_features(EnTT INTERFACE cxx_std_17)
endif()

if(NOT TARGET imgui)
    include(imgui.cmake)
    set_target_properties(imgui PROPERTIES FOLDER ${third_party_folder}/imgui)
endif()

if(NOT TARGET glfw)
    option(GLFW_BUILD_EXAMPLES "" OFF)
    option(GLFW_BUILD_TESTS "" OFF)
    option(GLFW_BUILD_DOCS "" OFF)
    option(GLFW_INSTALL "" OFF)
    add_subdirectory(glfw)
    set_target_properties(glfw PROPERTIES FOLDER ${third_party_folder}/glfw)
    set_target_properties(update_mappings PROPERTIES FOLDER ${third_party_folder}/glfw)
endif()

if(NOT TARGET spdlog)
    option(SPDLOG_BUILD_EXAMPLE "" OFF)
    option(SPDLOG_INSTALL "" OFF)
    add_subdirectory(spdlog)
    set_target_properties(spdlog PROPERTIES FOLDER ${third_party_folder}/spdlog)
endif()

if(NOT TARGET stb)
    include(stb.cmake)
    set_target_properties(stb PROPERTIES FOLDER ${third_party_folder}/stb)
endif()

if(NOT TARGET tinyobjloader)
    set(TINYOBJLOADER_BUILD_C_LIBRARY OFF)
    add_subdirectory(tinyobjloader)
    set_target_properties(tinyobjloader PROPERTIES FOLDER ${third_party_folder}/tinyobjloader)
    set_target_properties(uninstall PROPERTIES FOLDER ${third_party_folder}/tinyobjloader)
endif()

if(NOT TARGET Jolt)
    option(TARGET_HELLO_WORLD "" OFF)
    option(TARGET_PERFORMANCE_TEST "" OFF)
    option(TARGET_SAMPLES "" OFF)
    option(TARGET_UNIT_TESTS "" OFF)
    option(TARGET_VIEWER "" OFF)

    if(ENABLE_PHYSICS_DEBUG_RENDERER)
        option(TARGET_TEST_FRAMEWORK "" ON)
    else()
        option(TARGET_TEST_FRAMEWORK "" OFF)
    endif()

    # Piccolo uses CPU rigid bodies. Avoid requiring Jolt GPU shader toolchains.
    option(PICCOLO_JOLT_METAL "Build Jolt Metal compute and Jolt.metallib on macOS" OFF)
    if(PICCOLO_JOLT_METAL)
        if(NOT APPLE)
            message(FATAL_ERROR "PICCOLO_JOLT_METAL requires an Apple target")
        endif()
        find_program(DXC_COMPILER NAMES dxc REQUIRED)
        find_program(SPIRV_CROSS_COMPILER NAMES spirv-cross REQUIRED)
    endif()
    set(JPH_USE_MTL ${PICCOLO_JOLT_METAL})
    set(JPH_USE_DX12 OFF)
    set(JPH_USE_VK OFF)
    set(INTERPROCEDURAL_OPTIMIZATION OFF)
    set(ENABLE_INSTALL OFF)
    add_subdirectory(JoltPhysics/Build)

    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        include(CheckCXXCompilerFlag)
        check_cxx_compiler_flag("-Wno-unqualified-std-cast-call" COMPILER_CHECK_UNQUALIFIED)
        if(COMPILER_CHECK_UNQUALIFIED)
            target_compile_options(Jolt PRIVATE "-Wno-unqualified-std-cast-call")
        endif()
    endif()

    if(ENABLE_PHYSICS_DEBUG_RENDERER)
        set_target_properties(Jolt TestFramework
            PROPERTIES 
            FOLDER ${third_party_folder}/JoltPhysics
            MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
    else()
        set_target_properties(Jolt
            PROPERTIES 
            FOLDER ${third_party_folder}/JoltPhysics
            MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
    endif()

    if (MSVC)
        target_compile_options(Jolt PRIVATE "/W4")
    else()
        target_compile_options(Jolt PRIVATE "-Wall")
    endif()
endif()

if(NOT TARGET sol2)
    add_subdirectory(sol2-3.5.0)
endif()


if(NOT TARGET lua)
    include(lua.cmake)
endif()
