set(imgui_SOURCE_DIR_ ${CMAKE_CURRENT_SOURCE_DIR}/imgui)

file(GLOB imgui_sources CONFIGURE_DEPENDS  "${imgui_SOURCE_DIR_}/*.cpp")
file(GLOB imgui_impl CONFIGURE_DEPENDS  
"${imgui_SOURCE_DIR_}/backends/imgui_impl_glfw.cpp" 
"${imgui_SOURCE_DIR_}/backends/imgui_impl_glfw.h"
"${imgui_SOURCE_DIR_}/backends/imgui_impl_vulkan.cpp" 
"${imgui_SOURCE_DIR_}/backends/imgui_impl_vulkan.h")
add_library(imgui STATIC ${imgui_sources} ${imgui_impl} "${imgui_SOURCE_DIR_}/misc/cpp/imgui_stdlib.cpp")
target_include_directories(imgui PUBLIC $<BUILD_INTERFACE:${imgui_SOURCE_DIR_}>)
target_include_directories(imgui PUBLIC $<BUILD_INTERFACE:${vulkan_include}>)
target_link_libraries(imgui PUBLIC glfw ${vulkan_lib})
if(APPLE)
    enable_language(OBJC)
    target_sources(imgui PRIVATE gamepad_macos.m)
    target_compile_definitions(imgui PRIVATE PICCOLO_MAC_GAMEPAD)
    target_link_libraries(imgui PRIVATE "-framework GameController")
endif()