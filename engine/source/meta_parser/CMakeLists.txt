file(GLOB_RECURSE parser_sources CONFIGURE_DEPENDS parser/*.h parser/*.cpp)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${parser_sources})

add_executable(PiccoloParser ${parser_sources})
target_include_directories(PiccoloParser PRIVATE parser 3rd_party/mustache "${THIRD_PARTY_DIR}/json11")
target_link_libraries(PiccoloParser PRIVATE json11)
set_target_properties(PiccoloParser PROPERTIES FOLDER "Tools" UNITY_BUILD ON)
